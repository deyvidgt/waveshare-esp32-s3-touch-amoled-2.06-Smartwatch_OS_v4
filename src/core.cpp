#include "core.h"
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <SPI.h>
#include <SD_MMC.h>
#include <XPowersLib.h>
#include <SensorLib.h>

// ============================================================================
// DRIVER INSTANCES
// ============================================================================

// Display via Arduino_GFX (CO5300 QSPI)
Arduino_DataBus *gfxBus = nullptr;
Arduino_GFX *gfx = nullptr;

// PMIC
XPowersAXP2101 *pmic = nullptr;

// Sensors
SensorQMI8658 *imu = nullptr;
SensorPCF85063 *rtc = nullptr;

// Touch FT3168
class FT3168Touch {
public:
  bool begin() {
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x00); // Device ID register
    return Wire.endTransmission() == 0;
  }
  
  bool readTouch(uint16_t *x, uint16_t *y, uint8_t *gesture, uint8_t *points) {
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x01); // Touch data register
    if (Wire.endTransmission(false) != 0) return false;
    
    if (Wire.requestFrom(TOUCH_ADDR, (uint8_t)7) < 7) return false;
    
    *gesture = Wire.read();
    *points = Wire.read();
    uint8_t xH = Wire.read(), xL = Wire.read();
    uint8_t yH = Wire.read(), yL = Wire.read();
    
    if (*points == 0 && *gesture == 0) return false;
    
    *x = constrain(((xH & 0x0F) << 8) | xL, 0, LCD_WIDTH - 1);
    *y = constrain(((yH & 0x0F) << 8) | yL, 0, LCD_HEIGHT - 1);
    return true;
  }
};

FT3168Touch touchController;

// TF Card
bool sdmmcReady = false;

// GPS Serial
HardwareSerial gpsSerial(1);  // UART1 for GPS

// ============================================================================
// DEFINIÇÕES DE VARIÁVEIS GLOBAIS
// ============================================================================

// Display - use Arduino_GFX instead of TFT_eSPI
// Arduino_GFX *lcd = gfx; // alias for compatibility

// Compatibility wrapper for existing code using lcd.*
// The actual display object is 'gfx' (Arduino_GFX*)
#define lcd (*gfx)

Preferences
Preferences preferences;

// Estado atual
AppState currentScreen = AppState::STATE_WELCOME;
AppState previousScreen = AppState::STATE_WELCOME;
uint8_t menuPage = 0;
bool needsRedraw = true;
bool screenIsOff = false;
bool theaterMode = false;
bool bluetoothEnabled = true;
bool aodEnabled = true;
bool powerSavingMode = false;

// Touch
uint32_t lastTouchDebounce = 0;
uint32_t lastActivityTime = 0;

// Screen timeout
uint16_t screenTimeoutSeconds = 20;
uint8_t screenBrightness = 180;

// Battery
uint8_t batteryLevel = 100;
bool batteryCharging = false;
bool axp2101Ready = false;

// Sensors
bool airMouseSensorReady = false;
bool max30102Ready = false;
bool gpsServiceStarted = false;
bool littleFsReady = false;

// BLE
bool bleServiceStarted = false;
bool otaServiceStarted = false;
bool phoneCompanionConnected = false;
bool airMouseClientConnected = false;
bool airMouseEnabled = false;

// WiFi
bool wifiScanning = false;
uint8_t wifiFoundCount = 0;

// Games - Snake
int snakeX[SNAKE_MAX_LENGTH];
int snakeY[SNAKE_MAX_LENGTH];
uint8_t snakeLength = 3;
int8_t snakeDirectionX = 1, snakeDirectionY = 0;
int snakeFoodX = 0, snakeFoodY = 0;
uint16_t snakeScore = 0, snakeBestScore = 0;
bool snakeGameOver = false;

// Games - 2048
uint16_t game2048Board[4][4] = {};
uint32_t game2048Score = 0, game2048BestScore = 0;
bool game2048Over = false;

// Games - Breakout
bool breakoutBricks[BREAKOUT_ROWS][BREAKOUT_COLUMNS] = {};
float breakoutBallX = 205.0f, breakoutBallY = 337.0f;
float breakoutVelocityX = 2.4f, breakoutVelocityY = -3.2f;
int breakoutPaddleX = 165;
uint16_t breakoutScore = 0, breakoutLives = 3;
bool breakoutRunning = true, breakoutGameOver = false, breakoutWon = false;

