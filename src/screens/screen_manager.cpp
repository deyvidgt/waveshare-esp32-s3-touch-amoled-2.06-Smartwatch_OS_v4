#include "screen_manager.h"
#include "../core.h"

// ============================================================================
// SCREEN REGISTRY DEFINITION
// ============================================================================

// Include all screen implementations
#include "core_screens.cpp"
#include "system_screens.cpp"
#include "connectivity_screens.cpp"
#include "sensor_screens.cpp"
#include "app_screens.cpp"
#include "game_screens.cpp"
#include "utility_screens.cpp"
#include "companion_screens.cpp"
#include "store_screens.cpp"
#include "health_screens.cpp"

#include "../input/touch_handlers.cpp"

// Registry table - maps AppState to renderer and handler
const ScreenRegistryEntry screenRegistry[] = {
  // Core
  {AppState::STATE_WELCOME,              Screens::drawWelcomeScreen,              TouchHandlers::handleWelcomeTouch,              true},
  {AppState::STATE_WATCH_FACE,           Screens::drawWatchFace,                  TouchHandlers::handleWatchFaceTouch,            true},
  {AppState::STATE_MENU,                 Screens::drawMenu,                       TouchHandlers::handleMenuTouch,                 true},
  {AppState::STATE_CONTROL_CENTER,       Screens::drawControlCenter,              TouchHandlers::handleControlCenterTouch,        true},
  {AppState::STATE_AOD,                  Screens::drawAod,                        TouchHandlers::handleAodTouch,                  true},
  {AppState::STATE_SETTINGS,             Screens::drawSettings,                   TouchHandlers::handleSettingsTouch,             true},
  {AppState::STATE_ABOUT,                Screens::drawAbout,                      TouchHandlers::handleAboutTouch,                true},

  // Sistema
  {AppState::STATE_BRIGHTNESS_CTRL,      Screens::drawBrightnessCtrl,             TouchHandlers::handleBrightnessTouch,           true},
  {AppState::STATE_POWER_SAVING,         Screens::drawPowerSaving,                TouchHandlers::handlePowerSavingTouch,          true},
  {AppState::STATE_APPEARANCE_SETTINGS,  Screens::drawAppearanceSettings,         TouchHandlers::handleAppearanceTouch,           true},
  {AppState::STATE_DATE_TIME_SETTINGS,   Screens::drawDateTimeSettings,           TouchHandlers::handleDateTimeTouch,             true},
  {AppState::STATE_SOUND_CTRL,           Screens::drawSoundCtrl,                  TouchHandlers::handleSoundTouch,                true},
  {AppState::STATE_NOTIFICATION_SETTINGS,Screens::drawNotificationSettings,       TouchHandlers::handleNotificationTouch,         true},
  {AppState::STATE_SCREEN_TIMEOUT,       Screens::drawScreenTimeout,              TouchHandlers::handleScreenTimeoutTouch,        true},

  // Conectividade
  {AppState::STATE_WIFI_ANALYZER,        Screens::drawWifiAnalyzer,               TouchHandlers::handleWifiAnalyzerTouch,         true},
  {AppState::STATE_CONNECTIVITY,         Screens::drawConnectivity,               TouchHandlers::handleConnectivityTouch,         true},
  {AppState::STATE_BLE_MEDIA_CTRL,       Screens::drawBleMediaCtrl,               TouchHandlers::handleBleMediaTouch,             true},
  {AppState::STATE_HTTP_CLIENT,          Screens::drawHttpClient,                 TouchHandlers::handleHttpClientTouch,           true},
  {AppState::STATE_BT_SCANNER,           Screens::drawBtScanner,                  TouchHandlers::handleBtScannerTouch,            true},

  // Sensores
  {AppState::STATE_HEARTRATE_SPO2,       Screens::drawHeartRateSpO2,              TouchHandlers::handleHeartRateTouch,            true},
  {AppState::STATE_STEP_COUNTER,         Screens::drawStepCounter,                TouchHandlers::handleStepCounterTouch,          true},
  {AppState::STATE_GPS_TRACKER,          Screens::drawGpsTracker,                 TouchHandlers::handleGpsTrackerTouch,           true},
  {AppState::STATE_GPS_VIEWER,           Screens::drawGpsViewer,                  TouchHandlers::handleGpsViewerTouch,            true},
  {AppState::STATE_REAL_COMPASS,         Screens::drawRealCompass,                TouchHandlers::handleRealCompassTouch,          true},
  {AppState::STATE_AIR_MOUSE,            Screens::drawAirMouse,                   TouchHandlers::handleAirMouseTouch,             true},
  {AppState::STATE_I2C_SCANNER,          Screens::drawI2CScanner,                 TouchHandlers::handleI2CScannerTouch,           true},
  {AppState::STATE_RPM_TACHOMETER,       Screens::drawRpmTachometer,              TouchHandlers::handleRpmTachometerTouch,        true},

  // Apps
  {AppState::STATE_MEDIA_PLAYER,         Screens::drawMediaPlayer,                TouchHandlers::handleMediaPlayerTouch,          true},
  {AppState::STATE_GALLERY,              Screens::drawGallery,                    TouchHandlers::handleGalleryTouch,              true},
  {AppState::STATE_VOICE_RECORDER,       Screens::drawVoiceRecorder,              TouchHandlers::handleVoiceRecorderTouch,        true},
  {AppState::STATE_TIMER,                Screens::drawTimer,                      TouchHandlers::handleTimerTouch,                true},
  {AppState::STATE_ALARM,                Screens::drawAlarm,                      TouchHandlers::handleAlarmTouch,                true},
  {AppState::STATE_STOPWATCH,            Screens::drawStopwatch,                  TouchHandlers::handleStopwatchTouch,            true},
  {AppState::STATE_CALCULATOR,           Screens::drawCalculator,                 TouchHandlers::handleCalculatorTouch,           true},
  {AppState::STATE_COMPASS,              Screens::drawCompass,                    TouchHandlers::handleCompassTouch,              true},
  {AppState::STATE_WEATHER,              Screens::drawWeather,                    TouchHandlers::handleWeatherTouch,              true},
  {AppState::STATE_FLASHLIGHT,           Screens::drawFlashlight,                 TouchHandlers::handleFlashlightTouch,           true},
  {AppState::STATE_POMODORO,             Screens::drawPomodoro,                   TouchHandlers::handlePomodoroTouch,             true},

  // Jogos
  {AppState::STATE_SNAKE,                Screens::drawSnakeGame,                  TouchHandlers::handleSnakeTouch,                true},
  {AppState::STATE_GAME_2048,            Screens::draw2048Game,                   TouchHandlers::handle2048Touch,                 true},
  {AppState::STATE_BREAKOUT,             Screens::drawBreakout,                   TouchHandlers::handleBreakoutTouch,             true},
  {AppState::STATE_TAMAGOTCHI,           Screens::drawTamagotchi,                 TouchHandlers::handleTamagotchiTouch,           true},
  {AppState::STATE_DICE,                 Screens::drawDiceGame,                   TouchHandlers::handleDiceTouch,                 true},
  {AppState::STATE_PASSWORD_GENERATOR,   Screens::drawPasswordGenerator,          TouchHandlers::handlePasswordTouch,             true},

  // Utilitários
  {AppState::STATE_GPIO_MANAGER,         Screens::drawGpioManager,                TouchHandlers::handleGpioTouch,                 true},
  {AppState::STATE_TASK_MANAGER,         Screens::drawTaskManager,                TouchHandlers::handleTaskManagerTouch,          true},
  {AppState::STATE_SERVICE_MANAGER,      Screens::drawServiceManager,             TouchHandlers::handleServiceManagerTouch,       true},
  {AppState::STATE_BOARD_VIEWER,         Screens::drawBoardViewer,                TouchHandlers::handleBoardViewerTouch,          true},
  {AppState::STATE_UNIT_CONVERTER,       Screens::drawUnitConverter,              TouchHandlers::handleUnitConverterTouch,        true},
  {AppState::STATE_VOICE_NOTES,          Screens::drawVoiceNotes,                 TouchHandlers::handleVoiceNotesTouch,           true},
  {AppState::STATE_NOTE_EDITOR,          Screens::drawNotesEditor,                TouchHandlers::handleNotesEditorTouch,          true},
  {AppState::STATE_TODO_LIST,            Screens::drawTodoList,                   TouchHandlers::handleTodoListTouch,             true},
  {AppState::STATE_ENV_MONITOR,          Screens::drawEnvMonitor,                 TouchHandlers::handleEnvMonitorTouch,           true},
  {AppState::STATE_EMF_METER,            Screens::drawEmfMeter,                   TouchHandlers::handleEmfMeterTouch,             true},
  {AppState::STATE_WIFI_SNIFFER,         Screens::drawWifiSniffer,                TouchHandlers::handleWifiSnifferTouch,          true},
  {AppState::STATE_ASTRO_COMPASS,        Screens::drawAstroCompass,               TouchHandlers::handleAstroCompassTouch,         true},
  {AppState::STATE_INSTRUMENT_TUNER,     Screens::drawInstrumentTuner,            TouchHandlers::handleInstrumentTunerTouch,      true},
  {AppState::STATE_SOS_FLASHLIGHT,       Screens::drawSosFlashlight,              TouchHandlers::handleSosFlashlightTouch,        true},
  {AppState::STATE_BLEEP_MIXER,          Screens::drawBleepMixer,                 TouchHandlers::handleBleepMixerTouch,           true},

  // Companion
  {AppState::STATE_PHONE_CALENDAR,       Screens::drawPhoneCalendar,              TouchHandlers::handlePhoneCalendarTouch,        true},
  {AppState::STATE_PHONE_NOTIFICATIONS,  Screens::drawPhoneNotifications,         TouchHandlers::handlePhoneNotificationsTouch,   true},
  {AppState::STATE_BLE_NOTIFICATIONS,    Screens::drawBleNotifications,           TouchHandlers::handleBleNotificationsTouch,     true},
  {AppState::STATE_VOICE_ASSISTANT,      Screens::drawVoiceAssistant,             TouchHandlers::handleVoiceAssistantTouch,       true},

  // Sistema/Loja
  {AppState::STATE_APP_STORE,            Screens::drawAppStore,                   TouchHandlers::handleAppStoreTouch,             true},
  {AppState::STATE_INSTALLED_APPS,       Screens::drawInstalledApps,              TouchHandlers::handleInstalledAppsTouch,        true},
  {AppState::STATE_INSTALLED_PACKAGE,    Screens::drawInstalledPackage,           TouchHandlers::handleInstalledPackageTouch,     true},
  {AppState::STATE_WALLPAPERS,           Screens::drawWallpapers,                 TouchHandlers::handleWallpapersTouch,           true},

  // Saúde
  {AppState::STATE_SLEEP_MONITOR,        Screens::drawSleepMonitor,               TouchHandlers::handleSleepMonitorTouch,         true},
  {AppState::STATE_WORKOUT,              Screens::drawWorkout,                    TouchHandlers::handleWorkoutTouch,              true},
};

