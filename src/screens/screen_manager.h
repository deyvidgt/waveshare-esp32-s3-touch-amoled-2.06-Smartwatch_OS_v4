#ifndef SCREEN_MANAGER_H
#define SCREEN_MANAGER_H

#include "../core.h"

// ============================================================================
// SCREEN REGISTRY - Tabela de renderizadores e handlers por estado
// ============================================================================

// Forward declarations for all screen renderers
namespace Screens {
  // Core
  void drawWelcomeScreen();
  void drawWatchFace();
  void drawMenu();
  void drawControlCenter();
  void drawAod();
  void drawSettings();
  void drawAbout();

  // Sistema
  void drawBrightnessCtrl();
  void drawPowerSaving();
  void drawAppearanceSettings();
  void drawDateTimeSettings();
  void drawSoundCtrl();
  void drawNotificationSettings();
  void drawScreenTimeout();

  // Conectividade
  void drawWifiAnalyzer();
  void drawConnectivity();
  void drawBleMediaCtrl();
  void drawHttpClient();
  void drawBtScanner();

  // Sensores
  void drawHeartRateSpO2();
  void drawStepCounter();
  void drawGpsTracker();
  void drawGpsViewer();
  void drawRealCompass();
  void drawAirMouse();
  void drawI2CScanner();
  void drawRpmTachometer();

  // Apps
  void drawMediaPlayer();
  void drawGallery();
  void drawVoiceRecorder();
  void drawTimer();
  void drawAlarm();
  void drawStopwatch();
  void drawCalculator();
  void drawCompass();
  void drawWeather();
  void drawFlashlight();
  void drawPomodoro();

  // Jogos
  void drawSnakeGame();
  void draw2048Game();
  void drawBreakout();
  void drawTamagotchi();
  void drawDiceGame();
  void drawPasswordGenerator();

  // Utilitários
  void drawGpioManager();
  void drawTaskManager();
  void drawServiceManager();
  void drawBoardViewer();
  void drawUnitConverter();
  void drawVoiceNotes();
  void drawNotesEditor();
  void drawTodoList();
  void drawEnvMonitor();
  void drawEmfMeter();
  void drawWifiSniffer();
  void drawAstroCompass();
  void drawInstrumentTuner();
  void drawSosFlashlight();
  void drawBleepMixer();

  // Companion
  void drawPhoneCalendar();
  void drawPhoneNotifications();
  void drawBleNotifications();
  void drawVoiceAssistant();

  // Sistema/Loja
  void drawAppStore();
  void drawInstalledApps();
  void drawInstalledPackage();
  void drawWallpapers();

  // Saúde
  void drawSleepMonitor();
  void drawWorkout();
}

// Forward declarations for touch handlers
namespace TouchHandlers {
  bool handleWelcomeTouch(const TouchEvent& event);
  bool handleWatchFaceTouch(const TouchEvent& event);
  bool handleMenuTouch(const TouchEvent& event);
  bool handleControlCenterTouch(const TouchEvent& event);
  bool handleAodTouch(const TouchEvent& event);
  bool handleSettingsTouch(const TouchEvent& event);
  bool handleAboutTouch(const TouchEvent& event);
  
  bool handleBrightnessTouch(const TouchEvent& event);
  bool handlePowerSavingTouch(const TouchEvent& event);
  bool handleAppearanceTouch(const TouchEvent& event);
  bool handleDateTimeTouch(const TouchEvent& event);
  bool handleSoundTouch(const TouchEvent& event);
  bool handleNotificationTouch(const TouchEvent& event);
  bool handleScreenTimeoutTouch(const TouchEvent& event);
  
  bool handleWifiAnalyzerTouch(const TouchEvent& event);
  bool handleConnectivityTouch(const TouchEvent& event);
  bool handleBleMediaTouch(const TouchEvent& event);
  bool handleHttpClientTouch(const TouchEvent& event);
  bool handleBtScannerTouch(const TouchEvent& event);
  
