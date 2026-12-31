# ESP32 TinyML Sıcaklık Sınıflandırma (DHT11 + TensorFlow Lite Micro + Blynk)

DHT11 sensöründen okunan sıcaklık ve nem verileriyle ESP32 üzerinde **TensorFlow Lite Micro** modelini çalıştıran ve sonucu hem LED'lerle hem de Blynk arayüzünde gösteren Edge AI projesi.

## Özellikler
- **Veri toplama (`veri_toplama/veri_toplama.ino`):** DHT11 kalibrasyonlu seri port CSV çıktısı (`sicaklik,nem,etiket`)
- **Cihaz üstü çıkarım (`sicaklik_ai/sicaklik_ai.ino`):** `model_data.h` içindeki gömülü TFLite modeli ile 3 sınıflı çıktı (Normal / Ilık / Sıcak)
- **Görselleştirme:** Mavi (GPIO 27), Sarı (GPIO 26) ve Kırmızı (GPIO 25) LED'ler
- **Blynk entegrasyonu:** Sıcaklık, nem, AI skoru ve sınıf olasılıklarının buluta aktarımı

## Donanım Bağlantıları
| Bileşen | ESP32 Pini |
| --- | --- |
| DHT11 DATA | GPIO 4 |
| Mavi LED (Normal) | GPIO 27 |
| Sarı LED (Ilık) | GPIO 26 |
| Kırmızı LED (Sıcak) | GPIO 25 |

## Kurulum
1. Arduino IDE'de gerekli kütüphaneleri yükleyin: `DHT sensor library`, `Blynk`, `TensorFlowLite_ESP32`.
2. `sicaklik_ai/sicaklik_ai.ino` dosyasındaki şu placeholder değerleri kendi bilgilerinizle değiştirin:
   - `YOUR_BLYNK_TEMPLATE_ID`
   - `YOUR_BLYNK_TEMPLATE_NAME`
   - `YOUR_BLYNK_AUTH_TOKEN`
   - `YOUR_WIFI_SSID`
   - `YOUR_WIFI_PASSWORD`
3. Sensör offset kalibrasyonu için `OFFSET` sabitini kendi referans ölçümünüze göre ayarlayabilirsiniz.

## Dosya Yapısı
- `veri_toplama/veri_toplama.ino` — Kalibre edilmiş DHT11 veri toplama kodu
- `sicaklik_ai/sicaklik_ai.ino` — TinyML çıkarım, LED ve Blynk kodu
- `sicaklik_ai/model_data.h` — ESP32'ye gömülü TensorFlow Lite model dizisi
