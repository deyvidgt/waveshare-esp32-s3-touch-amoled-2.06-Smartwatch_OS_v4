#include "power_manager.h"
#include "../core.h"
#include "../sensors/sensor_manager.h"
#include "../ble/ble_manager.h"

// ============================================================================
// POWER MANAGER IMPLEMENTATION
// ============================================================================

static uint32_t lastPowerCheck = 0;
static uint32_t aodLastUpdate = 0;

void initPowerManagement() {
  Serial.println("[POWER] Initializing power management...");
  
  // Load power config from preferences
  powerConfig.screenTimeoutActive = screenTimeoutSeconds;
  powerConfig.aodEnabled = aodEnabled;
  powerConfig.brightnessActive = screenBrightness;
  
  // Configure wake sources
  configureWakeSources();
  
  // Initialize RTC for timed wakeups
  if (rtc && rtc->begin()) {
    rtc->enableTimerInterrupt(false);
  }
  
  powerState.lastActivityTime = millis();
  powerState.cpuFreqMHz = 240;
  
  // Set initial CPU frequency
  setCpuFrequencyMhz(240);
  
  Serial.println("[POWER] Ready");
}

void checkPowerManagement() {
  uint32_t now = millis();
  uint32_t inactiveTime = now - lastActivityTime;
  
  // Update activity time on any interaction
  // (lastActivityTime updated in touch router)
  
  switch (powerState.mode) {
    case PowerMode::ACTIVE:
      // Check for screen timeout -> AOD or sleep
      if (inactiveTime >= powerConfig.screenTimeoutActive * 1000) {
        if (powerConfig.aodEnabled && !theaterMode) {
          enterAOD();
        } else {
          enterLightSleep();
        }
      }
      // Check for light sleep transition
      else if (inactiveTime >= powerConfig.lightSleepDelayMs) {
        // Dim screen
        dimScreen();
      }
      break;
      
    case PowerMode::AOD:
      // Update AOD display at low refresh rate
      if (now - aodLastUpdate >= powerConfig.aodRefreshMs) {
        if (needsRedraw || currentScreen == AppState::STATE_AOD) {
          renderCurrentScreen();
        }
        aodLastUpdate = now;
      }
      
      // Check for deep sleep transition
      if (inactiveTime >= powerConfig.deepSleepDelayMs) {
        enterDeepSleep();
      }
      break;
      
    case PowerMode::LIGHT_SLEEP:
      // In light sleep, CPU is paused - this won't run
      // Wake handled by interrupt
      break;
      
    case PowerMode::DEEP_SLEEP:
      // In deep sleep - this won't run
      break;
      
    case PowerMode::HIBERNATE:
      // In hibernate - this won't run
      break;
  }
  
  // Battery protection check
  checkBatteryProtection();
  
  lastPowerCheck = now;
}

// ============================================================================
// POWER MODE TRANSITIONS
// ============================================================================

void enterAOD() {
  Serial.println("[POWER] Entering AOD mode");
  
  powerState.mode = PowerMode::AOD;
  powerState.screenWasOn = !screenIsOff;
  powerState.aodStartTime = millis();
  
  // Switch to AOD screen
  previousScreen = currentScreen;
  setScreen(AppState::STATE_AOD);
  
  // Reduce brightness
  uint8_t aodBrightness = powerConfig.brightnessAOD;
  if (gfx) gfx->setBrightness(aodBrightness);
  
  // Reduce CPU frequency
  if (powerConfig.cpuFrequencyScaling) {
    setCPUFrequency(80); // 80MHz for AOD
  }
  
  // Sleep non-essential peripherals
  if (powerConfig.sensorAutoSleep) {
    sleepSensors();
  }
  if (powerConfig.wifiAutoSleep && WiFi.status() != WL_CONNECTED) {
    sleepWiFi();
  }
  if (powerConfig.bleAutoSleep && !phoneCompanionConnected) {
    sleepBLE();
  }
  
  // Configure touch for wake only
  // (FT3168 can wake from light sleep via interrupt)
  
  needsRedraw = true;
}

