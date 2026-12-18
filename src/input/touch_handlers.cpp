// Touch handlers for all screens
#include "../screens/screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"
#include "../sensors/sensor_manager.h"
#include "../power/power_manager.h"
#include "../ble/ble_manager.h"
#include "../storage/storage_manager.h"

namespace TouchHandlers {

// ============================================================================
// CORE SCREENS
// ============================================================================

bool handleWelcomeTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleWatchFaceTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Toggle AOD or show time
    if (aodEnabled) {
      setScreen(AppState::STATE_AOD);
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_CONTROL_CENTER);
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_LONG_PRESS) {
    setScreen(AppState::STATE_WALLPAPERS);
    return true;
  }
  return false;
}

bool handleMenuTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Grid: 2 cols x 5 rows per page, item size ~190x90
    int col = event.x < LCD_WIDTH / 2 ? 0 : 1;
    int row = event.y / 90; // rough
    int itemIndex = menuPage * 10 + row * 2 + col;
    
    if (itemIndex >= 60) return true; // max items
    
    // Map menu items to screens
    switch (itemIndex) {
      case 0: setScreen(AppState::STATE_HEARTRATE_SPO2); break;
      case 1: setScreen(AppState::STATE_STEP_COUNTER); break;
      case 2: setScreen(AppState::STATE_SLEEP_MONITOR); break;
      case 3: setScreen(AppState::STATE_WORKOUT); break;
      case 4: setScreen(AppState::STATE_REAL_COMPASS); break;
      case 5: setScreen(AppState::STATE_GPS_TRACKER); break;
      case 6: setScreen(AppState::STATE_GPS_VIEWER); break;
      case 7: setScreen(AppState::STATE_AIR_MOUSE); break;
      case 8: setScreen(AppState::STATE_I2C_SCANNER); break;
      case 9: setScreen(AppState::STATE_RPM_TACHOMETER); break;
      case 10: setScreen(AppState::STATE_WIFI_ANALYZER); break;
      case 11: setScreen(AppState::STATE_BT_SCANNER); break;
      case 12: setScreen(AppState::STATE_BLE_MEDIA_CTRL); break;
      case 13: setScreen(AppState::STATE_CONNECTIVITY); break;
      case 14: setScreen(AppState::STATE_HTTP_CLIENT); break;
      case 15: setScreen(AppState::STATE_MEDIA_PLAYER); break;
      case 16: setScreen(AppState::STATE_GALLERY); break;
      case 17: setScreen(AppState::STATE_VOICE_RECORDER); break;
      case 18: setScreen(AppState::STATE_CALCULATOR); break;
      case 19: setScreen(AppState::STATE_TIMER); break;
      case 20: setScreen(AppState::STATE_STOPWATCH); break;
      case 21: setScreen(AppState::STATE_ALARM); break;
      case 22: setScreen(AppState::STATE_NOTE_EDITOR); break;
      case 23: setScreen(AppState::STATE_TODO_LIST); break;
      case 24: setScreen(AppState::STATE_UNIT_CONVERTER); break;
      case 25: setScreen(AppState::STATE_PASSWORD_GENERATOR); break;
      case 26: setScreen(AppState::STATE_SNAKE); break;
      case 27: setScreen(AppState::STATE_GAME_2048); break;
      case 28: setScreen(AppState::STATE_BREAKOUT); break;
      case 29: setScreen(AppState::STATE_TAMAGOTCHI); break;
      case 30: setScreen(AppState::STATE_DICE); break;
      case 31: setScreen(AppState::STATE_FLASHLIGHT); break;
      case 32: setScreen(AppState::STATE_POMODORO); break;
      case 33: setScreen(AppState::STATE_WEATHER); break;
      case 34: setScreen(AppState::STATE_ENV_MONITOR); break;
      case 35: setScreen(AppState::STATE_EMF_METER); break;
      case 36: setScreen(AppState::STATE_WIFI_SNIFFER); break;
      case 37: setScreen(AppState::STATE_ASTRO_COMPASS); break;
      case 38: setScreen(AppState::STATE_INSTRUMENT_TUNER); break;
      case 39: setScreen(AppState::STATE_SOS_FLASHLIGHT); break;
      case 40: setScreen(AppState::STATE_BLEEP_MIXER); break;
      case 41: setScreen(AppState::STATE_GPIO_MANAGER); break;
      case 42: setScreen(AppState::STATE_TASK_MANAGER); break;
      case 43: setScreen(AppState::STATE_SERVICE_MANAGER); break;
      case 44: setScreen(AppState::STATE_BOARD_VIEWER); break;
      case 45: setScreen(AppState::STATE_PHONE_CALENDAR); break;
      case 46: setScreen(AppState::STATE_PHONE_NOTIFICATIONS); break;
      case 47: setScreen(AppState::STATE_BLE_NOTIFICATIONS); break;
      case 48: setScreen(AppState::STATE_VOICE_ASSISTANT); break;
      case 49: setScreen(AppState::STATE_APP_STORE); break;
      case 50: setScreen(AppState::STATE_INSTALLED_APPS); break;
      case 51: setScreen(AppState::STATE_WALLPAPERS); break;
      case 52: setScreen(AppState::STATE_SETTINGS); break;
      case 53: setScreen(AppState::STATE_ABOUT); break;
      default: break;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_LEFT) {
    if (menuPage < MENU_PAGE_COUNT - 1) {
        // Start scroll animation
        scrollAnimationStart = millis();
        scrollAnimationDuration = 300; // 300ms smooth scroll
        scrollTargetY = menuPage * 100 + 100; // Target position for next page
        scrollCurrentY = menuPage * 100; // Current position
        isScrolling = true;
        needsRedraw = true;
        // Schedule final state after animation
      menuPage++;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_RIGHT) {
    if (menuPage > 0) {
        // Start scroll animation
        scrollAnimationStart = millis();
        scrollAnimationDuration = 300; // 300ms smooth scroll
        scrollTargetY = (menuPage - 1) * 100 + 100; // Target position for previous page
        scrollCurrentY = menuPage * 100; // Current position
        isScrolling = true;
        needsRedraw = true;
        // Schedule final state after animation
      menuPage--;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_CONTROL_CENTER);
    return true;
  }
  return false;
}

