#ifndef CORE_H
#define CORE_H

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
// #include <TFT_eSPI.h> - Using Arduino_GFX instead

// ============================================================================
// CONFIGURAÇÕES DE HARDWARE (Waveshare ESP32-S3 Touch AMOLED 2.06 - SKU 31957)
// ============================================================================

// Display CO5300 QSPI
#define LCD_WIDTH  410
#define LCD_HEIGHT 502

// QSPI Display Pins (CO5300)
#define LCD_CS     12
#define LCD_SCLK   11
#define LCD_SDIO0  4
#define LCD_SDIO1  5
#define LCD_SDIO2  6
#define LCD_SDIO3  7
#define LCD_RST    8  // -1 if not used (handled by PMIC)

// Touch FT3168 I2C
#define TOUCH_SDA  15
#define TOUCH_SCL  14
#define TOUCH_ADDR 0x38  // FT3168 I2C address
#define TOUCH_RST  9     // Touch reset pin
#define TOUCH_INT  38    // Touch interrupt pin (TP_INT on Waveshare ESP32-S3 Touch AMOLED 2.06)

// I2C Bus (shared: Touch, IMU, RTC, PMIC, Audio)
#define IIC_SDA    15
#define IIC_SCL    14

// I2S Audio ES8311
#define I2S_BCLK   41
#define I2S_WS     45
#define I2S_DOUT   40
#define I2S_DIN    42
#define I2S_PA     46

// GPS UART
#define GPS_RX     44
#define GPS_TX     43

// GPS Serial
extern HardwareSerial gpsSerial;

// TF Card SDMMC
#define SDMMC_CS   17
#define SDMMC_MOSI 1
#define SDMMC_MISO 3
#define SDMMC_SCK  2

// Buttons
#define BTN_PWR    0   // PWR button (side)
#define BTN_BOOT   21  // BOOT button (side)

// PMIC AXP2101 (XPowersLib)
#define PMIC_ADDR  0x34

// RTC PCF85063
#define RTC_ADDR   0x51

// IMU QMI8658
#define IMU_ADDR   0x6B
#define IMU_INT    39    // IMU interrupt pin (if available on this board)

// Battery
#define BATT_ADC_PIN 1  // ADC pin for battery voltage (if available)

// ============================================================================
// COLOR DEFINITIONS (Arduino_GFX compatible - 16-bit RGB565)
// ============================================================================

#define BLACK       0x0000
#define WHITE       0xFFFF
#define RED         0xF800
#define GREEN       0x07E0
#define BLUE        0x001F
#define YELLOW      0xFFE0
#define CYAN        0x07FF
#define MAGENTA     0xF81F
#define ORANGE      0xFD20
#define DARKGREY    0x7BEF
#define LIGHTGREY   0xC618
#define TFT_BLACK   BLACK
#define TFT_WHITE   WHITE
#define TFT_RED     RED
#define TFT_GREEN   GREEN
#define TFT_BLUE    BLUE
#define TFT_YELLOW  YELLOW
#define TFT_CYAN    CYAN
#define TFT_MAGENTA MAGENTA
#define TFT_ORANGE  ORANGE
#define TFT_DARKGREY DARKGREY
#define TFT_LIGHTGREY LIGHTGREY

// Custom colors
#define COLOR_0x1082  0x1082
#define COLOR_0x2104  0x2104
#define COLOR_0x5DFA  0x5DFA
#define COLOR_0x7BEF  0x7BEF

// ============================================================================
// CONSTANTES DO SISTEMA
// ============================================================================

#define FIRMWARE_VERSION "4.0.0"
#define TASK_SNAPSHOT_CAPACITY 16
#define NOTE_COUNT 10
#define WALLPAPER_COUNT 9
#define APPEARANCE_COLOR_COUNT 8
#define WATCH_FACE_STYLE_COUNT 4
#define FONT_OPTION_COUNT 4
#define MENU_PAGE_COUNT 10
#define SNAKE_COLUMNS 12
#define SNAKE_ROWS 14
#define SNAKE_MAX_LENGTH 100
#define BREAKOUT_ROWS 4
#define BREAKOUT_COLUMNS 7
#define APP_STORE_ITEMS_PER_PAGE 3

// ============================================================================
// ENUMS E TIPOS
// ============================================================================

