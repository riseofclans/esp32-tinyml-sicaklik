
#define BLYNK_TEMPLATE_ID "YOUR_BLYNK_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "YOUR_BLYNK_TEMPLATE_NAME"
#define BLYNK_AUTH_TOKEN "YOUR_BLYNK_AUTH_TOKEN"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <TensorFlowLite_ESP32.h>
#include "tensorflow/lite/micro/micro_error_reporter.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "model_data.h"

#define DHT_PIN 4
#define DHT_TYPE DHT11
#define PIN_RED 25
#define PIN_YELLOW 26
#define PIN_BLUE 27

char WIFI_SSID[] = "YOUR_WIFI_SSID";
char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";

const float OFFSET = -2.8f;
const float AI_NORMAL_MAX = 0.33f;
const float AI_ILIK_MAX = 0.66f;

constexpr int TENSOR_ARENA_SIZE = 8 * 1024;
uint8_t tensor_arena[TENSOR_ARENA_SIZE];

static tflite::MicroErrorReporter micro_error_reporter;
static tflite::ErrorReporter* error_reporter = &micro_error_reporter;

DHT dht(DHT_PIN, DHT_TYPE);
BlynkTimer timer;

const tflite::Model* tf_model = nullptr;
tflite::MicroInterpreter* interpreter = nullptr;
TfLiteTensor* input = nullptr;
TfLiteTensor* output = nullptr;

float filtered_temp = NAN;
float filtered_hum = NAN;
float last_ai_score = 0.0f;
float last_prob_normal = 0.0f;
float last_prob_ilik = 0.0f;
float last_prob_sicak = 0.0f;
String last_label = "BEKLIYOR";

void ledsOff() {
  digitalWrite(PIN_RED, LOW);
  digitalWrite(PIN_YELLOW, LOW);
  digitalWrite(PIN_BLUE, LOW);
}

void setNormal() {
  ledsOff();
  digitalWrite(PIN_BLUE, HIGH);
}

void setIlik() {
  ledsOff();
  digitalWrite(PIN_YELLOW, HIGH);
}

void setSicak() {
  ledsOff();
  digitalWrite(PIN_RED, HIGH);
}

float normalize(float value, float min_value, float max_value) {
  return constrain((value - min_value) / (max_value - min_value), 0.0f, 1.0f);
}

float smoothValue(float current, float previous, float alpha) {
  if (isnan(previous)) {
    return current;
  }
  return (alpha * current) + ((1.0f - alpha) * previous);
}

float clamp01(float value) {
  return constrain(value, 0.0f, 1.0f);
}

void computeProbabilities(float score, float* p_normal, float* p_ilik, float* p_sicak) {
  float normal = clamp01((AI_NORMAL_MAX - score) / AI_NORMAL_MAX);
  float sicak = clamp01((score - AI_ILIK_MAX) / (1.0f - AI_ILIK_MAX));
  float ilik = 0.0f;

  if (score >= AI_NORMAL_MAX && score <= 0.5f) {
    ilik = (score - AI_NORMAL_MAX) / (0.5f - AI_NORMAL_MAX);
  } else if (score > 0.5f && score <= AI_ILIK_MAX) {
    ilik = (AI_ILIK_MAX - score) / (AI_ILIK_MAX - 0.5f);
  } else if (score == 0.5f) {
    ilik = 1.0f;
  }

  ilik = clamp01(ilik);

  float total = normal + ilik + sicak;
  if (total <= 0.0f) {
    normal = 0.33f;
    ilik = 0.34f;
    sicak = 0.33f;
    total = 1.0f;
  }

  *p_normal = normal / total;
  *p_ilik = ilik / total;
  *p_sicak = sicak / total;
}

void updateBlynkColors() {
  const char* decision_color = "#3B82F6";

  if (last_label == "NORMAL") {
    decision_color = "#3B82F6";
  } else if (last_label == "ILIK") {
    decision_color = "#F59E0B";
  } else if (last_label == "SICAK") {
    decision_color = "#EF4444";
  }

  Blynk.setProperty(V3, "color", decision_color);
  Blynk.setProperty(V4, "color", "#3B82F6");
  Blynk.setProperty(V5, "color", "#F59E0B");
  Blynk.setProperty(V6, "color", "#EF4444");
}

void publishToBlynk() {
  Blynk.virtualWrite(V0, filtered_temp);
  Blynk.virtualWrite(V1, filtered_hum);
  Blynk.virtualWrite(V2, last_ai_score);
  Blynk.virtualWrite(V3, last_label);
  Blynk.virtualWrite(V4, last_prob_normal * 100.0f);
  Blynk.virtualWrite(V5, last_prob_ilik * 100.0f);
  Blynk.virtualWrite(V6, last_prob_sicak * 100.0f);
  updateBlynkColors();
}

