#pragma once
// High-active 3.3 V logic only. GPIO4/5 remain I2C.
// Only enable heating after verifying a separate DC heating element,
// a suitable switch and independent thermal cutoff and cooling.
#define AL_HEAT_ENABLE 0 // RC safety lock: independent hardware interlock not verified
#define AL_LAMP_PWM 1
constexpr int LIGHT_PIN=0, MIST_PIN=1, HEAT_PIN=3, EXHAUST_PIN=6;
constexpr unsigned LIGHT_HZ=1000;
constexpr float BOX_LIMIT_C=32.0f;  // secondary ambient cutoff only
constexpr unsigned HEAT_SECONDS=60, MIST_SECONDS=120;