enum class AppState : uint8_t {
  // Core
  STATE_WELCOME = 0,
  STATE_WATCH_FACE,
  STATE_MENU,
  STATE_CONTROL_CENTER,
  STATE_AOD,
  STATE_SETTINGS,
  STATE_ABOUT,

  // Sistema
  STATE_BRIGHTNESS_CTRL,
  STATE_POWER_SAVING,
  STATE_APPEARANCE_SETTINGS,
  STATE_DATE_TIME_SETTINGS,
  STATE_SOUND_CTRL,
  STATE_NOTIFICATION_SETTINGS,
  STATE_SCREEN_TIMEOUT,

  // Conectividade
  STATE_WIFI_ANALYZER,
  STATE_CONNECTIVITY,
  STATE_BLE_MEDIA_CTRL,
  STATE_HTTP_CLIENT,
  STATE_BT_SCANNER,

  // Sensores
  STATE_HEARTRATE_SPO2,
  STATE_STEP_COUNTER,
  STATE_GPS_TRACKER,
  STATE_GPS_VIEWER,
  STATE_REAL_COMPASS,
  STATE_AIR_MOUSE,
  STATE_I2C_SCANNER,
  STATE_RPM_TACHOMETER,

  // Apps
  STATE_MEDIA_PLAYER,
  STATE_GALLERY,
  STATE_VOICE_RECORDER,
  STATE_TIMER,
  STATE_ALARM,
  STATE_STOPWATCH,
  STATE_CALCULATOR,
  STATE_COMPASS,
  STATE_WEATHER,
  STATE_FLASHLIGHT,
  STATE_POMODORO,

  // Jogos
  STATE_SNAKE,
  STATE_GAME_2048,
  STATE_BREAKOUT,
  STATE_TAMAGOTCHI,
  STATE_DICE,
  STATE_PASSWORD_GENERATOR,

  // Utilitários
  STATE_GPIO_MANAGER,
  STATE_TASK_MANAGER,
  STATE_SERVICE_MANAGER,
  STATE_BOARD_VIEWER,
  STATE_UNIT_CONVERTER,
  STATE_VOICE_NOTES,
  STATE_NOTE_EDITOR,
  STATE_TODO_LIST,
  STATE_ENV_MONITOR,
  STATE_EMF_METER,
  STATE_WIFI_SNIFFER,
  STATE_ASTRO_COMPASS,
  STATE_INSTRUMENT_TUNER,
  STATE_SOS_FLASHLIGHT,
  STATE_BLEEP_MIXER,

  // Companion
  STATE_PHONE_CALENDAR,
  STATE_PHONE_NOTIFICATIONS,
  STATE_BLE_NOTIFICATIONS,
  STATE_VOICE_ASSISTANT,

  // Sistema/Loja
  STATE_APP_STORE,
  STATE_INSTALLED_APPS,
  STATE_INSTALLED_PACKAGE,
  STATE_WALLPAPERS,

  // Saúde
  STATE_SLEEP_MONITOR,
  STATE_WORKOUT,

  STATE_COUNT // Sempre por último
};

// Touch gestures
enum class TouchGesture : uint8_t {
  GESTURE_NONE = 0,
  GESTURE_SWIPE_DOWN = 0x01,
  GESTURE_SWIPE_UP   = 0x02,
  GESTURE_SWIPE_LEFT = 0x03,
  GESTURE_SWIPE_RIGHT = 0x04,
  GESTURE_TAP        = 0x05,
  GESTURE_LONG_PRESS = 0x06
};

// Touch event
struct TouchEvent {
  uint16_t x, y;
  TouchGesture gesture;
  uint32_t timestamp;
  bool valid;
};

// Screen renderer function pointer
using ScreenRenderer = void (*)();
using TouchHandler = bool (*)(const TouchEvent&); // return true if handled

// Screen definition
struct ScreenDef {
  AppState state;
  ScreenRenderer renderer;
  TouchHandler touchHandler;
  bool fullScreenClear; // true = fillScreen black before render
};

// ============================================================================
// ESTRUTURAS DE DADOS GLOBAIS
// ============================================================================

// Wallpaper
struct WallpaperEntry {
  const char* name;
  const char* path; // LittleFS path
  uint16_t previewColor;
};

