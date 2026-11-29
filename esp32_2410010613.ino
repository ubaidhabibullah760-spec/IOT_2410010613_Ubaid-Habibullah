/*
 * Tugas Individu Materi 10 - Dashboard Node-RED (Relay, PWM, Suhu)
 * NIM : 2410010613
 *
 * Library (Library Manager Arduino IDE):
 *   - PubSubClient   (Nick O'Leary)
 *   - DHT sensor library (Adafruit) + Adafruit Unified Sensor
 *
 * Topik MQTT:
 *   Publish   : iot/2410010613/sensor/suhu     (suhu DHT22, tiap 3 detik)
 *   Subscribe : iot/2410010613/aktuator/relay  ("ON"/"OFF" -> GPIO 26)
 *   Subscribe : iot/2410010613/aktuator/pwm    (0-255      -> GPIO 2, LED)
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ===== KONFIGURASI (ubah sesuai kebutuhan) =====
const char* WIFI_SSID     = "Wokwi-GUEST";   // ganti dengan SSID WiFi asli jika pakai ESP32 fisik
const char* WIFI_PASSWORD = "";              // Wokwi: kosong
const char* MQTT_SERVER   = "broker.hivemq.com";
const int   MQTT_PORT     = 1883;

#define NIM "2410010613"
const char* TOPIC_SUHU  = "iot/" NIM "/sensor/suhu";
const char* TOPIC_RELAY = "iot/" NIM "/aktuator/relay";
const char* TOPIC_PWM   = "iot/" NIM "/aktuator/pwm";

// ===== PIN =====
#define DHT_PIN    4      // data DHT22
#define DHT_TYPE   DHT22
#define RELAY_PIN  26     // relay
#define LED_PIN    2      // LED PWM

// ===== PWM =====
#define PWM_FREQ  5000
#define PWM_RES   8       // 8 bit -> 0..255
#define PWM_CH    0       // dipakai di core ESP32 v2.x

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 3000;  // 3 detik

void pwmWrite(int duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(LED_PIN, duty);
#else
  ledcWrite(PWM_CH, duty);
#endif
}

void pwmInit() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(LED_PIN, PWM_FREQ, PWM_RES);
#else
  ledcSetup(PWM_CH, PWM_FREQ, PWM_RES);
  ledcAttachPin(LED_PIN, PWM_CH);
#endif
  pwmWrite(0);
}

void setupWiFi() {
  Serial.print("Menghubungkan WiFi ");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi terhubung, IP: " + WiFi.localIP().toString());
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  Serial.printf("Pesan [%s]: %s\n", topic, msg.c_str());

  if (String(topic) == TOPIC_RELAY) {
    msg.toUpperCase();
    if (msg == "ON") {
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("Relay -> ON");
    } else if (msg == "OFF") {
      digitalWrite(RELAY_PIN, LOW);
      Serial.println("Relay -> OFF");
    }
  } else if (String(topic) == TOPIC_PWM) {
    int duty = constrain(msg.toInt(), 0, 255);
    pwmWrite(duty);
    Serial.printf("PWM LED -> %d\n", duty);
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    String clientId = "esp32-" NIM "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    Serial.print("Menghubungkan MQTT...");
    if (client.connect(clientId.c_str())) {
      Serial.println("terhubung");
      client.subscribe(TOPIC_RELAY);
      client.subscribe(TOPIC_PWM);
    } else {
      Serial.printf("gagal, rc=%d. Coba lagi 3 detik\n", client.state());
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  pwmInit();
  dht.begin();

  setupWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) setupWiFi();
  if (!client.connected()) reconnectMQTT();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    float suhu = dht.readTemperature();
    if (isnan(suhu)) {
      Serial.println("Gagal membaca DHT22!");
      return;
    }
    char buf[10];
    dtostrf(suhu, 1, 1, buf);
    client.publish(TOPIC_SUHU, buf);
    Serial.printf("Publish suhu: %s C\n", buf);
  }
}
