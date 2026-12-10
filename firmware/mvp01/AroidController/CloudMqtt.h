#pragma once

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

#if !defined(AROID_MQTT_HOST) || !defined(AROID_MQTT_PORT) || \
    !defined(AROID_MQTT_USER) || !defined(AROID_MQTT_PASS)
  #error "Cloud is enabled but MQTT host/user/password settings are missing from secrets.h"
#endif

/*
  MQTT/TLS adapter for the Aroid Lab collector.
  Uses the established PubSubClient library over ESP32 WiFiClientSecure.
  Telemetry is QoS 0; the retained Last Will/status topic is QoS 1.
*/
class AroidMqtt {
 public:
  AroidMqtt() : mqtt_(tls_) {}

  bool isConnected() {
    return mqtt_.connected();
  }

  bool connect() {
    stop();
    tls_.setCACert(AROID_MQTT_CA_CERT);
    tls_.setTimeout(5000);

    mqtt_.setServer(AROID_MQTT_HOST, AROID_MQTT_PORT);
    mqtt_.setKeepAlive(45);
    mqtt_.setSocketTimeout(8);
    if (!mqtt_.setBufferSize(512)) {
      Serial.println("[CLOUD] MQTT buffer allocation failed");
      tls_.stop();
      return false;
    }

    Serial.println("[CLOUD] Opening TLS/MQTT connection");
    const char *clientId = "AL-001-ESP32C3";
    const char *willTopic = "aroid/AL-001/status";
    const char *willPayload = "{\"online\":false}";

    bool ok = mqtt_.connect(
      clientId,
      AROID_MQTT_USER,
      AROID_MQTT_PASS,
      willTopic,
      1,       // Last Will QoS
      true,    // retain Last Will
      willPayload
    );

    if (!ok) {
      Serial.printf("[CLOUD] MQTT connect failed; PubSubClient state=%d\n", mqtt_.state());
      tls_.stop();
      return false;
    }

    Serial.println("[CLOUD] MQTT connected");
    return true;
  }

  bool publishTelemetry(const char *payload) {
    if (!mqtt_.connected() || !payload) return false;
    return mqtt_.publish("aroid/AL-001/telemetry", payload, false);
  }

  bool publishStatus(bool online) {
    if (!mqtt_.connected()) return false;
    char payload[64];
    snprintf(payload, sizeof(payload), "{\"online\":%s}", online ? "true" : "false");
    return mqtt_.publish("aroid/AL-001/status", payload, true);
  }

  bool service() {
    return mqtt_.connected() && mqtt_.loop();
  }

  // Stop the underlying TLS socket without sending MQTT DISCONNECT.
  // An unexpected transport close lets the broker publish the retained LWT.
  void stop() {
    tls_.stop();
  }

 private:
  WiFiClientSecure tls_;
  PubSubClient mqtt_;
};
