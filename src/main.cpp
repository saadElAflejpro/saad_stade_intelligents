#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "DHTesp.h"
#include <ESP32Servo.h>

#define DHT_PIN 15
#define LDR_PIN 34
#define PIR_PIN 27
#define TRIG_PIN 12
#define ECHO_PIN 14
#define BUZZER_PIN 26
#define LED_PIN 2
#define SERVO_PIN 25
#ifndef MQTT_BROKER_IP
  #define MQTT_BROKER_IP "35.156.238.77"
  #endif
DHTesp dhtSensor;
Servo roofServo;

const char* ssid = "Wokwi-GUEST";
const char* password = "";
IPAddress mqtt_ip;

WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;

// ---------- VARIABLES DE CONTROLE ----------

// Contrôle buzzer
bool buzzerEnabled = true;

// Contrôle toit
bool roofManualMode = false;
bool roofOpen = false;

// ------------------------------------------------

void setup_wifi() {

  delay(10);

  Serial.println();
  Serial.print("Connexion à ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connecté");
  Serial.print("Adresse IP : ");
  Serial.println(WiFi.localIP());
}

// ------------------------------------------------

void callback(char* topic, byte* payload, unsigned int length) {

  String message;

  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.print("Message reçu [");
  Serial.print(topic);
  Serial.print("] : ");
  Serial.println(message);

  // ---------- CONTROLE LUMIERES ----------

  if (String(topic) == "smartstadium/lights/control") {

    if (message == "true") {

      digitalWrite(LED_PIN, HIGH);

      client.publish(
        "smartstadium/lights/status",
        "MANUAL ON"
      );
    }

    else if (message == "false") {

      digitalWrite(LED_PIN, LOW);

      client.publish(
        "smartstadium/lights/status",
        "MANUAL OFF"
      );
    }
  }

  // ---------- CONTROLE BUZZER ----------

  if (String(topic) == "smartstadium/buzzer/control") {

    if (message == "true") {

      buzzerEnabled = true;

      client.publish(
        "smartstadium/buzzer/status",
        "BUZZER ENABLED"
      );

      Serial.println("Buzzer activé");
    }

    else if (message == "false") {

      buzzerEnabled = false;

      noTone(BUZZER_PIN);

      client.publish(
        "smartstadium/buzzer/status",
        "BUZZER DISABLED"
      );

      Serial.println("Buzzer désactivé");
    }
  }

  // ---------- CONTROLE TOIT ----------

  if (String(topic) == "smartstadium/roof/control") {

    // Ouvrir le toit
    if (message == "true") {

      roofManualMode = true;
      roofOpen = true;

      roofServo.write(90);

      client.publish(
        "smartstadium/roof/status",
        "OPEN_MANUAL"
      );

      Serial.println("Toit ouvert manuellement");
    }

    // Fermer le toit
    else if (message == "false") {

      roofManualMode = true;
      roofOpen = false;

      roofServo.write(0);

      client.publish(
        "smartstadium/roof/status",
        "CLOSED_MANUAL"
      );

      Serial.println("Toit fermé manuellement");
    }

    // Retour automatique
    else if (message == "AUTO") {

      roofManualMode = false;

      client.publish(
        "smartstadium/roof/status",
        "AUTO_MODE"
      );

      Serial.println("Mode automatique activé");
    }
  }
}

// ------------------------------------------------

void reconnect() {

  while (!client.connected()) {

    Serial.print("Connexion MQTT...");

    String clientId = "ESP32-Stadium-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {

      Serial.println("Connecté");

      // ---------- SUBSCRIPTIONS MQTT ----------

      client.subscribe("smartstadium/lights/control");

      client.subscribe("smartstadium/buzzer/control");

      client.subscribe("smartstadium/roof/control");
    }

    else {

      Serial.print("Erreur MQTT : ");
      Serial.println(client.state());

      delay(5000);
    }
  }
}

// ------------------------------------------------

float readDistanceCM() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH);

  return duration * 0.034 / 2;
}

// ------------------------------------------------

