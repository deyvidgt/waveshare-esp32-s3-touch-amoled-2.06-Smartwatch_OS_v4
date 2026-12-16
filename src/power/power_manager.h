#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include "../core.h"

// ============================================================================
// POWER MANAGER - Deep sleep, AOD, power optimization
// ============================================================================

// Power modes
enum class PowerMode : uint8_t {
  ACTIVE = 0,      // Normal operation
  AOD = 1,         // Always On Display (low refresh)
  LIGHT_SLEEP = 2, // CPU paused, peripherals active
  DEEP_SLEEP = 3,  // CPU off, only RTC/ULP active
  HIBERNATE = 4    // Minimum power, only PMIC/RTC
};

// Wake sources
enum class WakeSource : uint8_t {
  NONE = 0,
  TOUCH = 1,
  ACCEL = 2,
  BUTTON = 3,
  RTC_TIMER = 4,
  BLE = 5,
  GPIO = 6
};

// Power management config
struct PowerConfig {
  // Screen timeout
  uint16_t screenTimeoutActive = 20;      // seconds
  uint16_t screenTimeoutAOD = 300;        // seconds (5 min)
  
  // Brightness
  uint8_t brightnessActive = 180;
  uint8_t brightnessAOD = 30;
  uint8_t brightnessDim = 60;
  
  // AOD settings
  bool aodEnabled = true;
  uint16_t aodRefreshMs = 1000;           // 1Hz refresh
  bool aodShowSeconds = false;
  
  // Sleep settings
  uint16_t lightSleepDelayMs = 5000;      // Enter light sleep after 5s inactivity
  uint16_t deepSleepDelayMs = 60000;      // Enter deep sleep after 60s inactivity
  bool deepSleepEnabled = true;
  
  // Wake sources
  bool wakeOnTouch = true;
  bool wakeOnAccel = true;
  bool wakeOnButton = true;
  bool wakeOnBLE = false;  // Requires BLE controller active
  bool wakeOnRTC = true;   // For alarms, etc.
  
  // Power saving features
  bool cpuFrequencyScaling = true;        // Reduce CPU freq when idle
  bool wifiAutoSleep = true;              // Sleep WiFi when not connected
  bool bleAutoSleep = true;               // Sleep BLE when not connected
  bool sensorAutoSleep = true;            // Sleep sensors when screen off
};

PowerConfig powerConfig;

// Power state
struct PowerState {
  PowerMode mode = PowerMode::ACTIVE;
  WakeSource lastWakeSource = WakeSource::NONE;
  uint32_t lastActivityTime = 0;
  uint32_t screenOffTime = 0;
  uint32_t aodStartTime = 0;
  bool screenWasOn = true;
  uint8_t cpuFreqMHz = 240;
};

PowerState powerState;

// ============================================================================
// POWER MANAGER FUNCTIONS
// ============================================================================

// Initialize power management
void initPowerManagement();

// Main power management loop (called from main loop)
void checkPowerManagement();

// Power mode transitions
void enterAOD();
void exitAOD();
void enterLightSleep();
void enterDeepSleep(uint64_t sleepUs = 0); // 0 = infinite
void enterHibernate();

// Wake handling
WakeSource getWakeSource();
void handleWake(WakeSource source);

// Screen power control
void screenOn();
void screenOff();
void dimScreen();
void undimScreen();

// CPU frequency scaling
void setCPUFrequency(uint8_t freqMHz); // 10, 20, 40, 80, 160, 240

// Peripheral power control
void sleepPeripherals();
void wakePeripherals();
void sleepWiFi();
void wakeWiFi();
void sleepBLE();
void wakeBLE();
void sleepSensors();
void wakeSensors();

// Battery protection
void checkBatteryProtection();
bool isBatteryCritical(); // < 5%
bool isBatteryLow();      // < 15%

// Power stats
struct PowerStats {
  uint32_t activeTimeMs = 0;
  uint32_t aodTimeMs = 0;
  uint32_t lightSleepTimeMs = 0;
  uint32_t deepSleepTimeMs = 0;
  uint32_t wakeCount = 0;
  float avgCurrentMa = 0;
};

// PowerStats powerStats;
extern PowerStats powerStats;
void resetPowerStats();
void logPowerStats();

#endif // POWER_MANAGER_H