void readAndInfer() {
  float raw_temp = dht.readTemperature();
  float raw_hum = dht.readHumidity();

  if (isnan(raw_temp) || isnan(raw_hum)) {
    Serial.println("WARN: DHT11 read failed");
    return;
  }

  float calibrated_temp = raw_temp + OFFSET;
  filtered_temp = smoothValue(calibrated_temp, filtered_temp, 0.35f);
  filtered_hum = smoothValue(raw_hum, filtered_hum, 0.35f);

  float norm_temp = normalize(filtered_temp, TEMP_MIN, TEMP_MAX);
  float norm_hum = normalize(filtered_hum, HUM_MIN, HUM_MAX);

  if (input->type == kTfLiteFloat32) {
    input->data.f[0] = norm_temp;
    input->data.f[1] = norm_hum;
  } else if (input->type == kTfLiteUInt8) {
    input->data.uint8[0] = static_cast<uint8_t>(norm_temp * 255.0f);
    input->data.uint8[1] = static_cast<uint8_t>(norm_hum * 255.0f);
  } else if (input->type == kTfLiteInt8) {
    input->data.int8[0] = static_cast<int8_t>(norm_temp * 127.0f);
    input->data.int8[1] = static_cast<int8_t>(norm_hum * 127.0f);
  }

  if (interpreter->Invoke() != kTfLiteOk) {
    Serial.println("ERR: Invoke failed");
    return;
  }

  float score = 0.0f;
  if (output->type == kTfLiteFloat32) {
    score = output->data.f[0];
  } else if (output->type == kTfLiteUInt8) {
    score = output->data.uint8[0] / 255.0f;
  } else if (output->type == kTfLiteInt8) {
    score = output->data.int8[0] / 127.0f;
  }

  last_ai_score = clamp01(score);
  computeProbabilities(last_ai_score, &last_prob_normal, &last_prob_ilik, &last_prob_sicak);

  if (last_prob_normal >= last_prob_ilik && last_prob_normal >= last_prob_sicak) {
    setNormal();
    last_label = "NORMAL";
  } else if (last_prob_ilik >= last_prob_sicak) {
    setIlik();
    last_label = "ILIK";
  } else {
    setSicak();
    last_label = "SICAK";
  }

  publishToBlynk();

  Serial.println("--------------------------------");
  Serial.printf("Temperature: %.1f C (raw: %.1f C)\n", filtered_temp, raw_temp);
  Serial.printf("Humidity   : %.0f%%\n", filtered_hum);
  Serial.printf("AI Score   : %.2f\n", last_ai_score);
  Serial.printf("Prob       : N=%.0f%% I=%.0f%% S=%.0f%%\n",
                last_prob_normal * 100.0f,
                last_prob_ilik * 100.0f,
                last_prob_sicak * 100.0f);
  Serial.printf("Decision   : %s\n", last_label.c_str());
  Serial.println("--------------------------------");
}

void setupModel() {
  tf_model = tflite::GetModel(model_data);
  if (tf_model == nullptr) {
    Serial.println("ERR: model pointer null");
    while (true) {}
  }
  if (tf_model->version() != TFLITE_SCHEMA_VERSION) {
    Serial.println("ERR: model schema mismatch");
    while (true) {}
  }

  static tflite::MicroMutableOpResolver<8> resolver;
  resolver.AddFullyConnected();
  resolver.AddRelu();
  resolver.AddLogistic();
  resolver.AddQuantize();
  resolver.AddDequantize();

  static tflite::MicroInterpreter static_interpreter(
    tf_model, resolver, tensor_arena, TENSOR_ARENA_SIZE, error_reporter
  );
  interpreter = &static_interpreter;

  if (interpreter->AllocateTensors() != kTfLiteOk) {
    Serial.println("ERR: AllocateTensors failed");
    while (true) {}
  }

  input = interpreter->input(0);
  output = interpreter->output(0);
  if (input == nullptr || output == nullptr) {
    Serial.println("ERR: tensor handle null");
    while (true) {}
  }

  if (input->type != kTfLiteFloat32 && input->type != kTfLiteUInt8 && input->type != kTfLiteInt8) {
    Serial.println("ERR: unsupported input tensor type");
    while (true) {}
  }
  if (output->type != kTfLiteFloat32 && output->type != kTfLiteUInt8 && output->type != kTfLiteInt8) {
    Serial.println("ERR: unsupported output tensor type");
    while (true) {}
  }
}

BLYNK_CONNECTED() {
  Blynk.syncAll();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("BOOT: setup start");

  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_YELLOW, OUTPUT);
  pinMode(PIN_BLUE, OUTPUT);
  ledsOff();

  dht.begin();
  setupModel();

  Serial.println("BOOT: connecting to WiFi/Blynk");
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASSWORD);
  Serial.println("OK: Blynk connected");

  digitalWrite(PIN_BLUE, HIGH); delay(200); ledsOff();
  digitalWrite(PIN_YELLOW, HIGH); delay(200); ledsOff();
  digitalWrite(PIN_RED, HIGH); delay(200); ledsOff();

  timer.setInterval(3000L, readAndInfer);
}

void loop() {
  Blynk.run();
  timer.run();
}
