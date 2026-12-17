#pragma once
// Example only. Keep the real secrets.h local and out of Git.
#define AROID_WIFI_SSID ""
#define AROID_WIFI_PASS ""
// Copy to local secrets.h and set a unique strong password (8-63 characters).
#define AROID_AP_PASSWORD ""

// Set AROID_CLOUD_CONFIGURED to 1 only after supplying all fields and a valid CA.
#define AROID_CLOUD_CONFIGURED 0
#define AROID_MQTT_HOST "broker.example.invalid"
#define AROID_MQTT_PORT 8883
#define AROID_MQTT_USER "AL-001"
#define AROID_MQTT_PASS ""

// Paste the PEM Root CA certificate inside this raw string in your private secrets.h.
static const char AROID_MQTT_CA_CERT[] PROGMEM = R"AROIDA_CA(
-----BEGIN CERTIFICATE-----
PASTE_YOUR_CA_CERTIFICATE_HERE
-----END CERTIFICATE-----
)AROIDA_CA";
