#pragma once
#define AROID_AP_PASSWORD "REPLACE_WITH_PRIVATE_AP_PASSWORD"
#define AROID_WIFI_SSID ""
#define AROID_WIFI_PASS ""
#define AROID_CLOUD_CONFIGURED 0
#define AROID_CLOUD_URL "https://YOUR_GATEWAY/api/v1/device"
#define AROID_DEVICE_KEY "REPLACE_WITH_64_HEX_DEVICE_KEY"
// Paste a trusted root CA from a verified trust store, not the unverified server leaf.
static const char AROID_CLOUD_CA_CERT[] PROGMEM = R"CERT(
-----BEGIN CERTIFICATE-----
PASTE_VERIFIED_ROOT_CA_HERE
-----END CERTIFICATE-----
)CERT";