bool handleControlCenterTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Buttons: WiFi, BT, BLE, Theater, AOD, Brightness, Power, Settings
    int btnW = 95, btnH = 70;
    int cols = 4;
    int col = event.x / btnW;
    int row = event.y / btnH;
    
    if (row >= 2) return true;
    
    int btnIndex = row * cols + col;
    switch (btnIndex) {
      case 0: // WiFi
        setScreen(AppState::STATE_WIFI_ANALYZER);
        break;
      case 1: // Bluetooth
        bluetoothEnabled = !bluetoothEnabled;
        if (bluetoothEnabled) initBLE(); else { /* deinit */ }
        saveSettings();
        requestRedraw();
        break;
      case 2: // BLE Media
        setScreen(AppState::STATE_BLE_MEDIA_CTRL);
        break;
      case 3: // Theater Mode
        theaterMode = !theaterMode;
        saveSettings();
        requestRedraw();
        break;
      case 4: // AOD
        aodEnabled = !aodEnabled;
        saveSettings();
        requestRedraw();
        break;
      case 5: // Brightness
        setScreen(AppState::STATE_BRIGHTNESS_CTRL);
        break;
      case 6: // Power Saving
        setScreen(AppState::STATE_POWER_SAVING);
        break;
      case 7: // Settings
        setScreen(AppState::STATE_SETTINGS);
        break;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleAodTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP || 
      event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleSettingsTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Settings list items
    int itemH = 50;
    int index = event.y / itemH;
    
    switch (index) {
      case 0: setScreen(AppState::STATE_BRIGHTNESS_CTRL); break;
      case 1: setScreen(AppState::STATE_POWER_SAVING); break;
      case 2: setScreen(AppState::STATE_APPEARANCE_SETTINGS); break;
      case 3: setScreen(AppState::STATE_DATE_TIME_SETTINGS); break;
      case 4: setScreen(AppState::STATE_SOUND_CTRL); break;
      case 5: setScreen(AppState::STATE_NOTIFICATION_SETTINGS); break;
      case 6: setScreen(AppState::STATE_SCREEN_TIMEOUT); break;
      case 7: setScreen(AppState::STATE_ABOUT); break;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleAboutTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP || 
      event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

// ============================================================================
// SYSTEM SCREENS
// ============================================================================

bool handleBrightnessTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Brightness slider area
    if (event.y > 100 && event.y < 160) {
      screenBrightness = constrain(map(event.x, 0, LCD_WIDTH, 0, 255), 0, 255);
      applyScreenBrightness();
      saveSettings();
      requestRedraw();
      return true;
    }
    // Preset buttons
    if (event.y > 180 && event.y < 240) {
      if (event.x < 130) screenBrightness = 50;
      else if (event.x < 260) screenBrightness = 128;
      else screenBrightness = 255;
      applyScreenBrightness();
      saveSettings();
      requestRedraw();
      return true;
    }
    // Auto brightness toggle
    if (event.y > 260 && event.y < 320) {
      // Toggle auto brightness
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handlePowerSavingTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    int itemH = 55;
    int index = event.y / itemH;
    
    switch (index) {
      case 0: // Power saving mode
        powerSavingMode = !powerSavingMode;
        if (powerSavingMode) {
          setPowerMode(PowerMode::LIGHT_SLEEP);
        } else {
          setPowerMode(PowerMode::ACTIVE);
        }
        saveSettings();
        requestRedraw();
        break;
      case 1: // CPU Frequency
        // Cycle through frequencies
        requestRedraw();
        break;
      case 2: // Sleep timeout
        setScreen(AppState::STATE_SCREEN_TIMEOUT);
        break;
      case 3: // Deep sleep
        // Confirm deep sleep
        break;
    }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handleAppearanceTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Accent color selector (y: 80 to 140, x: 20 to 390)
    if (event.y > 80 && event.y < 140) {
      int idx = (event.x - 20) / 45;
      if (idx >= 0 && idx < APPEARANCE_COLOR_COUNT) {
        appearanceColorIndex = idx;
        saveSettings();
        requestRedraw();
        return true;
      }
    }
    // Watch face style buttons (< / >)
    if (event.y > 200 && event.y < 270) {
      if (event.x >= 20 && event.x <= 110) {
        watchFaceStyle = (watchFaceStyle > 0) ? (watchFaceStyle - 1) : (WATCH_FACE_STYLE_COUNT - 1);
        saveSettings();
        requestRedraw();
        return true;
      } else if (event.x >= 290 && event.x <= 380) {
        watchFaceStyle = (watchFaceStyle + 1) % WATCH_FACE_STYLE_COUNT;
        saveSettings();
        requestRedraw();
        return true;
      }
    }
    // Wallpaper selector tap
    if (event.y >= 270 && event.y < 310) {
      wallpaperIndex = (wallpaperIndex + 1) % WALLPAPER_COUNT;
      saveSettings();
      requestRedraw();
      return true;
    }
    // Font selector tap
    if (event.y >= 310 && event.y < 360) {
      selectedFontIndex = (selectedFontIndex + 1) % FONT_OPTION_COUNT;
      saveSettings();
      requestRedraw();
      return true;
    }
    // Back button
    if (event.y >= 430 && event.x >= 20 && event.x <= 140) {
      setScreen(AppState::STATE_SETTINGS);
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handleDateTimeTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Time/date picker areas
    // Simplified - would need full picker implementation
    if (event.y > 100 && event.y < 200) {
      // Time picker
      editingUserName = true; // reuse for time editing
      nameInput = "";
      nameEditReturnScreen = AppState::STATE_DATE_TIME_SETTINGS;
      setScreen(AppState::STATE_DATE_TIME_SETTINGS); // stay
      return true;
    }
    if (event.y > 200 && event.y < 300) {
      // Date picker
      return true;
    }
    if (event.y > 300 && event.y < 360) {
      // Timezone
      return true;
    }
    if (event.y > 360 && event.y < 420) {
      // Sync NTP
      configTimezone(timezoneOffsetSeconds);
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handleSoundTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Volume slider
    if (event.y > 80 && event.y < 140) {
      soundLevel = constrain(map(event.x, 0, LCD_WIDTH, 0, 100), 0, 100);
      saveSettings();
      requestRedraw();
      return true;
    }
    // Mute toggle
    if (event.y > 160 && event.y < 220) {
      bleepMuted = !bleepMuted;
      saveSettings();
      requestRedraw();
      return true;
    }
    // System sounds
    if (event.y > 240 && event.y < 300) {
      // Toggle touch sounds
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handleNotificationTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Toggle notifications
    notificationsEnabled = !notificationsEnabled;
    saveSettings();
    requestRedraw();
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

bool handleScreenTimeoutTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Timeout options: 10s, 30s, 1m, 2m, 5m, 10m, Never
    int options[] = {10, 30, 60, 120, 300, 600, 0};
    int idx = event.x / (LCD_WIDTH / 7);
    if (idx >= 0 && idx < 7) {
      screenTimeoutSeconds = options[idx];
      saveSettings();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_SETTINGS);
    return true;
  }
  return false;
}

// ============================================================================
// CONNECTIVITY SCREENS
// ============================================================================

bool handleWifiAnalyzerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 400) {
      // Scan button
      wifiScanning = true;
      WiFi.scanNetworks(true);
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleConnectivityTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Toggle WiFi, BT, BLE
    if (event.y > 100 && event.y < 160) {
      // WiFi
      return true;
    }
    if (event.y > 180 && event.y < 240) {
      // Bluetooth
      bluetoothEnabled = !bluetoothEnabled;
      saveSettings();
      requestRedraw();
      return true;
    }
    if (event.y > 260 && event.y < 320) {
      // BLE
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleBleMediaTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Media controls
    if (event.y > 200 && event.y < 280) {
      if (event.x < 136) sendBleMediaCommand(0x01); // Prev
      else if (event.x < 272) sendBleMediaCommand(0x02); // Play/Pause
      else sendBleMediaCommand(0x03); // Next
      return true;
    }
    // Volume
    if (event.y > 300 && event.y < 360) {
      if (event.x < 200) sendBleMediaCommand(0x04); // Vol down
      else sendBleMediaCommand(0x05); // Vol up
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleHttpClientTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Simple HTTP GET test
    if (event.y > 200 && event.y < 260) {
      // Trigger HTTP request
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleBtScannerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 400) {
      // Scan
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

// ============================================================================
// SENSOR SCREENS
// ============================================================================

bool handleHeartRateTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      // Re-measure button
      max30102Status = "Medindo...";
      // Trigger new measurement
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleStepCounterTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      // Reset daily counter (with confirmation)
      dailyStepCount = 0;
      stepDateKey = getDateKey();
      saveStepCount();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleGpsTrackerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      // Start/Stop tracking
      if (!gpsServiceStarted) {
        gpsServiceStarted = true;
        // Start GPS logging
      } else {
        gpsServiceStarted = false;
        // Stop and save track
      }
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleGpsViewerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleRealCompassTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      // Calibrate
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleAirMouseTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      airMouseEnabled = !airMouseEnabled;
      saveSettings();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleI2CScannerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 420) {
      // Rescan
      i2cAddressCount = 0;
      scanI2CBus();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleRpmTachometerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

// ============================================================================
// APP SCREENS
// ============================================================================

bool handleMediaPlayerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Controls
    if (event.y > 250 && event.y < 320) {
      if (event.x < 130) { /* Prev */ }
      else if (event.x < 210) { /* Play/Pause */ }
      else if (event.x < 290) { /* Next */ }
      else { /* Shuffle */ }
      return true;
    }
    // Volume
    if (event.y > 360 && event.y < 380) {
      soundLevel = constrain(map(event.x, 30, 380, 0, 100), 0, 100);
      saveSettings();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleGalleryTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleVoiceRecorderTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 250 && event.y < 320) {
      // Start/Stop recording
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleTimerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Preset buttons
    if (event.y > 200 && event.y < 250) {
      if (event.x < 100) { timerDuration = 60; }
      else if (event.x < 200) { timerDuration = 300; }
      else if (event.x < 280) { timerDuration = 600; }
      else { timerDuration = 1800; }
      timerRemaining = timerDuration;
      requestRedraw();
      return true;
    }
    // +/- buttons
    if (event.y > 260 && event.y < 310) {
      if (event.x < 205) { timerDuration = max(0, timerDuration - 60); }
      else { timerDuration += 60; }
      timerRemaining = timerDuration;
      requestRedraw();
      return true;
    }
    // Start/Stop/Reset
    if (event.y > 330 && event.y < 390) {
      if (event.x < 205) { // Start/Pause/Continue
        if (timerRunning) timerRunning = false;
        else {
          timerStart = millis();
          timerRunning = true;
        }
      } else { // Reset
        timerRunning = false;
        timerRemaining = timerDuration;
      }
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleAlarmTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleStopwatchTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 220 && event.y < 280) {
      if (event.x < 190) { // Start/Pause
        if (running) { running = false; }
        else { startTime = millis() - elapsed; running = true; }
      } else { // Lap/Reset
        if (running) {
          if (lapCount < 10) laps[lapCount++] = elapsed;
        } else {
          running = false;
          elapsed = 0;
          lapCount = 0;
        }
      }
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleCalculatorTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Number pad and operations
    // Simplified
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleCompassTouch(const TouchEvent& event) {
  return handleRealCompassTouch(event);
}

bool handleWeatherTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 340 && event.y < 400) {
      // Refresh weather
      weatherStatus = "Atualizando...";
      // Trigger weather fetch
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleFlashlightTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Exit on any tap
    setScreen(AppState::STATE_WATCH_FACE);
    gfx->setBrightness(displayBrightness);
    return true;
  }
  return false;
}

bool handlePomodoroTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 410) {
      if (event.x < 190) { // Start/Pause/Continue
        if (running) running = false;
        else {
          startTime = millis() - (isWork ? 25*60 - pomodoroTime : 5*60 - pomodoroTime) * 1000;
          running = true;
        }
      } else { // Reset
        running = false;
        pomodoroTime = isWork ? 25 * 60 : 5 * 60;
      }
      requestRedraw();
      return true;
    }
    // Presets
    if (event.y > 420 && event.y < 460) {
      if (event.x < 100) { isWork = true; pomodoroTime = 25 * 60; }
      else if (event.x < 200) { isWork = false; pomodoroTime = 5 * 60; }
      else if (event.x < 290) { isWork = true; pomodoroTime = 15 * 60; }
      else { isWork = true; pomodoroTime = 10 * 60; }
      running = false;
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

// ============================================================================
// GAME SCREENS
// ============================================================================

bool handleSnakeTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (snakeGameOver) {
      initSnakeGame();
      requestRedraw();
      return true;
    }
    // Back button area
    if (event.x > 350 && event.y < 30) {
      setScreen(AppState::STATE_MENU);
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    if (snakeDir != 1) snakeDir = 3; // Up
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    if (snakeDir != 3) snakeDir = 1; // Down
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_LEFT) {
    if (snakeDir != 0) snakeDir = 2; // Left
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_RIGHT) {
    if (snakeDir != 2) snakeDir = 0; // Right
    return true;
  }
  return false;
}

bool handle2048Touch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    if (move2048(0, -1)) requestRedraw();
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    if (move2048(0, 1)) requestRedraw();
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_LEFT) {
    if (move2048(-1, 0)) requestRedraw();
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_RIGHT) {
    if (move2048(1, 0)) requestRedraw();
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.x > 350 && event.y < 30) {
      setScreen(AppState::STATE_MENU);
      return true;
    }
  }
  return false;
}

bool handleBreakoutTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (breakoutGameOver || breakoutWon) {
      initBreakout();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_LEFT) {
    paddleX = max(0, paddleX - 30);
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_RIGHT) {
    paddleX = min(LCD_WIDTH - 80, paddleX + 30);
    return true;
  }
  return false;
}

bool handleTamagotchiTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 400 && event.y < 440) {
      if (event.x < 90) { // Eat
        tamaHunger = min(100, tamaHunger + 30);
        tamaState = 4;
      } else if (event.x < 170) { // Play
        tamaHappiness = min(100, tamaHappiness + 30);
        tamaState = 1;
      } else if (event.x < 250) { // Sleep
        tamaEnergy = min(100, tamaEnergy + 40);
        tamaState = 3;
      } else { // Medicine
        tamaHealth = min(100, tamaHealth + 20);
        tamaState = 1;
      }
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleDiceTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 410) {
      if (!diceRolling) {
        diceRolling = true;
        diceRollStart = millis();
      }
      return true;
    }
    // Dice type selectors
    if (event.y > 420 && event.y < 460) {
      // Change dice type
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handlePasswordTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 60 && event.y < 100) {
      if (event.x < 190) genUpper = !genUpper;
      else genLower = !genLower;
      generatePassword();
      requestRedraw();
      return true;
    }
    if (event.y > 110 && event.y < 150) {
      if (event.x < 190) genNumbers = !genNumbers;
      else genSymbols = !genSymbols;
      generatePassword();
      requestRedraw();
      return true;
    }
    if (event.y > 190 && event.y < 230) {
      if (event.x < 100) genPassLen = max(4, genPassLen - 1);
      else if (event.x < 190) genPassLen = min(64, genPassLen + 1);
      generatePassword();
      requestRedraw();
      return true;
    }
    if (event.y > 250 && event.y < 300) {
      generatePassword();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

// ============================================================================
// UTILITY SCREENS
// ============================================================================

bool handleGpioTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleTaskManagerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleServiceManagerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Toggle services
    int idx = event.y / 45;
    if (idx >= 0 && idx < 8) {
      // Toggle corresponding service
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleBoardViewerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleUnitConverterTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Category tabs
    if (event.y > 40 && event.y < 70) {
      int idx = event.x / 64;
      if (idx >= 0 && idx < 6) {
        convCategory = idx;
        requestRedraw();
        return true;
      }
    }
    // Number pad
    if (event.y > 320) {
      int row = (event.y - 320) / 55;
      int col = event.x / 95;
      // Handle number input
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleVoiceNotesTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleNotesEditorTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 400 && event.y < 440) {
      if (event.x < 130) { /* Save */ }
      else if (event.x < 260) { /* Load */ }
      else { /* Clear */ }
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleTodoListTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Toggle todo
    int idx = (event.y - 45) / 25;
    if (idx >= 0 && idx < todoCount) {
      todoDone[idx] = !todoDone[idx];
      requestRedraw();
      return true;
    }
    // Add
    if (event.y > 400 && event.y < 440 && event.x < 140) {
      // Add new todo
      return true;
    }
    // Clear done
    if (event.y > 400 && event.y < 440 && event.x > 150 && event.x < 270) {
      // Clear completed
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleEnvMonitorTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleEmfMeterTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleWifiSnifferTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 410) {
      wifiSniffing = !wifiSniffing;
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleAstroCompassTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleInstrumentTunerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleSosFlashlightTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 100 && event.y < 160) {
      if (event.x < 200) { // SOS toggle
        sosActive = !sosActive;
        if (sosActive) {
          gfx->setBrightness(255);
        } else {
          gfx->setBrightness(displayBrightness);
        }
      } else { // Flashlight
        gfx->fillScreen(WHITE);
        gfx->setBrightness(255);
      }
      requestRedraw();
      return true;
    }
    if (event.y > 180 && event.y < 240) {
      // Strobe/Beacon
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    sosActive = false;
    gfx->setBrightness(displayBrightness);
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

bool handleBleepMixerTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_MENU);
    return true;
  }
  return false;
}

// ============================================================================
// COMPANION SCREENS
// ============================================================================

bool handlePhoneCalendarTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 350 && event.y < 400) {
      // Sync
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handlePhoneNotificationsTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 400 && event.y < 440) {
      // Clear all
      phoneNotifCount = 0;
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleBleNotificationsTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 380 && event.y < 430) {
      // Send test notification
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleVoiceAssistantTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 290 && event.y < 360) {
      if (!voiceListening) {
        voiceListening = true;
        voiceStartTime = millis();
        voiceResult = "";
      } else {
        voiceListening = false;
        voiceResult = "Comando reconhecido";
      }
      requestRedraw();
      return true;
    }
    if (voiceListening && event.y > 320 && event.y < 380) {
      voiceListening = false;
      voiceResult = "Cancelado";
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    voiceListening = false;
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

// ============================================================================
// STORE SCREENS
// ============================================================================

bool handleAppStoreTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Category tabs
    if (event.y > 40 && event.y < 68) {
      int idx = (event.x - 5) / 65;
      if (idx >= 0 && idx < 6) {
        storeCategory = idx;
        storeScroll = 0;
        requestRedraw();
        return true;
      }
    }
    // App items
    if (event.y > 80 && event.y < 380) {
      int idx = (event.y - 80) / 55 + storeScroll;
      if (idx < storeAppCount) {
        storeSelected = idx;
        // Install/Update action
        requestRedraw();
        return true;
      }
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_UP) {
    if (storeScroll > 0) { storeScroll--; requestRedraw(); }
    return true;
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    if (storeScroll + 6 < storeAppCount) { storeScroll++; requestRedraw(); }
    else { setScreen(AppState::STATE_WATCH_FACE); }
    return true;
  }
  return false;
}

bool handleInstalledAppsTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    int idx = (event.y - 65) / 45;
    if (idx >= 0 && idx < installedAppCount) {
      installedSelected = idx;
      requestRedraw();
      return true;
    }
    // Actions
    if (event.y > 400 && event.y < 440) {
      if (event.x < 140) {
        // Uninstall (if not system)
      } else if (event.x < 270) {
        // Details
        setScreen(AppState::STATE_INSTALLED_PACKAGE);
        return true;
      } else {
        // Update
      }
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleInstalledPackageTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 330 && event.y < 380) {
      if (event.x < 200) { /* Uninstall/Force stop */ }
      else { /* Clear cache/Data */ }
      return true;
    }
    if (event.y > 390 && event.y < 430) {
      // View logs
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_INSTALLED_APPS);
    return true;
  }
  return false;
}