// Games - Tamagotchi
uint8_t petHunger = 75, petHappiness = 75, petEnergy = 80, petCleanliness = 80;
uint32_t lastPetUpdate = 0;

// Games - Dice
uint8_t diceFaces = 6;
bool diceRolled = false;
uint8_t diceResult = 0;

// Games - Password Generator
String generatedPassword = "";
uint8_t passwordLength = 12;
String passwordStatus = "";

// Wallpapers
WallpaperEntry wallpapers[WALLPAPER_COUNT] = {
  {"Padrão", "", 0x001F},
  {"Espaço", "/wallpapers/space.bin", 0x780F},
  {"Natureza", "/wallpapers/nature.bin", 0x07E0},
  {"Abstrato", "/wallpapers/abstract.bin", 0xF81F},
  {"Cidade", "/wallpapers/city.bin", 0xFFE0},
  {"Oceano", "/wallpapers/ocean.bin", 0x07FF},
  {"Fogo", "/wallpapers/fire.bin", 0xFD20},
  {"Gelo", "/wallpapers/ice.bin", 0xFFFF},
  {"Personalizado", "/wallpapers/custom.bin", 0xF800}
};
uint8_t wallpaperIndex = 0;

// Apps
AppPackageEntry appPackages[20];
uint8_t appPackageCount = 0;
uint8_t appStorePage = 0;
String selectedPackageId = "";
String appStoreStatus = "Carregando...";

// Calendar
CalendarEvent phoneCalendarEvents[10];
uint8_t phoneCalendarEventCount = 0;

// Notifications
PhoneNotification phoneNotifications[20];
uint8_t phoneNotificationCount = 0;

// Notes
String userNotes[NOTE_COUNT];
String noteDraft = "";
String nameInput = "";
bool editingUserName = false;
String userName = "";
uint8_t selectedFontIndex = 0;
AppState nameEditReturnScreen = AppState::STATE_WELCOME;

// Weather
float weatherTemperature = 0, weatherFeelsLike = 0;
uint8_t weatherHumidity = 0, weatherCode = 0;
bool weatherHasData = false;
String weatherStatus = "Aguardando...";
uint32_t lastWeatherAttemptAt = 0;

// GPS
bool gpsFix = false;
double gpsLatitude = 0, gpsLongitude = 0;
float gpsSpeed = 0;
uint8_t gpsSatelliteCount = 0, gpsSatellites = 0;

// I2C Scanner
uint8_t i2cAddresses[16];
uint8_t i2cAddressCount = 0;

// Task Manager
TaskSnapshot taskSnapshots[TASK_SNAPSHOT_CAPACITY];
UBaseType_t taskSnapshotCount = 0;
uint32_t taskSnapshotRefreshAt = 0;

// Step Counter
uint32_t dailyStepCount = 0;
String stepDateKey = "";
uint32_t workoutStartSteps = 0;
uint32_t workoutElapsedSeconds = 0;
uint32_t workoutStartedAt = 0;
bool workoutActive = false;
uint32_t lastWorkoutSteps = 0;

// Sleep
bool sleepTrackingActive = false;
uint32_t sleepTrackingStartedAt = 0;
uint32_t sleepRestMinutes = 0;
uint32_t lastSleepDurationMinutes = 0;
uint32_t lastSleepRestMinutes = 0;

// Health
int measuredHeartRate = 0;
int estimatedSpO2 = 0;
bool max30102FingerPresent = false;
String max30102Status = "Aguardando dedo...";

// Time
struct tm dateTimeDraft = {};
long timezoneOffsetSeconds = -3L * 3600L;
String dateTimeStatus = "";

// Sound
uint8_t soundLevel = 75;
bool bleepMuted = false;

// Notifications
bool notificationsEnabled = true;

// Air Mouse
float airMouseSensitivity = 2.0f;
uint8_t airMouseButtons = 0;
uint32_t airMouseLastSampleMillis = 0;
uint32_t airMouseClickReleaseAt = 0;

// Appearance settings
uint8_t appearanceColorIndex = 0;
uint8_t watchFaceStyle = 0;

// Fonts
bool fontLoaded[FONT_OPTION_COUNT] = {false};

// ============================================================================
// CONSTANTES
// ============================================================================

const uint16_t APPEARANCE_ACCENT_COLORS[APPEARANCE_COLOR_COUNT] = {
  0x07E0, // Verde
  0xF800, // Vermelho
  0x001F, // Azul
  0xFFE0, // Amarelo
  0xF81F, // Magenta
  0x07FF, // Ciano
  0xFD20, // Laranja
  0xFFFF  // Branco
};

