/*
  Smartwatch OS v4 - Modular Arduino Firmware
  Hardware: Waveshare ESP32-S3 Touch AMOLED 2.06 (SKU 31957)
  Display: CO5300 QSPI 410x502
  Touch: FT3168 I2C
  IMU: QMI8658
  PMIC: AXP2101 (XPowersLib)
  RTC: PCF85063
  Audio: ES8311 I2S
  GPS: UART
  Storage: LittleFS + TF Card (SDMMC)
*/

#include "src/core.h"
#include "src/screens/screen_manager.h"
#include "src/input/touch_router.h"
#include "src/sensors/sensor_manager.h"
#include "src/ble/ble_manager.h"
#include "src/storage/storage_manager.h"
#include "src/power/power_manager.h"
#include "src/utils/system_utils.h"

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n\n=== Smartwatch OS v4 Starting ===");
  Serial.printf("Firmware: %s\n", FIRMWARE_VERSION);
  Serial.printf("Chip: ESP32-S3, PSRAM: %d MB\n", ESP.getPsramSize() / (1024*1024));

  // Initialize hardware in order of dependency
  if (!initI2C()) {
    Serial.println("[FATAL] I2C init failed");
    while(1) delay(1000);
  }

  if (!initPMIC()) {
    Serial.println("[WARN] PMIC init failed, continuing...");
  }

  if (!initDisplay()) {
    Serial.println("[FATAL] Display init failed");
    while(1) delay(1000);
  }

  if (!initLittleFS()) {
    Serial.println("[WARN] LittleFS init failed");
  }

  if (!initSDMMC()) {
    Serial.println("[WARN] TF Card not mounted");
  }

  if (!initTouch()) {
    Serial.println("[WARN] Touch init failed");
  }

  // Initialize preferences
  preferences.begin("smartwatch", false);
  loadSettings();

  // Initialize sensors
  initSensorManager();

  // Initialize BLE
  initBLEManager();

  // Initialize WiFi
  initWiFi();

  // Initialize OTA
  initOTA();

  // Initialize screen manager
  initAllScreens();

  // Initialize power management
  initPowerManagement();

  // Initialize storage manager
  initStorageManager();

  // Initialize touch router
  initTouchRouter();

  // Load persistent data
  loadTamagotchi();
  loadNotes();
  loadWallpapers();
  loadAppPackages();

  // Initial screen
  setScreen(AppState::STATE_WELCOME);
  needsRedraw = true;

  Serial.println("=== Setup Complete ===\n");
}

// ============================================================================
// MAIN LOOP
// ============================================================================
void loop() {
  uint32_t loopStart = millis();

  // Handle OTA
  ArduinoOTA.handle();

  // Read and route touch event (includes gesture recognition)
  TouchEvent touchEvent = readTouchEvent();
  if (touchEvent.valid || touchEvent.gesture != TouchGesture::GESTURE_NONE) {
    routeTouchEvent(touchEvent);
  }

  // Update sensors
  updateSensors();

  // Update BLE
  updateBLE();

  // Check screen timeout / power management
  checkPowerManagement();

  // Render current screen if needed
  if (needsRedraw) {
    renderCurrentScreen();
  }

  // Small delay to prevent watchdog issues
  uint32_t loopTime = millis() - loopStart;
  if (loopTime < 10) delay(10 - loopTime);
}

// ============================================================================
// CORE IMPLEMENTATIONS (moved from core.cpp for Arduino compatibility)
// ============================================================================

// Include implementations
#include "src/core.cpp"
#include "src/screens/screen_manager.cpp"
#include "src/input/touch_router.cpp"
#include "src/sensors/sensor_manager.cpp"
#include "src/ble/ble_manager.cpp"
#include "src/storage/storage_manager.cpp"
#include "src/power/power_manager.cpp"
#include "src/utils/system_utils.cpp"