bool handleWallpapersTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    // Categories
    if (event.y > 40 && event.y < 68) {
      int idx = (event.x - 5) / 65;
      if (idx >= 0 && idx < 6) {
        wallpaperCategory = idx;
        requestRedraw();
        return true;
      }
    }
    // Wallpaper grid
    if (event.y > 80 && event.y < 440) {
      int col = (event.x - 20) / 195;
      int row = (event.y - 80) / 120;
      int idx = row * 2 + col;
      if (idx >= 0 && idx < 6) {
        wallpaperSelected = idx;
        requestRedraw();
        return true;
      }
    }
    // Apply
    if (event.y > 400 && event.y < 440 && event.x > 80 && event.x < 330) {
      // Apply selected wallpaper
      wallpaperIndex = wallpaperSelected; // simplified
      saveSettings();
      requestRedraw();
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

// ============================================================================
// HEALTH SCREENS
// ============================================================================

bool handleSleepMonitorTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (event.y > 320 && event.y < 380) {
      if (!sleepTracking) {
        sleepTracking = true;
        sleepStartTime = millis();
      } else {
        sleepTracking = false;
        // Save sleep session
      }
      requestRedraw();
      return true;
    }
    if (event.y > 400 && event.y < 440) {
      if (event.x < 150) { // Nap
        // Start short nap tracking
      } else if (event.x < 280) { // History
        // Show history
      } else { // Export
        // Export data
      }
      return true;
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    setScreen(AppState::STATE_WATCH_FACE);
    return true;
  }
  return false;
}