const char* APPEARANCE_COLOR_NAMES[APPEARANCE_COLOR_COUNT] = {
  "Verde", "Vermelho", "Azul", "Amarelo", "Magenta", "Ciano", "Laranja", "Branco"
};

const char* WATCH_FACE_STYLE_NAMES[WATCH_FACE_STYLE_COUNT] = {
  "Digital", "Analógico", "Híbrido", "Minimalista"
};

const FontOption FONT_OPTIONS[FONT_OPTION_COUNT] = {
  {"Roboto 12", "/fonts/roboto12.bin", 12},
  {"Roboto 16", "/fonts/roboto16.bin", 16},
  {"Roboto 20", "/fonts/roboto20.bin", 20},
  {"Roboto 24", "/fonts/roboto24.bin", 24}
};

// ============================================================================
// IMPLEMENTAÇÃO FUNÇÕES CORE
// ============================================================================

void setScreen(AppState newScreen) {
  if (currentScreen != newScreen) {
    previousScreen = currentScreen;
    currentScreen = newScreen;
    needsRedraw = true;
  }
}

AppState getCurrentScreen() {
  return currentScreen;
}

void requestRedraw() {
  needsRedraw = true;
}

// Touch event reading (FT3168)
TouchEvent readTouchEvent() {
  TouchEvent event = {0, 0, TouchGesture::GESTURE_NONE, millis(), false};
  
  unsigned long now = millis();
  if (now - lastTouchDebounce < 80UL) return event; // Faster debounce

  uint16_t tx, ty;
  uint8_t gesture, points;
  
  if (!touchController.readTouch(&tx, &ty, &gesture, &points)) {
    return event;
  }

  event.x = tx;
  event.y = ty;
  event.timestamp = now;
  event.valid = true;

  // Map FT3168 gesture byte to enum
  switch (gesture) {
    case 0x01: event.gesture = TouchGesture::GESTURE_SWIPE_DOWN; break;
    case 0x02: event.gesture = TouchGesture::GESTURE_SWIPE_UP; break;
    case 0x03: event.gesture = TouchGesture::GESTURE_SWIPE_LEFT; break;
    case 0x04: event.gesture = TouchGesture::GESTURE_SWIPE_RIGHT; break;
    case 0x05: event.gesture = TouchGesture::GESTURE_TAP; break;
    case 0x06: event.gesture = TouchGesture::GESTURE_LONG_PRESS; break;
    default: event.gesture = TouchGesture::GESTURE_NONE; break;
  }

  lastTouchDebounce = now;
  lastActivityTime = now;
  return event;
}

// Touch dispatch - will be implemented in input/touch_router.cpp
bool dispatchTouch(const TouchEvent& event) {
  // Placeholder - actual routing in touch_router.cpp
  return false;
}

// Render current screen - will be implemented in screens/screen_manager.cpp
void renderCurrentScreen() {
  // Placeholder - actual rendering in screen_manager.cpp
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setTextSize(2);
  lcd.setCursor(10, 10);
  lcd.print("Screen: ");
  lcd.print((uint8_t)currentScreen);
  lcd.flush();
  needsRedraw = false;
}

// Dirty rectangle rendering
void drawDirtyRect(int16_t x, int16_t y, int16_t w, int16_t h) {
  lcd.fillRect(x, y, w, h, TFT_BLACK);
  // Actual dirty rendering would be implemented per-screen
}

// Settings persistence
void saveSettings() {
  preferences.putInt("brightness", screenBrightness);
  preferences.putInt("sound", soundLevel);
  preferences.putBool("sound_muted", bleepMuted);
  preferences.putBool("notifications", notificationsEnabled);
  preferences.putInt("timeout", screenTimeoutSeconds);
  preferences.putBool("power_save", powerSavingMode);
  preferences.putBool("aod", aodEnabled);
  preferences.putLong("timezone", timezoneOffsetSeconds);
  preferences.putInt("appearance_color", appearanceColorIndex);
  preferences.putInt("watch_face_style", watchFaceStyle);
  preferences.putInt("wallpaper", wallpaperIndex);
  preferences.putInt("snake_best", snakeBestScore);
  preferences.putInt("2048_best", game2048BestScore);
  preferences.putUInt("steps", dailyStepCount);
  preferences.putString("step_date", stepDateKey);
  preferences.putString("username", userName);
  preferences.putInt("font", selectedFontIndex);
}