void setup() {

  Serial.begin(115200);

  // ---------- CONFIGURATION PINS ----------

  pinMode(LED_PIN, OUTPUT);

  pinMode(PIR_PIN, INPUT);

  pinMode(TRIG_PIN, OUTPUT);

  pinMode(ECHO_PIN, INPUT);

  pinMode(BUZZER_PIN, OUTPUT);

  // ---------- DHT22 ----------

  dhtSensor.setup(DHT_PIN, DHTesp::DHT22);

  // ---------- SERVO ----------

  roofServo.attach(SERVO_PIN);

  roofServo.write(0);

  // ---------- WIFI ----------

  setup_wifi();

  // ---------- MQTT ----------
  mqtt_ip.fromString(MQTT_BROKER_IP);
  client.setServer(mqtt_ip, 1883);

  client.setCallback(callback);
}

// ------------------------------------------------

void loop() {

  // ---------- RECONNEXION MQTT ----------

  if (!client.connected()) {

    reconnect();
  }

  client.loop();

  unsigned long now = millis();

  if (now - lastMsg > 3000) {

    lastMsg = now;

    // ---------- DHT22 ----------

    TempAndHumidity data =
      dhtSensor.getTempAndHumidity();

    float temperature = data.temperature;

    float humidity = data.humidity;

    // ---------- LDR ----------

    int luminosity = analogRead(LDR_PIN);

    // ---------- PIR ----------

    int motion = digitalRead(PIR_PIN);

    // ---------- ULTRASONIC ----------

    float distance = readDistanceCM();

    // =====================================================
    //               AUTOMATISATION
    // =====================================================

    // ---------- GESTION LUMIERES ----------

    if (luminosity > 1500) {

      digitalWrite(LED_PIN, HIGH);

      client.publish(
        "smartstadium/lights/status",
        "AUTO ON"
      );
    }

    else {

      digitalWrite(LED_PIN, LOW);

      client.publish(
        "smartstadium/lights/status",
        "AUTO OFF"
      );
    }

    // ---------- GESTION TOIT ----------

    if (!roofManualMode) {

      if (temperature > 35) {

        roofServo.write(90);

        client.publish(
          "smartstadium/roof/status",
          "OPEN_AUTO"
        );
      }

      else {

        roofServo.write(0);

        client.publish(
          "smartstadium/roof/status",
          "CLOSED_AUTO"
        );
      }
    }

    else {

      // Maintien de l'état manuel

      if (roofOpen) {

        roofServo.write(90);
      }

      else {

        roofServo.write(0);
      }
    }

    // ---------- ALARME SECURITE ----------

    if (motion == HIGH && buzzerEnabled) {

      tone(BUZZER_PIN, 1000);

      client.publish(
        "smartstadium/alarm/status",
        "MOTION DETECTED"
      );
    }

    else {

      noTone(BUZZER_PIN);

      if (!buzzerEnabled) {

        client.publish(
          "smartstadium/alarm/status",
          "BUZZER OFF"
        );
      }

      else {

        client.publish(
          "smartstadium/alarm/status",
          "NORMAL"
        );
      }
    }

    // =====================================================
    //               MQTT PUBLISH
    // =====================================================

    client.publish(
      "smartstadium/temperature",
      String(temperature, 2).c_str()
    );

    client.publish(
      "smartstadium/humidity",
      String(humidity, 2).c_str()
    );

    client.publish(
      "smartstadium/luminosity",
      String(luminosity).c_str()
    );

    client.publish(
      "smartstadium/motion",
      String(motion).c_str()
    );

    client.publish(
      "smartstadium/distance",
      String(distance, 2).c_str()
    );

    // =====================================================
    //                    DEBUG
    // =====================================================

    Serial.println();
    Serial.println("===== SMART STADIUM =====");

    Serial.print("Temperature : ");
    Serial.println(temperature);

    Serial.print("Humidity : ");
    Serial.println(humidity);

    Serial.print("Luminosity : ");
    Serial.println(luminosity);

    Serial.print("Motion : ");
    Serial.println(motion);

    Serial.print("Distance : ");
    Serial.println(distance);

    Serial.print("Buzzer Enabled : ");
    Serial.println(buzzerEnabled);

    Serial.print("Roof Manual Mode : ");
    Serial.println(roofManualMode);

    Serial.println("=========================");
  }
}