bool handleWorkoutTouch(const TouchEvent& event) {
  if (event.gesture == TouchGesture::GESTURE_TAP) {
    if (!workoutActive) {
      // Select workout type
      int row = (event.y - 75) / 65;
      int col = (event.x - 20) / 195;
      int idx = row * 2 + col;
      if (idx >= 0 && idx < 10) {
        workoutSelected = idx;
        requestRedraw();
        return true;
      }
      // GPS toggle
      if (event.y > 390 && event.y < 430) {
        workoutGPS = !workoutGPS;
        requestRedraw();
        return true;
      }
      // Start
      if (event.y > 400 && event.y < 450 && event.x > 100 && event.x < 310) {
        workoutActive = true;
        workoutStartTime = millis();
        workoutTotalPaused = 0;
        workoutCalories = 0;
        workoutDistance = 0;
        workoutAvgHR = 0;
        workoutMaxHR = 0;
        requestRedraw();
        return true;
      }
    } else {
      // Active workout controls
      if (event.y > 350 && event.y < 410) {
        if (event.x < 140) { // Pause
          if (workoutActive) {
            workoutActive = false;
            workoutPausedTime = millis();
          }
        } else if (event.x < 260) { // Lap
          // Record lap
        } else { // End
          workoutActive = false;
          // Save workout
        }
        requestRedraw();
        return true;
      }
    }
  }
  if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN) {
    if (!workoutActive) {
      setScreen(AppState::STATE_WATCH_FACE);
    }
    return true;
  }
  return false;
}

} // namespace TouchHandlers