void loadSettings() {
  screenBrightness      = constrain(preferences.getInt("brightness", 180), 10, 255);
  soundLevel            = constrain(preferences.getInt("sound", 75), 0, 100);
  bleepMuted            = preferences.getBool("sound_muted", false);
  notificationsEnabled  = preferences.getBool("notifications", true);
  screenTimeoutSeconds  = constrain(preferences.getInt("timeout", 20), 5, 60);
  powerSavingMode       = preferences.getBool("power_save", false);
  aodEnabled            = preferences.getBool("aod", true);
  timezoneOffsetSeconds = preferences.getLong("timezone", -3L * 3600L);
  appearanceColorIndex  = constrain(preferences.getInt("appearance_color", 0), 0, APPEARANCE_COLOR_COUNT - 1);
  watchFaceStyle        = constrain(preferences.getInt("watch_face_style", 0), 0, WATCH_FACE_STYLE_COUNT - 1);
  wallpaperIndex        = constrain(preferences.getInt("wallpaper", 0), 0, WALLPAPER_COUNT - 1);
  snakeBestScore        = preferences.getInt("snake_best", 0);
  game2048BestScore     = preferences.getInt("2048_best", 0);
  dailyStepCount        = preferences.getUInt("steps", 0);
  stepDateKey           = preferences.getString("step_date", "");
  userName              = preferences.getString("username", "");
  nameInput             = userName;
  editingUserName       = userName.isEmpty();
  selectedFontIndex     = constrain(preferences.getInt("font", 0), 0, FONT_OPTION_COUNT - 1);
}

// Battery
void updateBatteryStatus() {
  if (pmic && axp2101Ready) {
    batteryLevel = pmic->getBatteryPercent();
    batteryCharging = pmic->isCharging();
    
    // Also get voltage, current, temperature
    float vbat = pmic->getBatteryVoltage() / 1000.0f; // mV to V
    float ibat = pmic->getBatteryCurrent() / 1000.0f; // mA to A
    float temp = pmic->getTemperature() / 1000.0f;    // m°C to °C
    
    // Update batteryData struct for power manager
    batteryData.level = batteryLevel;
    batteryData.charging = batteryCharging;
    batteryData.voltage = vbat;
    batteryData.current = ibat;
    batteryData.temperature = temp;
    batteryData.lastUpdate = millis();
    
    // Log occasionally
    static uint32_t lastLog = 0;
    if (millis() - lastLog > 30000) {
      Serial.printf("[BATT] %.2fV %.2fA %.1f°C %d%% %s\n", vbat, ibat, temp, batteryLevel, batteryCharging ? "CHG" : "DIS");
      lastLog = millis();
    }
  }
}

void applyScreenBrightness() {
  uint8_t brightness = screenBrightness;
  if (powerSavingMode) brightness = brightness * 60 / 100;
  if (theaterMode) brightness = 0;
  
  // Set backlight via CO5300 display brightness control
  if (gfx) {
    gfx->setBrightness(brightness);
  }
}

// Time
void configTimezone(long offsetSeconds) {
  timezoneOffsetSeconds = offsetSeconds;
  configTime(timezoneOffsetSeconds, 0, "pool.ntp.org", "time.nist.gov");
  saveSettings();
}

bool getLocalTime(struct tm* info, uint32_t msTimeout) {
  return ::getLocalTime(info, msTimeout);
}

// Utilities
uint32_t secureRandomBelow(uint32_t upperBound) {
  return upperBound == 0 ? 0 : (esp_random() % upperBound);
}

const char* weatherDescription(uint8_t code) {
  static const char* descriptions[] = {
    "Limpo", "Principalmente limpo", "Parcialmente nublado", "Nublado",
    "Névoa", "Nevoeiro", "Chuva fraca", "Chuva moderada",
    "Chuva forte", "Chuva gelada fraca", "Chuva gelada forte",
    "Neve fraca", "Neve moderada", "Neve forte", "Granizo",
    "Trovoada", "Trovoada com granizo"
  };
  return (code < sizeof(descriptions)/sizeof(descriptions[0])) ? descriptions[code] : "Desconhecido";
}

uint16_t appearanceAccentColor() {
  return APPEARANCE_ACCENT_COLORS[appearanceColorIndex];
}