void exitAOD() {
  Serial.println("[POWER] Exiting AOD mode");
  
  powerState.mode = PowerMode::ACTIVE;
  
  // Restore brightness
  if (gfx) gfx->setBrightness(powerConfig.brightnessActive);
  
  // Restore CPU frequency
  if (powerConfig.cpuFrequencyScaling) {
    setCPUFrequency(240);
  }
  
  // Wake peripherals
  wakeSensors();
  wakeWiFi();
  wakeBLE();
  
  // Return to previous screen or watch face
  if (previousScreen != AppState::STATE_AOD) {
    setScreen(previousScreen);
  } else {
    setScreen(AppState::STATE_WATCH_FACE);
  }
  
  powerState.lastActivityTime = millis();
  needsRedraw = true;
}

void enterLightSleep() {
  Serial.println("[POWER] Entering Light Sleep");
  
  powerState.mode = PowerMode::LIGHT_SLEEP;
  
  // Turn off screen
  screenOff();
  
  // Configure wake sources
  configureWakeSources();
  
  // Enter light sleep
  // Note: ESP32-S3 light sleep keeps RTC and ULP running
  esp_sleep_enable_timer_wakeup(powerConfig.deepSleepDelayMs * 1000); // fallback timer
  
  // Enable touch wakeup (GPIO interrupt)
  if (powerConfig.wakeOnTouch) {
    // Configure FT3168 INT pin for wakeup
    gpio_wakeup_enable((gpio_num_t)TOUCH_INT, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
  }
  
  // Enable accelerometer wakeup
  if (powerConfig.wakeOnAccel && airMouseSensorReady) {
    // Configure QMI8658 interrupt for motion detection
    imu->enableMotionInterrupt();
    gpio_wakeup_enable((gpio_num_t)IMU_INT_PIN, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();
  }
  
  // Enable button wakeup
  if (powerConfig.wakeOnButton) {
    gpio_wakeup_enable((gpio_num_t)BTN_PWR, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
  }
  
  // Enter light sleep
  esp_light_sleep_start();
  
  // Execution resumes here after wake
  WakeSource source = getWakeSource();
  handleWake(source);
}

void enterDeepSleep(uint64_t sleepUs) {
  Serial.println("[POWER] Entering Deep Sleep");
  
  powerState.mode = PowerMode::DEEP_SLEEP;
  
  // Save state to RTC memory
  saveStateToRTC();
  
  // Turn off screen completely
  screenOff();
  
  // Power down peripherals
  sleepPeripherals();
  
  // Configure wake sources for deep sleep
  if (powerConfig.wakeOnTouch) {
    esp_sleep_enable_ext0_wakeup((gpio_num_t)TOUCH_INT, 0); // Low level
  }
  if (powerConfig.wakeOnButton) {
    esp_sleep_enable_ext1_wakeup(1ULL << BTN_PWR, ESP_EXT1_WAKEUP_ANY_LOW);
  }
  if (powerConfig.wakeOnRTC && sleepUs > 0) {
    esp_sleep_enable_timer_wakeup(sleepUs);
  }
  if (powerConfig.wakeOnAccel) {
    // QMI8658 can't wake from deep sleep directly
    // Need external circuit or use timer
  }
  
  // Enter deep sleep
  esp_deep_sleep_start();
  // Never returns
}

void enterHibernate() {
  Serial.println("[POWER] Entering Hibernate");
  
  powerState.mode = PowerMode::HIBERNATE;
  
  // Minimal power - only PMIC and RTC alive
  // Disable all ESP32 power domains except RTC
  
  // Configure PMIC to minimum power
  if (pmic) {
    pmic->disableALDO(1); // Display
    pmic->disableALDO(2); // Display IO
    pmic->disableALDO(3); // Touch
    pmic->disableALDO(4); // Sensors
    // Keep BLDO1 for RTC
  }
  
  // Only RTC timer or button can wake
  if (powerConfig.wakeOnRTC) {
    // RTC alarm already set
  }
  if (powerConfig.wakeOnButton) {
    esp_sleep_enable_ext0_wakeup((gpio_num_t)BTN_PWR, 0);
  }
  
  esp_deep_sleep_start();
}

// ============================================================================
// WAKE HANDLING
// ============================================================================

void configureWakeSources() {
  // Configure GPIO wakeup sources
  if (powerConfig.wakeOnTouch) {
    pinMode(TOUCH_INT, INPUT_PULLUP);
    rtc_gpio_init((gpio_num_t)TOUCH_INT);
    rtc_gpio_set_direction((gpio_num_t)TOUCH_INT, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_en((gpio_num_t)TOUCH_INT);
  }
  
  if (powerConfig.wakeOnButton) {
    pinMode(BTN_PWR, INPUT_PULLUP);
    rtc_gpio_init((gpio_num_t)BTN_PWR);
    rtc_gpio_set_direction((gpio_num_t)BTN_PWR, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_en((gpio_num_t)BTN_PWR);
  }
}

WakeSource getWakeSource() {
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  
  switch (cause) {
    case ESP_SLEEP_WAKEUP_EXT0:
      // Check which pin
      if (rtc_gpio_get_level((gpio_num_t)TOUCH_INT) == 0) return WakeSource::TOUCH;
      if (rtc_gpio_get_level((gpio_num_t)BTN_PWR) == 0) return WakeSource::BUTTON;
      return WakeSource::GPIO;
      
    case ESP_SLEEP_WAKEUP_EXT1:
      uint64_t mask = esp_sleep_get_ext1_wakeup_status();
      if (mask & (1ULL << BTN_PWR)) return WakeSource::BUTTON;
      return WakeSource::GPIO;
      
    case ESP_SLEEP_WAKEUP_TIMER:
      return WakeSource::RTC_TIMER;
      
    case ESP_SLEEP_WAKEUP_TOUCHPAD:
      return WakeSource::TOUCH;
      
    case ESP_SLEEP_WAKEUP_GPIO:
      return WakeSource::GPIO;
      
    case ESP_SLEEP_WAKEUP_BLE:
      return WakeSource::BLE;
      
    default:
      return WakeSource::NONE;
  }
}

void handleWake(WakeSource source) {
  powerState.lastWakeSource = source;
  powerState.wakeCount++;
  powerState.lastActivityTime = millis();
  
  Serial.printf("[POWER] Wake from %d\n", (int)source);
  
  // Restore CPU frequency
  setCPUFrequency(240);
  
  // Wake peripherals
  wakePeripherals();
  
  // Handle specific wake sources
  switch (source) {
    case WakeSource::TOUCH:
      // Touch wake - go to watch face
      exitAOD();
      break;
      
    case WakeSource::BUTTON:
      // Button wake - go to watch face or menu
      if (currentScreen == AppState::STATE_AOD) {
        exitAOD();
      } else {
        setScreen(AppState::STATE_WATCH_FACE);
      }
      break;
      
    case WakeSource::ACCEL:
      // Motion wake - go to watch face
      exitAOD();
      break;
      
    case WakeSource::RTC_TIMER:
      // Timer wake - check for alarms, etc.
      // Stay in current mode or go to watch face
      if (currentScreen == AppState::STATE_AOD) {
        needsRedraw = true;
      } else {
        setScreen(AppState::STATE_WATCH_FACE);
      }
      break;
      
    case WakeSource::BLE:
      // BLE wake - handle connection
      wakeBLE();
      break;
      
    default:
      // Unknown wake - go to watch face
      setScreen(AppState::STATE_WATCH_FACE);
      break;
  }
  
  needsRedraw = true;
}

// ============================================================================
// SCREEN POWER CONTROL
// ============================================================================

void screenOn() {
  if (screenIsOff) {
    screenIsOff = false;
    applyScreenBrightness();
    if (gfx) gfx->displayOn();
  }
}

void screenOff() {
  if (!screenIsOff) {
    screenIsOff = true;
    if (gfx) gfx->displayOff();
    // Or set brightness to 0
    if (gfx) gfx->setBrightness(0);
  }
}

void dimScreen() {
  if (!screenIsOff && gfx) {
    gfx->setBrightness(powerConfig.brightnessDim);
  }
}

void undimScreen() {
  if (!screenIsOff && gfx) {
    gfx->setBrightness(powerConfig.brightnessActive);
  }
}

// ============================================================================
// CPU FREQUENCY SCALING
// ============================================================================

void setCPUFrequency(uint8_t freqMHz) {
  if (freqMHz != powerState.cpuFreqMHz) {
    setCpuFrequencyMhz(freqMHz);
    powerState.cpuFreqMHz = freqMHz;
    Serial.printf("[POWER] CPU freq: %d MHz\n", freqMHz);
  }
}

// ============================================================================
// PERIPHERAL POWER CONTROL
// ============================================================================

void sleepPeripherals() {
  // Put all peripherals in low power mode
  sleepWiFi();
  sleepBLE();
  sleepSensors();
  
  // Disable display
  if (gfx) {
    gfx->displayOff();
    gfx->setBrightness(0);
  }
  
  // PMIC - reduce outputs
  if (pmic) {
    pmic->disableALDO(1); // Display VDD
    pmic->disableALDO(2); // Display VDDIO
  }
}

void wakePeripherals() {
  // Restore PMIC outputs
  if (pmic) {
    pmic->enableALDO(1);
    pmic->enableALDO(2);
    pmic->enableALDO(3);
    pmic->enableALDO(4);
  }
  
  // Wake display
  if (gfx) {
    gfx->displayOn();
    gfx->setBrightness(powerConfig.brightnessActive);
  }
  
  wakeWiFi();
  wakeBLE();
  wakeSensors();
}

void sleepWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.disconnect(true);
  }
  WiFi.mode(WIFI_OFF);
  btStop(); // Also stops BLE
}

void wakeWiFi() {
  WiFi.mode(WIFI_STA);
  String savedSsid = preferences.getString("wifi_ssid", "");
  if (!savedSsid.isEmpty()) {
    WiFi.begin(savedSsid.c_str(), preferences.getString("wifi_password", "").c_str());
  }
}

void sleepBLE() {
  // Stop BLE services
  if (bleServiceStarted) {
    // NimBLE/BLUEDROID stop
    // Implementation depends on BLE stack
  }
}

void wakeBLE() {
  if (!bleServiceStarted) {
    initBLE();
  }
}

void sleepSensors() {
  if (imu) {
    imu->disableAccel();
    imu->disableGyro();
  }
  airMouseSensorReady = false;
  max30102Ready = false;
}

void wakeSensors() {
  if (imu) {
    imu->enableAccel();
    imu->enableGyro();
  }
  airMouseSensorReady = true;
  max30102Ready = initMAX30102();
}

// ============================================================================
// BATTERY PROTECTION
// ============================================================================

void checkBatteryProtection() {
  if (batteryData.level <= 3) { // Critical: 3%
    // Emergency hibernate
    Serial.println("[POWER] CRITICAL BATTERY - HIBERNATE");
    enterHibernate();
  } else if (batteryData.level <= 10) { // Low: 10%
    // Force power saving
    if (!powerSavingMode) {
      powerSavingMode = true;
      applyScreenBrightness();
      saveSettings();
      Serial.println("[POWER] LOW BATTERY - Power saving enabled");
    }
    
    // Disable non-essential features
    sleepWiFi();
    sleepBLE();
    sleepSensors();
  }
}

bool isBatteryCritical() {
  return batteryData.level <= 5;
}

bool isBatteryLow() {
  return batteryData.level <= 15;
}

// ============================================================================
// RTC STATE SAVE/RESTORE
// ============================================================================

RTC_DATA_ATTR struct {
  uint32_t magic;
  AppState lastScreen;
  uint32_t stepCount;
  uint32_t sleepDuration;
  uint8_t brightness;
  bool aodEnabled;
} rtcState = {0};

void saveStateToRTC() {
  rtcState.magic = 0x53574154; // "SWAT"
  rtcState.lastScreen = currentScreen;
  rtcState.stepCount = dailyStepCount;
  rtcState.brightness = screenBrightness;
  rtcState.aodEnabled = aodEnabled;
}

void restoreStateFromRTC() {
  if (rtcState.magic == 0x53574154) {
    dailyStepCount = rtcState.stepCount;
    screenBrightness = rtcState.brightness;
    aodEnabled = rtcState.aodEnabled;
    // Restore screen after boot
    // setScreen(rtcState.lastScreen); // After init
  }
}

// ============================================================================
// POWER STATS
// ============================================================================

void resetPowerStats() {
  powerStats = {};
}

void logPowerStats() {
  Serial.println("=== POWER STATS ===");
  Serial.printf("Active: %lu ms\n", powerStats.activeTimeMs);
  Serial.printf("AOD: %lu ms\n", powerStats.aodTimeMs);
  Serial.printf("Light Sleep: %lu ms\n", powerStats.lightSleepTimeMs);
  Serial.printf("Deep Sleep: %lu ms\n", powerStats.deepSleepTimeMs);
  Serial.printf("Wake Count: %lu\n", powerStats.wakeCount);
  Serial.printf("Avg Current: %.1f mA\n", powerStats.avgCurrentMa);
}