  bool handleHeartRateTouch(const TouchEvent& event);
  bool handleStepCounterTouch(const TouchEvent& event);
  bool handleGpsTrackerTouch(const TouchEvent& event);
  bool handleGpsViewerTouch(const TouchEvent& event);
  bool handleRealCompassTouch(const TouchEvent& event);
  bool handleAirMouseTouch(const TouchEvent& event);
  bool handleI2CScannerTouch(const TouchEvent& event);
  bool handleRpmTachometerTouch(const TouchEvent& event);
  
  bool handleMediaPlayerTouch(const TouchEvent& event);
  bool handleGalleryTouch(const TouchEvent& event);
  bool handleVoiceRecorderTouch(const TouchEvent& event);
  bool handleTimerTouch(const TouchEvent& event);
  bool handleAlarmTouch(const TouchEvent& event);
  bool handleStopwatchTouch(const TouchEvent& event);
  bool handleCalculatorTouch(const TouchEvent& event);
  bool handleCompassTouch(const TouchEvent& event);
  bool handleWeatherTouch(const TouchEvent& event);
  bool handleFlashlightTouch(const TouchEvent& event);
  bool handlePomodoroTouch(const TouchEvent& event);
  
  bool handleSnakeTouch(const TouchEvent& event);
  bool handle2048Touch(const TouchEvent& event);
  bool handleBreakoutTouch(const TouchEvent& event);
  bool handleTamagotchiTouch(const TouchEvent& event);
  bool handleDiceTouch(const TouchEvent& event);
  bool handlePasswordTouch(const TouchEvent& event);
  
  bool handleGpioTouch(const TouchEvent& event);
  bool handleTaskManagerTouch(const TouchEvent& event);
  bool handleServiceManagerTouch(const TouchEvent& event);
  bool handleBoardViewerTouch(const TouchEvent& event);
  bool handleUnitConverterTouch(const TouchEvent& event);
  bool handleVoiceNotesTouch(const TouchEvent& event);
  bool handleNotesEditorTouch(const TouchEvent& event);
  bool handleTodoListTouch(const TouchEvent& event);
  bool handleEnvMonitorTouch(const TouchEvent& event);
  bool handleEmfMeterTouch(const TouchEvent& event);
  bool handleWifiSnifferTouch(const TouchEvent& event);
  bool handleAstroCompassTouch(const TouchEvent& event);
  bool handleInstrumentTunerTouch(const TouchEvent& event);
  bool handleSosFlashlightTouch(const TouchEvent& event);
  bool handleBleepMixerTouch(const TouchEvent& event);
  
  bool handlePhoneCalendarTouch(const TouchEvent& event);
  bool handlePhoneNotificationsTouch(const TouchEvent& event);
  bool handleBleNotificationsTouch(const TouchEvent& event);
  bool handleVoiceAssistantTouch(const TouchEvent& event);
  
  bool handleAppStoreTouch(const TouchEvent& event);
  bool handleInstalledAppsTouch(const TouchEvent& event);
  bool handleInstalledPackageTouch(const TouchEvent& event);
  bool handleWallpapersTouch(const TouchEvent& event);
  
  bool handleSleepMonitorTouch(const TouchEvent& event);
  bool handleWorkoutTouch(const TouchEvent& event);
}

// ============================================================================
// SCREEN DEFINITIONS ARRAY
// ============================================================================

// Screen registry entry
struct ScreenRegistryEntry {
  AppState state;
  ScreenRenderer renderer;
  TouchHandler handler;
  bool fullScreenClear;
};

// Generate registry - implemented in screen_manager.cpp
extern const ScreenRegistryEntry screenRegistry[];
extern const size_t screenRegistryCount;

// ============================================================================
// SCREEN MANAGER FUNCTIONS
// ============================================================================

// Get screen definition by state
const ScreenRegistryEntry* getScreenDef(AppState state);

// Render current screen using registry
void renderCurrentScreen();

// Dispatch touch to registered handler
bool dispatchTouch(const TouchEvent& event);

// Initialize all screens (load resources, etc.)
void initAllScreens();

// Cleanup all screens
void deinitAllScreens();

#endif // SCREEN_MANAGER_H