// Hardware init
bool initDisplay() {
  // Initialize QSPI bus for CO5300
  gfxBus = new Arduino_ESP32QSPI(
    LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3
  );
  
  gfx = new Arduino_CO5300(gfxBus, LCD_RST, 0, false, LCD_WIDTH, LCD_HEIGHT);
  
  if (!gfx->begin()) {
    Serial.println("[DISPLAY] ERRO: Falha ao inicializar CO5300.");
    return false;
  }
  
  gfx->fillScreen(BLACK);
  gfx->flush();
  applyScreenBrightness();
  return true;
}

bool initI2C() {
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setClock(400000);
  return true;
}

bool initPMIC() {
  // Use XPowersLib for AXP2101
  pmic = new XPowersAXP2101(Wire);
  if (!pmic->begin()) {
    Serial.println("[PMIC] ERRO: Falha ao inicializar AXP2101.");
    return false;
  }
  
  // Configure power outputs
  pmic->setALDOVoltage(1, 3300);  // Display VDD
  pmic->setALDOVoltage(2, 1800);  // Display VDDIO
  pmic->setALDOVoltage(3, 3300);  // Touch
  pmic->setALDOVoltage(4, 3300);  // Sensors
  
  pmic->enableALDO(1);
  pmic->enableALDO(2);
  pmic->enableALDO(3);
  pmic->enableALDO(4);
  
  // Battery charging config
  pmic->setChargingCurr(XPOWERS_AXP2101_CHG_CUR_500MA);
  pmic->setChargingTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
  pmic->enableCharge();
  
  axp2101Ready = true;
  return true;
}

bool initLittleFS() {
  if (!LittleFS.begin(true)) {
    Serial.println("[LittleFS] ERRO: Falha ao montar");
    return false;
  }
  littleFsReady = true;
  
  LittleFS.mkdir("/apps");
  LittleFS.mkdir("/apps/catalog");
  LittleFS.mkdir("/apps/installed");
  LittleFS.mkdir("/fonts");
  LittleFS.mkdir("/wallpapers");
  
  return true;
}

bool initSDMMC() {
  // Initialize TF card via SDMMC
  if (!SD_MMC.begin("/sdcard", true)) {
    Serial.println("[SDMMC] ERRO: Falha ao montar TF card");
    return false;
  }
  sdmmcReady = true;
  Serial.printf("[SDMMC] TF Card montado: %llu MB\n", SD_MMC.totalBytes() / (1024*1024));
  return true;
}

bool initSensors() {
  // Initialize IMU QMI8658 via SensorLib
  imu = new SensorQMI8658(Wire);
  if (imu->begin()) {
    imu->enableAccel();
    imu->enableGyro();
    imu->setAccelRange(4);  // ±4g
    imu->setGyroRange(500); // ±500 dps
    airMouseSensorReady = true;
    Serial.println("[IMU] QMI8658 inicializado");
  } else {
    Serial.println("[IMU] QMI8658 não encontrado");
    airMouseSensorReady = false;
  }
  
  // Initialize RTC PCF85063
  rtc = new SensorPCF85063(Wire);
  if (rtc->begin()) {
    Serial.println("[RTC] PCF85063 inicializado");
  } else {
    Serial.println("[RTC] PCF85063 não encontrado");
  }
  
  // MAX30102 - will be initialized separately
  max30102Ready = false;
  
  // GPS
  gpsServiceStarted = true;
  
  return airMouseSensorReady || max30102Ready || gpsServiceStarted;
}

bool initTouch() {
  // Reset touch controller
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);
  delay(20);
  digitalWrite(TOUCH_RST, HIGH);
  delay(50);
  
  if (!touchController.begin()) {
    Serial.println("[TOUCH] ERRO: FT3168 não encontrado");
    return false;
  }
  
  Serial.println("[TOUCH] FT3168 inicializado");
  return true;
}

bool initBLE() {
  // BLE initialization placeholder
  bleServiceStarted = true;
  return true;
}

bool initWiFi() {
  WiFi.mode(WIFI_STA);
  String savedSsid = preferences.getString("wifi_ssid", "");
  if (!savedSsid.isEmpty()) {
    WiFi.begin(savedSsid.c_str(), preferences.getString("wifi_password", "").c_str());
  }
  return true;
}

bool initOTA() {
  ArduinoOTA.setHostname("smartwatch-os-v4");
  ArduinoOTA.onStart([]() { otaServiceStarted = true; });
  ArduinoOTA.onEnd([]() { otaServiceStarted = false; });
  ArduinoOTA.onError([](ota_error_t error) { 
    Serial.printf("[OTA] Erro: %d\n", error); 
  });
  ArduinoOTA.begin();
  otaServiceStarted = true;
  return true;
}