const size_t screenRegistryCount = sizeof(screenRegistry) / sizeof(screenRegistry[0]);

// ============================================================================
// SCREEN MANAGER IMPLEMENTATION
// ============================================================================

const ScreenRegistryEntry* getScreenDef(AppState state) {
  for (size_t i = 0; i < screenRegistryCount; ++i) {
    if (screenRegistry[i].state == state) {
      return &screenRegistry[i];
    }
  }
  return nullptr;
}

void renderCurrentScreen() {
  const ScreenRegistryEntry* def = getScreenDef(currentScreen);
  if (!def) {
    // Fallback
    gfx->fillScreen(BLACK);
    gfx->setTextColor(RED, BLACK);
    gfx->setTextSize(2);
    gfx->setCursor(10, 10);
    gfx->print("Tela desconhecida: ");
    gfx->print((uint8_t)currentScreen);
    gfx->flush();
    needsRedraw = false;
    return;
  }

  if (def->fullScreenClear) {
    gfx->fillScreen(BLACK);
  }

  if (def->renderer) {
    def->renderer();
  }

  gfx->flush();
  needsRedraw = false;
}

bool dispatchTouch(const TouchEvent& event) {
  const ScreenRegistryEntry* def = getScreenDef(currentScreen);
  if (!def || !def->handler) {
    return false;
  }
  return def->handler(event);
}

void initAllScreens() {
  // Initialize per-screen resources
  // Load fonts, wallpapers, etc.
  for (size_t i = 0; i < screenRegistryCount; ++i) {
    // Could call init function per screen if needed
  }
}

void deinitAllScreens() {
  // Cleanup per-screen resources
}