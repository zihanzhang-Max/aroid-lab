#pragma once
// Example only. Keep the real secrets.h local and out of Git.
#define AROID_WIFI_SSID ""
#define AROID_WIFI_PASS ""

// Set AROID_CLOUD_CONFIGURED to 1 only after supplying all fields and a valid CA.
#define AROID_CLOUD_CONFIGURED 0
#define AROID_MQTT_HOST "YOUR_MQTT_HOST"
#define AROID_MQTT_PORT 8883
#define AROID_MQTT_USER "YOUR_DEVICE_ID"
#define AROID_MQTT_PASS ""

// Paste the PEM Root CA certificate inside this raw string in your private secrets.h.
static const char AROID_MQTT_CA_CERT[] PROGMEM = R"AROIDA_CA(
-----BEGIN CERTIFICATE-----
PASTE_YOUR_CA_CERTIFICATE_HERE
-----END CERTIFICATE-----
)AROIDA_CA";
