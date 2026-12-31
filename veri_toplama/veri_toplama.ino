/*
 * ============================================================
 *  AŞAMA 1 – DHT11 Veri Toplama (Kalibrasyonlu)
 *  ESP32 + DHT11
 * ============================================================
 *  DHT11 offset: -7.2°C (multimetre ile kalibre edildi)
 *  25°C altı  → etiket = 0 (Normal) 🔵
 *  25°C üstü  → etiket = 1 (Sıcak)  🔴
 *
 *  Bağlantı:
 *    DHT11 VCC  → 3.3V
 *    DHT11 GND  → GND
 *    DHT11 DATA → GPIO 4
 * ============================================================
 */

#include <DHT.h>

#define DHT_PIN  4
#define DHT_TYPE DHT11

DHT dht(DHT_PIN, DHT_TYPE);

const float OFFSET = -3.0f;  // 26 - 23.2 = 2.8
const float SICAK_ESIK = 25.0f;
int sayac = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);
  dht.begin();

  Serial.println("=== DHT11 Veri Toplama (Kalibrasyonlu) ===");
  Serial.println("Esik: 25C | Alti=Normal(0) | Ustu=Sicak(1)");
  Serial.println("sicaklik,nem,etiket");
}

void loop() {
  delay(2000);

  float ham      = dht.readTemperature();
  float nem      = dht.readHumidity();

  if (isnan(ham) || isnan(nem)) {
    Serial.println("HATA: DHT11 okunamadı!");
    return;
  }

  float sicaklik = ham + OFFSET;  // kalibre edilmiş değer
  int   etiket   = (sicaklik >= SICAK_ESIK) ? 1 : 0;
  sayac++;

  Serial.print(">>> Ham: ");
  Serial.print(ham, 1);
  Serial.print("C | Gercek: ");
  Serial.print(sicaklik, 1);
  Serial.print("C | Nem: ");
  Serial.print(nem, 1);
  Serial.print("% | Durum: ");
  Serial.println(etiket == 1 ? "SICAK 🔴" : "NORMAL 🔵");

  // CSV (model için)
  Serial.print(sicaklik, 1);
  Serial.print(",");
  Serial.print(nem, 1);
  Serial.print(",");
  Serial.println(etiket);

  if (sayac % 10 == 0) {
    Serial.print("# Toplanan: ");
    Serial.println(sayac);
  }
}