// App Package
struct AppPackageEntry {
  String id;
  String name;
  String description;
  String version;
  String author;
  String entryPoint; // main .ino/.cpp file in package
  bool installed;
  uint32_t installSize;
};

// Calendar Event
struct CalendarEvent {
  String title;
  String startTime;
  String endTime;
  String location;
};

// Notification
struct PhoneNotification {
  String app;
  String title;
  String body;
  uint32_t timestamp;
};

// Task snapshot
struct TaskSnapshot {
  char pcTaskName[16];
  UBaseType_t uxCurrentPriority;
  uint16_t usStackHighWaterMark;
};

// Font option
struct FontOption {
  const char* name;
  const char* path; // LittleFS path
  uint8_t size;
};

// Appearance colors
extern const uint16_t APPEARANCE_ACCENT_COLORS[APPEARANCE_COLOR_COUNT];
extern const char* APPEARANCE_COLOR_NAMES[APPEARANCE_COLOR_COUNT];
extern const char* WATCH_FACE_STYLE_NAMES[WATCH_FACE_STYLE_COUNT];
extern const FontOption FONT_OPTIONS[FONT_OPTION_COUNT];

// ============================================================================
// VARIÁVEIS GLOBAIS (extern)
// ============================================================================

// Display
extern TFT_eSPI lcd;

// Preferences
extern Preferences preferences;

// Estado atual
extern AppState currentScreen;
extern AppState previousScreen;
extern uint8_t menuPage;
extern bool needsRedraw;
extern bool screenIsOff;
extern bool theaterMode;
extern bool bluetoothEnabled;
extern bool aodEnabled;
extern bool powerSavingMode;

// Touch
extern uint32_t lastTouchDebounce;
extern uint32_t lastActivityTime;

// Screen timeout
extern uint16_t screenTimeoutSeconds;

// Scroll animation state
extern uint32_t scrollAnimationStart;
extern uint32_t scrollAnimationDuration;
extern float scrollTargetY;
extern float scrollCurrentY;
extern bool isScrolling;
extern uint8_t screenBrightness;

// Battery
extern uint8_t batteryLevel;
extern bool batteryCharging;
extern bool axp2101Ready;

// Sensors
extern bool airMouseSensorReady;
extern bool max30102Ready;
extern bool gpsServiceStarted;
extern bool littleFsReady;

// BLE
extern bool bleServiceStarted;
extern bool otaServiceStarted;
extern bool phoneCompanionConnected;
extern bool airMouseClientConnected;
extern bool airMouseEnabled;

// WiFi
extern bool wifiScanning;
extern uint8_t wifiFoundCount;

// Games
extern int snakeX[SNAKE_MAX_LENGTH];
extern int snakeY[SNAKE_MAX_LENGTH];
extern uint8_t snakeLength;
extern int8_t snakeDirectionX, snakeDirectionY;
extern int snakeFoodX, snakeFoodY;
extern uint16_t snakeScore, snakeBestScore;
extern bool snakeGameOver;

extern uint16_t game2048Board[4][4];
extern uint32_t game2048Score, game2048BestScore;
extern bool game2048Over;

extern bool breakoutBricks[BREAKOUT_ROWS][BREAKOUT_COLUMNS];
extern float breakoutBallX, breakoutBallY;
extern float breakoutVelocityX, breakoutVelocityY;
extern int breakoutPaddleX;
extern uint16_t breakoutScore, breakoutLives;
extern bool breakoutRunning, breakoutGameOver, breakoutWon;

extern uint8_t petHunger, petHappiness, petEnergy, petCleanliness;
extern uint32_t lastPetUpdate;

extern uint8_t diceFaces;
extern bool diceRolled;
extern uint8_t diceResult;

extern String generatedPassword;
extern uint8_t passwordLength;
extern String passwordStatus;

// Wallpapers
extern WallpaperEntry wallpapers[WALLPAPER_COUNT];
extern uint8_t wallpaperIndex;

// Apps
extern AppPackageEntry appPackages[20];
extern uint8_t appPackageCount;
extern uint8_t appStorePage;
extern String selectedPackageId;
extern String appStoreStatus;

// Calendar
extern CalendarEvent phoneCalendarEvents[10];
extern uint8_t phoneCalendarEventCount;

// Notifications
extern PhoneNotification phoneNotifications[20];
extern uint8_t phoneNotificationCount;

// Notes
extern String userNotes[NOTE_COUNT];
extern String noteDraft;
extern String nameInput;
extern bool editingUserName;

// Smooth scroll animation state
extern uint32_t scrollAnimationStart;
extern uint32_t scrollAnimationDuration;
extern float scrollAnimationEaseFactor;
extern float scrollTargetY;
extern float scrollCurrentY;
extern bool isScrolling;

// Animação de rolagem suave para menus e mostrador
extern uint32_t scrollAnimationStart;
extern uint32_t scrollAnimationDuration;
extern float scrollTargetY;
extern float scrollCurrentY;
extern bool isScrolling;
extern String userName;
extern uint8_t selectedFontIndex;
extern AppState nameEditReturnScreen;

// Weather
extern float weatherTemperature, weatherFeelsLike;
extern uint8_t weatherHumidity, weatherCode;
extern bool weatherHasData;
extern String weatherStatus;
extern uint32_t lastWeatherAttemptAt;

// GPS
extern bool gpsFix;
extern double gpsLatitude, gpsLongitude;
extern float gpsSpeed;
extern uint8_t gpsSatelliteCount, gpsSatellites;

// I2C Scanner
extern uint8_t i2cAddresses[16];
extern uint8_t i2cAddressCount;

// Task Manager
extern TaskSnapshot taskSnapshots[TASK_SNAPSHOT_CAPACITY];
extern UBaseType_t taskSnapshotCount;
extern uint32_t taskSnapshotRefreshAt;

// Step Counter
extern uint32_t dailyStepCount;
extern String stepDateKey;
extern uint32_t workoutStartSteps;
extern uint32_t workoutElapsedSeconds;
extern uint32_t workoutStartedAt;
extern bool workoutActive;
extern uint32_t lastWorkoutSteps;

// Sleep
extern bool sleepTrackingActive;
extern uint32_t sleepTrackingStartedAt;
extern uint32_t sleepRestMinutes;
extern uint32_t lastSleepDurationMinutes;
extern uint32_t lastSleepRestMinutes;

// Health
extern int measuredHeartRate;
extern int estimatedSpO2;
extern bool max30102FingerPresent;
extern String max30102Status;

// Time
extern struct tm dateTimeDraft;
extern long timezoneOffsetSeconds;
extern String dateTimeStatus;

// Sound
extern uint8_t soundLevel;
extern bool bleepMuted;

// Notifications
extern bool notificationsEnabled;

// Air Mouse
extern float airMouseSensitivity;
extern uint8_t airMouseButtons;
extern uint32_t airMouseLastSampleMillis;
extern uint32_t airMouseClickReleaseAt;

// Appearance settings
extern uint8_t appearanceColorIndex;
extern uint8_t watchFaceStyle;

// Fonts
extern bool fontLoaded[FONT_OPTION_COUNT];

// ============================================================================
// FUNÇÕES CORE (declarações)
// ============================================================================

// Screen management
void setScreen(AppState newScreen);
AppState getCurrentScreen();
void requestRedraw();

// Touch
TouchEvent readTouchEvent();
bool dispatchTouch(const TouchEvent& event);

// Render
void renderCurrentScreen();
void drawDirtyRect(int16_t x, int16_t y, int16_t w, int16_t h);

// Settings persistence
void saveSettings();
void loadSettings();

// Battery
void updateBatteryStatus();
void applyScreenBrightness();

// Time
void configTimezone(long offsetSeconds);
bool getLocalTime(struct tm* info, uint32_t msTimeout = 100);

// Utilities
uint32_t secureRandomBelow(uint32_t upperBound);
const char* weatherDescription(uint8_t code);
uint16_t appearanceAccentColor();

// Hardware init
bool initDisplay();
bool initI2C();
bool initPMIC();
bool initLittleFS();
bool initSDMMC();
bool initTouch();
bool initSensors();
bool initSensorManager();
bool initBLE();
bool initBLEManager();
bool initWiFi();
bool initOTA();
bool initTouchRouter();
bool initStorageManager();
bool initPowerManagement();
void initAllScreens();

#endif // CORE_H