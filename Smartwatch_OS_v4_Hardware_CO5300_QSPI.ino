#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <ESP_I2S.h>
#include <math.h>
#include <WiFi.h>
#include <time.h>
#include <sys/time.h>
#include <FS.h>
#include <LittleFS.h>
#include <Wire.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <BLE.h>
#include <hid/HIDTypes.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_chip_info.h>
#include <SHA2Builder.h>
#include <SensorQMI8658.hpp>
#include <OpenFontRender.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include <esp_sleep.h>
#ifndef XPOWERS_CHIP_AXP2101
#define XPOWERS_CHIP_AXP2101
#endif
#include "XPowersLib.h"

// Waveshare ESP32-S3-Touch-AMOLED-2.06: AMOLED CO5300 em QSPI.
// Pinos da placa: SDIO0..3 = GPIO 4..7, PCLK = 11, CS = 12, RESET = 8.
// O offset de coluna 22 faz parte da configuração do painel 410 x 502.
static constexpr int LCD_WIDTH = 410;
static constexpr int LCD_HEIGHT = 502;
static constexpr int LCD_SDIO0 = 4;
static constexpr int LCD_SDIO1 = 5;
static constexpr int LCD_SDIO2 = 6;
static constexpr int LCD_SDIO3 = 7;
static constexpr int LCD_SCLK = 11;
static constexpr int LCD_CS = 12;
static constexpr int LCD_RESET = 8;
static constexpr int IIC_SDA = 15;
static constexpr int IIC_SCL = 14;

// Cores RGB565 equivalentes às constantes TFT_ usadas no firmware original.
#define TFT_BLACK 0x0000
#define TFT_BLUE 0x001F
#define TFT_CYAN 0x07FF
#define TFT_DARKGREY 0x7BEF
#define TFT_GREEN 0x07E0
#define TFT_LIGHTGREY 0xC618
#define TFT_MAGENTA 0xF81F
#define TFT_ORANGE 0xFDA0
#define TFT_RED 0xF800
#define TFT_WHITE 0xFFFF
#define TFT_YELLOW 0xFFE0

OpenFontRender trueTypeFont;
bool trueTypeFontLoaded = false;

class FontAwareCanvas : public Arduino_Canvas {
 public:
  using Arduino_Canvas::Arduino_Canvas;
  using Arduino_Canvas::print;
  using Arduino_Canvas::println;

  void setCursor(int16_t x, int16_t y);
  void setTextSize(uint8_t size);
  void setTextSize(uint8_t sizeX, uint8_t sizeY);
  void setTextSize(uint8_t sizeX, uint8_t sizeY, uint8_t pixelMargin);
  void setTextColor(uint16_t color);
  void setTextColor(uint16_t color, uint16_t background);
  void setTextWrap(bool wrap);
  size_t print(const char* text);
  size_t print(const String& text);
  size_t println(const char* text);
  size_t println(const String& text);
  size_t write(uint8_t value) override;

 private:
  void drawFontGlyph();
  int32_t fontCursorX = 0;
  int32_t fontCursorY = 0;
  int32_t fontLineStartX = 0;
  unsigned int fontPixelSize = 8;
  uint16_t fontForeground = TFT_WHITE;
  uint16_t fontBackground = TFT_BLACK;
  bool fontBackgroundOpaque = false;
  bool fontWrap = true;
  uint8_t utf8Bytes[5] = {0};
  uint8_t utf8Length = 0;
  uint8_t utf8ExpectedLength = 0;
};

static Arduino_DataBus *displayBus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
static Arduino_CO5300 *displayPanel = new Arduino_CO5300(
  displayBus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 22, 0, 0, 0);
// Canvas é recomendado para o CO5300: desenha no framebuffer e envia com flush().
static FontAwareCanvas *displayCanvas = new FontAwareCanvas(
  LCD_WIDTH, LCD_HEIGHT, displayPanel);
static FontAwareCanvas &lcd = *displayCanvas;

// --- MODO DE DIAGNÓSTICO DE HARDWARE ---
// Ative para executar a sequência completa de testes no boot (Serial 115200 baud).
#define ENABLE_HARDWARE_DIAGNOSTIC 0

#define ENABLE_GAMES         0  // 0 = Desativa Jogos (Snake, 2048, Breakout, Tamagotchi, Dice) da ROM principal para economizar flash
#define ENABLE_ADVANCED_TOOLS 0 // 0 = Desativa Ferramentas Avançadas (EMF Meter, Wi-Fi Sniffer, I2C Scanner, GPIO Manager)
#define ENABLE_AUDIO_APPS    0  // 0 = Desativa Apps de Áudio/Música pesados (Instrument Tuner, Bleep Mixer, Voice Recorder)

// Estados do Sistema (Firmware Totalmente Integrado com LittleFS, IMU, I2S, Toque CST816T e NTP/BLE)
enum AppState {
  STATE_WELCOME,
  STATE_MENU,
  STATE_MEDIA_PLAYER,
  STATE_WIFI_ANALYZER,
  STATE_WIFI_PASSWORD,
  STATE_WALLPAPERS,
  STATE_VOICE_RECORDER,
  STATE_STEP_COUNTER,
  STATE_TIMER,
  STATE_ALARM,
  STATE_STOPWATCH,
  STATE_GALLERY,
  STATE_COMPASS,
  STATE_CALCULATOR,
  STATE_SETTINGS,
  STATE_ABOUT,
  STATE_CONNECTIVITY,
  STATE_POWER_SAVING,
  STATE_BRIGHTNESS_CTRL,
  STATE_APPEARANCE_SETTINGS,
  STATE_DATE_TIME_SETTINGS,
  STATE_SOUND_CTRL,
  STATE_NOTIFICATION_SETTINGS,
  STATE_SCREEN_TIMEOUT,
  STATE_WEATHER,
  STATE_FLASHLIGHT,
  STATE_HTTP_CLIENT,
  STATE_HAPTIC_CTRL,
  STATE_POMODORO,
  STATE_REAL_COMPASS,
  STATE_BLE_MEDIA_CTRL,
  STATE_APP_STORE,
  STATE_APP_STORE_DETAILS,
  STATE_OTA_UPDATE,
  STATE_WORLD_CLOCK,
  STATE_VOICE_MEMOS,
  STATE_CALENDAR,
  STATE_NOTES,
  STATE_VOICE_ASSISTANT,
  STATE_CRYPTO_TRACKER,
  STATE_NEWS_READER,
  STATE_GAME_SNAKE,
  STATE_GAME_2048,
  STATE_GAME_BREAKOUT,
  STATE_GAME_TAMAGOTCHI,
  STATE_GAME_DICE,
  STATE_TOOL_EMF,
  STATE_TOOL_WIFI_SNIFFER,
  STATE_TOOL_I2C_SCANNER,
  STATE_TOOL_GPIO,
  STATE_AUDIO_TUNER,
  STATE_AUDIO_BLEEP_MIXER,
  STATE_AUDIO_RECORDER,
  STATE_ASTRO_COMPASS,
  STATE_INSTALLED_APPS,
  STATE_GPS_TRACKER,
  STATE_VOICE_NOTES,
  STATE_UNIT_CONVERTER,
  STATE_SOS_FLASHLIGHT,
  STATE_EMF_METER,
  STATE_GPS_VIEWER,
  STATE_SNAKE,
  STATE_TAMAGOTCHI,
  STATE_AIR_MOUSE,
  STATE_PHONE_CALENDAR,
  STATE_PHONE_NOTIFICATIONS,
  STATE_DICE,
  STATE_BREAKOUT,
  STATE_PASSWORD_GENERATOR,
  STATE_GPIO_MANAGER,
  STATE_TASK_MANAGER,
  STATE_SERVICE_MANAGER,
  STATE_BOARD_VIEWER,
  STATE_SLEEP_MONITOR,
  STATE_WORKOUT,
  STATE_BLEEP_MIXER,
  STATE_I2C_SCANNER,
  STATE_INSTALLED_PACKAGE,
  STATE_WATCH_FACE,
  STATE_CONTROL_CENTER,
  STATE_AOD,
  STATE_INSTRUMENT_TUNER,
  STATE_BT_SCANNER,
  STATE_RPM_TACHOMETER,
  STATE_ENV_MONITOR,
  STATE_WIFI_SNIFFER,
  STATE_HEARTRATE_SPO2,
  STATE_NOTE_EDITOR,
  STATE_TODO_LIST,
  STATE_BLE_NOTIFICATIONS
};

extern int screenBrightness;
extern void applyScreenBrightness();

AppState currentScreen = STATE_MENU;
AppState nameEditReturnScreen = STATE_WELCOME;

static const char* FIRMWARE_VERSION = "4.1.18";
static const char* GITHUB_OWNER = "deyvidgt";
static const char* GITHUB_REPOSITORY = "waveshare-esp32-s3-touch-amoled-2.06-Smartwatch_OS_v4";
static const char* FIRMWARE_ASSET_NAME = "Smartwatch_OS_v4_Hardware_CO5300_QSPI.bin";
static const char* APP_CATALOG_BRANCH = "main";
static const char* APP_CATALOG_PATH = "/data/apps/catalog/";

// Variáveis de Sistema
int screenBrightness = 180;
int soundLevel = 75;
bool powerSavingMode = false;
int screenTimeoutSeconds = 15;
long timezoneOffsetSeconds = -3 * 3600;
int appearanceColorIndex = 0;
int watchFaceStyle = 0;
int wallpaperIndex = 0;
static const char* const WALLPAPER_NAMES[] = {
  "Nebula",
  "Por do Sol",
  "Oceano",
  "Matrix",
  "Aurora",
  "Circuitos",
  "Degrade",
  "Noite",
  "Geometrico"
};
static constexpr int WALLPAPER_COUNT =
  sizeof(WALLPAPER_NAMES) / sizeof(WALLPAPER_NAMES[0]);
unsigned long lastActivityTime = 0;
bool screenIsOff = false;
String userName = "";
String nameInput = "";
String nameStatus = "";
bool editingUserName = false;
static constexpr size_t USERNAME_MAX_LENGTH = 18;

// Protótipos
void drawMenu();
void drawWallpaperBackdrop();
void renderCurrentScreen();
void drawMenuIcon(int appIndex, int centerX, int centerY, uint16_t color);
void drawPageTabIcon(int page, int centerX, int centerY, uint16_t color);
void drawMediaPlayer();
void drawWifiAnalyzer();
void updateWifiAnalyzer(unsigned long now);
void drawWifiPassword();
void handleWifiPasswordTouch(uint16_t touchX, uint16_t touchY);
void handleWifiAnalyzerTouch(uint16_t touchX, uint16_t touchY);
void connectWifiFromPassword();
void startDiceRoll();
void updateScreenAnimations(unsigned long now);
void updateHardwareButtons(unsigned long now);
void handleHardwareConfirm();
void handleHardwareBack();
void handleHardwareAdvance();
void lockDisplayNow();
void powerOffDevice();
void openPreferBuiltin(const char* appId, AppState fallback);
const char* tr(const char* pt);

// ---------------- IDIOMA (PT / EN / ES) ----------------
enum AppLanguage : uint8_t { LANG_PT = 0, LANG_EN = 1, LANG_ES = 2, LANG_COUNT = 3 };
uint8_t appLanguage = LANG_PT;

struct I18nEntry {
  const char* pt;
  const char* en;
  const char* es;
};

// Textos da interface principal. Acentos nao sao usados: a fonte GFX padrao so tem ASCII.
static const I18nEntry I18N_TABLE[] = {
  {"Essenciais", "Essentials", "Esenciales"},
  {"Ferramentas", "Tools", "Herramientas"},
  {"Sensores e Audio", "Sensors & Audio", "Sensores y audio"},
  {"Loja de Aplicativos", "App Store", "Tienda de apps"},
  {"Jogos", "Games", "Juegos"},
  {"Celular", "Phone", "Celular"},
  {"Extras", "Extras", "Extras"},
  {"Sistema", "System", "Sistema"},
  {"Saude e Voz", "Health & Voice", "Salud y voz"},
  {"Midia", "Media", "Medios"},
  {"Galeria", "Gallery", "Galeria"},
  {"Clima", "Weather", "Clima"},
  {"Saude", "Health", "Salud"},
  {"Passos", "Steps", "Pasos"},
  {"Alarme", "Alarm", "Alarma"},
  {"Timer", "Timer", "Temporizador"},
  {"Ajustes", "Settings", "Ajustes"},
  {"Sobre", "About", "Acerca"},
  {"Cron.", "Stopw.", "Cronom."},
  {"Calcular", "Calc", "Calcular"},
  {"Gravador", "Recorder", "Grabador"},
  {"Bussola", "Compass", "Brujula"},
  {"Lanterna", "Flashlight", "Linterna"},
  {"Conectar", "Connect", "Conectar"},
  {"Tarefas", "Tasks", "Tareas"},
  {"Afinador", "Tuner", "Afinador"},
  {"Ambiente", "Environ.", "Ambiente"},
  {"Instalados", "Installed", "Instalados"},
  {"Satelites", "Satellites", "Satelites"},
  {"Notas", "Notes", "Notas"},
  {"Unidades", "Units", "Unidades"},
  {"Midia BLE", "BLE Media", "Media BLE"},
  {"Agenda", "Calendar", "Agenda"},
  {"Notificacoes", "Notifications", "Notificaciones"},
  {"Dado", "Dice", "Dado"},
  {"Senhas", "Passwords", "Contrasenas"},
  {"Servicos", "Services", "Servicios"},
  {"Placa", "Board", "Placa"},
  {"Sono", "Sleep", "Sueno"},
  {"Treino", "Workout", "Entreno"},
  {"Assistente", "Assistant", "Asistente"},
  {"DADOS", "DICE", "DADOS"},
  {"ROLAR", "ROLL", "TIRAR"},
  {"Toque abaixo para voltar", "Tap below to go back", "Toca abajo para volver"},
  {"COMIDA", "FOOD", "COMIDA"},
  {"BRINCAR", "PLAY", "JUGAR"},
  {"DORMIR", "SLEEP", "DORMIR"},
  {"BANHO", "BATH", "BANO"},
  {"< VOLTAR", "< BACK", "< ATRAS"},
  {"Conectando...", "Connecting...", "Conectando..."},
  {"Conectado a ", "Connected to ", "Conectado a "},
  {"Falha: verifique a senha", "Failed: check password", "Error: revisa la clave"},
  {"Toque numa rede para conectar", "Tap a network to connect", "Toca una red para conectar"},
  {"Toque OK para conectar", "Tap OK to connect", "Toca OK para conectar"},
  {"APAGAR", "DEL", "BORRAR"},
  {"ESPACO", "SPACE", "ESPACIO"},
  {"Escaneando redes proximas...", "Scanning nearby networks...", "Buscando redes cercanas..."},
  {"Redes proximas (atualiza a cada 10 s)", "Nearby networks (updates every 10 s)", "Redes cercanas (cada 10 s)"},
  {"Aguardando primeira varredura...", "Waiting for first scan...", "Esperando el primer escaneo..."},
  {"Nenhuma rede encontrada.", "No networks found.", "No se encontraron redes."},
  {"Senha", "Password", "Clave"},
  {"Rede: ", "Network: ", "Red: "},
  {"Configuracoes", "Settings", "Configuracion"},
  {"Idioma", "Language", "Idioma"},
};

const char* tr(const char* pt) {
  if (appLanguage == LANG_PT) return pt;
  for (size_t i = 0; i < sizeof(I18N_TABLE) / sizeof(I18N_TABLE[0]); ++i) {
    if (strcmp(I18N_TABLE[i].pt, pt) == 0) {
      return appLanguage == LANG_EN ? I18N_TABLE[i].en : I18N_TABLE[i].es;
    }
  }
  return pt;
}

const char* weekdayName(int wday) {
  static const char* const pt[7] = {"Domingo", "Segunda", "Terca", "Quarta", "Quinta", "Sexta", "Sabado"};
  static const char* const en[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char* const es[7] = {"Domingo", "Lunes", "Martes", "Miercoles", "Jueves", "Viernes", "Sabado"};
  int d = constrain(wday, 0, 6);
  return appLanguage == LANG_EN ? en[d] : appLanguage == LANG_ES ? es[d] : pt[d];
}

const char* monthShortName(int mon) {
  static const char* const pt[12] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};
  static const char* const en[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  static const char* const es[12] = {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"};
  int m = constrain(mon, 0, 11);
  return appLanguage == LANG_EN ? en[m] : appLanguage == LANG_ES ? es[m] : pt[m];
}

// Hardware: PMIC AXP2101 (XPowersLib, mesmo barramento I2C) e botao BOOT (GPIO0)
XPowersPMU pmu;
bool pmuReady = false;

// Foco por botao: cada tela registra os botoes que desenha. BOOT avanca o foco,
// BOOT duplo toque confirma (toca no centro do item), PWR curto volta.
struct FocusRect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;
};
FocusRect focusRects[64];
int focusCount = 0;
int focusIndex = -1;

void focusAdd(int x, int y, int w, int h) {
  if (focusCount >= 64) return;
  focusRects[focusCount].x = static_cast<int16_t>(x);
  focusRects[focusCount].y = static_cast<int16_t>(y);
  focusRects[focusCount].w = static_cast<int16_t>(w);
  focusRects[focusCount].h = static_cast<int16_t>(h);
  ++focusCount;
}

void drawFocusRing() {
  if (focusIndex < 0 || focusIndex >= focusCount) return;
  FocusRect r = focusRects[focusIndex];
  for (int i = 0; i < 3; ++i) {
    lcd.drawRoundRect(r.x - 2 - i, r.y - 2 - i, r.w + 4 + 2 * i, r.h + 4 + 2 * i, 12, TFT_YELLOW);
  }
}
const uint8_t PIN_BUTTON_CONFIRM = 0;

// Estado do Wi-Fi manual, animacoes e Tamagotchi
String wifiSetupSsid = "";
String wifiPasswordInput = "";
String wifiConnectStatus = "";
bool wifiConnectPending = false;
unsigned long wifiConnectStartedAt = 0;
int wifiKeyboardPage = 0;
bool wifiKeyboardUpper = false;
bool diceAnimating = false;
unsigned long diceAnimStart = 0;
unsigned long lastAnimationFrame = 0;
int petAction = -1;
unsigned long petActionUntil = 0;
void drawWallpapers();
void drawVoiceRecorder();
void drawStepCounter();
void drawTimer();
void drawAlarm();
void drawStopwatch();
void drawGallery();
void drawCompass();
void drawCalculator();
void drawSettings();
void drawAbout();
void drawConnectivity();
void drawPowerSaving();
void drawBrightnessCtrl();
void drawAppearanceSettings();
void drawDateTimeSettings();
void drawSoundCtrl();
void drawNotificationSettings();
void drawScreenTimeout();
void drawWeather();
void drawFlashlight();
void drawHttpClient();
void drawHapticCtrl();
void drawPomodoro();
void drawRealCompass();
void drawBleMediaCtrl();
void drawHeartRateSpO2();
void drawGpsTracker();
void drawBleNotifications();
void drawPhoneCalendar();
void drawPhoneNotifications();
void drawUnitConverter();
void drawVoiceNotes();
void drawNotesEditor();
void drawSosFlashlight();
void drawInstrumentTuner();
void drawSleepMonitor();
void drawWorkout();
void drawVoiceAssistant();
void drawBtScanner();
void drawRpmTachometer();
void drawTodoList();
void drawEnvMonitor();
void drawEmfMeter();
void drawWifiSniffer();
void drawAstroCompass();
void drawBleepMixer();
void drawGpsViewer();
void drawI2CScanner();
void drawSnakeGame();
void draw2048Game();
void drawTamagotchi();
void drawDiceGame();
void drawBreakout();
void drawPasswordGenerator();
void drawGpioManager();
void drawTaskManager();
void drawServiceManager();
void drawBoardViewer();
void drawAppStore();
void drawInstalledApps();
void drawInstalledPackage();
void drawWatchFace();
void drawControlCenter();
void drawAod();
void drawScreenTransition();
void drawWelcomeKey(int x, int y, int width, int height, const char* label);
void appendNameCharacter(const char* text);
void deleteNameCharacter();
void saveUserName();
void handleWelcomeTouch(uint16_t touchX, uint16_t touchY);
void scanI2CDevices();
void updateGpsReceiver();
void initializeDateTimeDraft();
void adjustDateTimeField(int field, int direction);
void saveDateTimeDraft();
void requestNtpSync();
bool initializeBleepAudio();
void playBleepTone(uint16_t frequency);
bool initializeMax30102();
void updateMax30102(unsigned long now);
void updateFitnessSensors(unsigned long now);
void refreshWeather();
void finishWorkout();
void toggleSleepTracking();
void loadAppCatalog();
void openAppCatalogScreen(AppState screen);
void refreshAppCatalogFromNetwork();
void installAppPackage(size_t packageIndex);
void uninstallAppPackage(size_t packageIndex);
void launchInstalledPackage(const String& appId);
void launchMiniAppTarget(const String& target);
void drawTypography(uint8_t size, uint16_t color, uint16_t background,
                    int x, int y, const char* text);
bool loadSelectedFont();
void selectFont(int direction);
void resetSnakeGame();
void updateSnakeGame();
void setSnakeDirection(int dx, int dy);
void reset2048Game();
void move2048Game(int direction);
void spawn2048Tile();
void loadTamagotchi();
void saveTamagotchi();
void updateTamagotchi(unsigned long now);
void resetBreakout();
void updateBreakout();
void refreshTaskSnapshot();
void generatePassword();
uint32_t secureRandomBelow(uint32_t upperBound);
void handleSnakeTouch(uint16_t touchX, uint16_t touchY);
void handle2048Touch(uint16_t touchX, uint16_t touchY);
void handleTamagotchiTouch(uint16_t touchX, uint16_t touchY);
void handleDiceTouch(uint16_t touchX, uint16_t touchY);
void handleBreakoutTouch(uint16_t touchX, uint16_t touchY);
void handlePasswordTouch(uint16_t touchX, uint16_t touchY);
void handleTaskManagerTouch(uint16_t touchX, uint16_t touchY);
void handleBoardViewerTouch(uint16_t touchX, uint16_t touchY);
void handleNotesListTouch(uint16_t touchX, uint16_t touchY);
void handleNotesEditorTouch(uint16_t touchX, uint16_t touchY);
bool initializeAirMouseSensor();
void updateAirMouse(unsigned long now);
void sendAirMouseReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel);
void drawAirMouse();
void processPhoneBleInput();
void sendPhoneCompanionCommand(const char* command);
void sendConsumerControl(uint16_t usage);
void loadNotes();
void openNoteEditor(int noteIndex);
void saveNoteDraft();
void deleteNote(int noteIndex);
void appendNoteText(const char* text);
void removeLastNoteCharacter();
size_t noteCharacterCount(const String& text);
String noteTextSlice(const String& text, size_t start, size_t count);

static const uint16_t APPEARANCE_ACCENT_COLORS[] = {
  0x07FF, 0x07E0, 0xFDA0, 0xF81F, 0x001F, 0xFFE0
};
static const char* const APPEARANCE_COLOR_NAMES[] = {
  "Ciano", "Verde", "Laranja", "Rosa", "Azul", "Amarelo"
};
static const char* const WATCH_FACE_STYLE_NAMES[] = {
  "Painel",
  "Minimalista",
  "Analogico",
  "Digital Neon",
  "Duplo",
  "Analogico Moderno",
  "Painel Segmentar",
  "Cronometro"
};
static constexpr int APPEARANCE_COLOR_COUNT =
  sizeof(APPEARANCE_ACCENT_COLORS) / sizeof(APPEARANCE_ACCENT_COLORS[0]);
static constexpr int WATCH_FACE_STYLE_COUNT =
  sizeof(WATCH_FACE_STYLE_NAMES) / sizeof(WATCH_FACE_STYLE_NAMES[0]);
static constexpr int MENU_PAGE_COUNT = 10;

uint16_t appearanceAccentColor() {
  return APPEARANCE_ACCENT_COLORS[appearanceColorIndex];
}
void checkForFirmwareUpdate();
void installFirmwareUpdate();
void handleTouchCST816T();
void initTouchFT3168();
void dispatchTouchEvent(uint16_t touchX, uint16_t touchY, uint8_t gesture);
// Adicione estes protótipos junto aos demais no topo:
void drawWelcomeScreen();
void drawControlCenter();
void drawAppGridMenu();

// Controle de redesenho e timers sem bloqueio
bool needsRedraw = true;
unsigned long lastPeriodicUpdate = 0;
unsigned long lastAodUpdate = 0;
unsigned long lastTouchDebounce = 0;
AppState previousScreen = STATE_MENU;
int menuPage = 0;
int menuSelectedTile = -1;
unsigned long menuSelectionUntil = 0;
static constexpr int SNAKE_COLUMNS = 12;
static constexpr int SNAKE_ROWS = 9;
static constexpr int SNAKE_MAX_LENGTH = SNAKE_COLUMNS * SNAKE_ROWS;
int snakeX[SNAKE_MAX_LENGTH];
int snakeY[SNAKE_MAX_LENGTH];
int snakeLength = 0;
int snakeDirectionX = 1;
int snakeDirectionY = 0;
int snakeFoodX = 0;
int snakeFoodY = 0;
int snakeScore = 0;
int snakeBestScore = 0;
bool snakeGameOver = false;
unsigned long lastSnakeMove = 0;
uint16_t game2048Board[4][4] = {};
int game2048Score = 0;
int game2048BestScore = 0;
bool game2048Over = false;
int diceFaces = 6;
int diceResult = 1;
bool diceRolled = false;
static constexpr int BREAKOUT_ROWS = 4;
static constexpr int BREAKOUT_COLUMNS = 7;
bool breakoutBricks[BREAKOUT_ROWS][BREAKOUT_COLUMNS] = {};
int breakoutScore = 0;
int breakoutLives = 3;
float breakoutBallX = 205.0f;
float breakoutBallY = 350.0f;
float breakoutVelocityX = 2.4f;
float breakoutVelocityY = -3.2f;
int breakoutPaddleX = 165;
bool breakoutRunning = false;
bool breakoutGameOver = false;
bool breakoutWon = false;
unsigned long lastBreakoutUpdate = 0;
int passwordLength = 16;
bool passwordIncludeUpper = true;
bool passwordIncludeLower = true;
bool passwordIncludeDigits = true;
bool passwordIncludeSymbols = false;
String generatedPassword;
String passwordStatus = "";
static constexpr UBaseType_t TASK_SNAPSHOT_CAPACITY = 24;
static constexpr UBaseType_t TASKS_PER_PAGE = 6;
TaskStatus_t taskSnapshots[TASK_SNAPSHOT_CAPACITY] = {};
UBaseType_t taskSnapshotCount = 0;
UBaseType_t taskSnapshotPage = 0;
bool taskSnapshotOverflow = false;
unsigned long taskSnapshotRefreshAt = 0;
bool littleFsReady = false;
bool i2cBusReady = false;
bool gpsServiceStarted = false;
bool otaServiceStarted = false;
bool bleServiceStarted = false;
unsigned long systemStatusRefreshAt = 0;
int petHunger = 75;
int petHappiness = 75;
int petEnergy = 80;
int petCleanliness = 80;
unsigned long lastPetUpdate = 0;
static constexpr int NOTE_COUNT = 8;
static constexpr size_t NOTE_MAX_CHARACTERS = 120;
String userNotes[NOTE_COUNT];
String noteDraft;
String noteStatus;
int selectedNoteIndex = -1;
bool notesUppercase = false;
bool aodEnabled = true;
bool bluetoothEnabled = true;
bool theaterMode = false;
unsigned long screenTransitionUntil = 0;
unsigned long menuPageAnimationUntil = 0;
int menuPageAnimationDirection = 0;
Preferences preferences;
BLEServer bleServer;
HardwareSerial gpsSerial(1);
I2SClass bleepI2S;
SensorQMI8658 airMouseImu;
BLEHIDDevice* bleHidDevice = nullptr;
BLECharacteristic airMouseInputReport;
BLECharacteristic mediaInputReport;
BLECharacteristic phoneBleTxCharacteristic;
BLECharacteristic phoneBleRxCharacteristic;
volatile bool airMouseClientConnected = false;
bool airMouseSensorReady = false;
bool max30102Ready = false;
bool accelerometerReady = false;
bool sleepTrackingActive = false;
bool workoutActive = false;
uint32_t dailyStepCount = 0;
uint32_t workoutStartSteps = 0;
uint32_t lastWorkoutSteps = 0;
uint32_t sleepRestMinutes = 0;
uint32_t lastSleepRestMinutes = 0;
uint32_t sleepDurationMinutes = 0;
uint32_t lastSleepDurationMinutes = 0;
uint32_t lastWorkoutDurationSeconds = 0;
unsigned long lastFitnessSampleAt = 0;
unsigned long lastStepAt = 0;
unsigned long workoutStartedAt = 0;
unsigned long sleepTrackingStartedAt = 0;
unsigned long sleepMinuteStartedAt = 0;
unsigned long sleepMotionEvents = 0;
unsigned long lastSleepPersistAt = 0;
unsigned long lastMax30102SampleAt = 0;
unsigned long lastWeatherAttemptAt = 0;
unsigned long weatherLastUpdateEpoch = 0;
float accelerationBaseline = 1.0f;
float previousAccelerationDelta = 0.0f;
float weatherTemperature = 0.0f;
float weatherFeelsLike = 0.0f;
float weatherWindSpeed = 0.0f;
int weatherHumidity = 0;
int weatherCode = -1;
bool weatherHasData = false;
bool weatherFromGps = false;
uint32_t workoutElapsedSeconds = 0;
String stepDateKey;
String weatherStatus = "Aguardando atualizacao";
String tunerStatus = "Conecte o Companion";
String voiceAssistantStatus = "Aguardando acao";
int tunerFrequencyHz = 0;
int tunerCents = 0;
String tunerNote = "--";
static constexpr uint8_t MAX30102_ADDRESS = 0x57;
static constexpr size_t MAX30102_WINDOW_SIZE = 100;
uint32_t max30102RedWindow[MAX30102_WINDOW_SIZE] = {};
uint32_t max30102IrWindow[MAX30102_WINDOW_SIZE] = {};
size_t max30102WindowIndex = 0;
size_t max30102WindowCount = 0;
uint32_t max30102PreviousSample = 0;
uint32_t max30102PreviousPreviousSample = 0;
float max30102IrBaseline = 0.0f;
unsigned long max30102LastPeakAt = 0;
int measuredHeartRate = 0;
int estimatedSpO2 = 0;
bool max30102FingerPresent = false;
String max30102Status = "Sensor MAX30102 nao detectado";
bool airMouseEnabled = false;
float airMouseSensitivity = 5.0f;
float airMouseRemainderX = 0.0f;
float airMouseRemainderY = 0.0f;
float airMouseLastSampleX = 0.0f;
float airMouseLastSampleY = 0.0f;
unsigned long airMouseLastSampleMillis = 0;
unsigned long airMouseClickReleaseAt = 0;
uint8_t airMouseButtons = 0;
uint16_t activeConsumerUsage = 0;
unsigned long consumerUsageReleaseAt = 0;
static constexpr size_t PHONE_EVENT_COUNT = 5;
static constexpr size_t PHONE_NOTIFICATION_COUNT = 4;
struct PhoneCalendarEvent {
  time_t startsAt;
  String title;
};
struct PhoneNotification {
  String app;
  String title;
  String body;
};
struct PhoneBleLine {
  uint16_t length;
  char data[320];
};
PhoneCalendarEvent phoneCalendarEvents[PHONE_EVENT_COUNT];
PhoneNotification phoneNotifications[PHONE_NOTIFICATION_COUNT];
size_t phoneCalendarEventCount = 0;
size_t phoneNotificationCount = 0;
bool phoneCalendarSynced = false;
volatile bool phoneCompanionConnected = false;
QueueHandle_t phoneBleInputQueue = nullptr;
char phoneBlePartialLine[320];
size_t phoneBlePartialLength = 0;
struct __attribute__((packed)) AirMouseReport {
  uint8_t buttons;
  int8_t x;
  int8_t y;
  int8_t wheel;
};
static const uint8_t AIR_MOUSE_REPORT_MAP[] = {
  USAGE_PAGE(1), 0x01,
  USAGE(1), 0x02,
  COLLECTION(1), 0x01,
  REPORT_ID(1), 0x01,
  USAGE(1), 0x01,
  COLLECTION(1), 0x00,
  USAGE_PAGE(1), 0x09,
  USAGE_MINIMUM(1), 0x01,
  USAGE_MAXIMUM(1), 0x03,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1), 0x01,
  REPORT_COUNT(1), 0x03,
  HIDINPUT(1), 0x02,
  REPORT_SIZE(1), 0x05,
  REPORT_COUNT(1), 0x01,
  HIDINPUT(1), 0x01,
  USAGE_PAGE(1), 0x01,
  USAGE(1), 0x30,
  USAGE(1), 0x31,
  LOGICAL_MINIMUM(1), 0x81,
  LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1), 0x08,
  REPORT_COUNT(1), 0x02,
  HIDINPUT(1), 0x06,
  USAGE(1), 0x38,
  LOGICAL_MINIMUM(1), 0x81,
  LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1), 0x08,
  REPORT_COUNT(1), 0x01,
  HIDINPUT(1), 0x06,
  END_COLLECTION(0),
  END_COLLECTION(0),
  USAGE_PAGE(1), 0x0C,
  USAGE(1), 0x01,
  COLLECTION(1), 0x01,
  REPORT_ID(1), 0x02,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(2), 0xFF, 0x03,
  USAGE_MINIMUM(1), 0x00,
  USAGE_MAXIMUM(2), 0xFF, 0x03,
  REPORT_SIZE(1), 0x10,
  REPORT_COUNT(1), 0x01,
  HIDINPUT(1), 0x00,
  END_COLLECTION(0)
};
String gpsLine;
String gpsLatitude = "--";
String gpsLongitude = "--";
String gpsSpeed = "--";
String gpsSatellites = "--";
bool gpsFix = false;
unsigned long gpsLastFixMillis = 0;
static constexpr size_t GPS_SATELLITE_LIMIT = 24;
uint16_t gpsSatelliteIds[GPS_SATELLITE_LIMIT] = {};
uint8_t gpsSatelliteElevations[GPS_SATELLITE_LIMIT] = {};
uint16_t gpsSatelliteAzimuths[GPS_SATELLITE_LIMIT] = {};
uint8_t gpsSatelliteSnr[GPS_SATELLITE_LIMIT] = {};
char gpsSatelliteSystems[GPS_SATELLITE_LIMIT][3] = {};
unsigned long gpsSatelliteLastSeen[GPS_SATELLITE_LIMIT] = {};
size_t gpsSatelliteCount = 0;
unsigned long gpsLastSatelliteUpdate = 0;
size_t gpsSatellitePage = 0;
uint8_t i2cAddresses[32];
size_t i2cAddressCount = 0;
bool i2cScanOverflow = false;
bool bleepAudioReady = false;
bool bleepI2SStarted = false;
bool bleepMuted = false;
bool notificationsEnabled = true;
bool notificationSoundsEnabled = true;
String notificationSettingsStatus = "Preferencias salvas";
struct tm dateTimeDraft = {};
String dateTimeStatus = "Ajuste manual disponivel";
String bleepStatus = "Toque em um pad";
struct AppPackageEntry {
  String id;
  String name;
  String version;
  String description;
  String kind;
  String catalogPath;
  bool installed;
};
static constexpr size_t APP_PACKAGE_LIMIT = 8;
AppPackageEntry appPackages[APP_PACKAGE_LIMIT];
size_t appPackageCount = 0;
size_t appStorePage = 0;
size_t installedAppsPage = 0;
String appStoreStatus = "Catalogo local";
String selectedPackageId = "";
unsigned long appStoreAnimationUntil = 0;
unsigned long appStoreAnimationUpdateAt = 0;
unsigned long appStoreEnteredAt = 0;
unsigned long appStoreProgressRedrawAt = 0;
int appStorePulseRow = -1;
int appStoreDownloadPercent = 0;
bool appStoreDownloadActive = false;
uint8_t *trueTypeFontData = nullptr;
size_t trueTypeFontSize = 0;
struct FontOption {
  const char* name;
  const char* path;
};
const FontOption FONT_OPTIONS[] = {
  {"Padrao GFX", nullptr},
  {"Roboto", "/fonts/roboto.ttf"},
  {"Segoe UI", "/fonts/segoeui.ttf"},
  {"Comic Sans MS", "/fonts/comic_sans_ms.ttf"},
  {"Arial", "/fonts/arial.ttf"},
  {"Times New Roman", "/fonts/times_new_roman.ttf"},
  {"Elephant", "/fonts/elephant.ttf"},
  {"MiSans", "/fonts/misans.ttf"},
  {"Fonte baixada", "/fonts/downloaded-font.ttf"}
};
constexpr int FONT_OPTION_COUNT = sizeof(FONT_OPTIONS) / sizeof(FONT_OPTIONS[0]);
int selectedFontIndex = 0;
String fontStatus = "Fonte padrao";
String remoteFirmwareVersion = "";
String remoteFirmwareUrl = "";
String updateStatusMessage = "Nao verificado";
bool updateAvailable = false;

int effectiveScreenBrightness() {
  int brightness = screenBrightness;
  if (powerSavingMode) brightness = min(brightness, 60);
  if (theaterMode) brightness = min(brightness, 20);
  return brightness;
}

void updateWeatherIfDue() {
  if (!screenIsOff && currentScreen == STATE_WEATHER &&
      WiFi.status() == WL_CONNECTED &&
      (lastWeatherAttemptAt == 0 ||
       millis() - lastWeatherAttemptAt >= 1800000UL)) {
    lastWeatherAttemptAt = millis();
    refreshWeather();
    needsRedraw = true;
  }
}

void applyScreenBrightness() {
  displayPanel->setBrightness(effectiveScreenBrightness());
}

bool ensureTlsTime() {
  time_t now = time(nullptr);
  if (now >= 1704067200) return true;
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  unsigned long startedAt = millis();
  while (millis() - startedAt < 8000UL) {
    delay(200);
    now = time(nullptr);
    if (now >= 1704067200) return true;
  }
  return false;
}

void configureTrustedTls(WiFiClientSecure& client) {
  client.useBuiltinCACertBundle();
}

bool writeMax30102Register(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MAX30102_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMax30102Register(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(MAX30102_ADDRESS);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 ||
      Wire.requestFrom(MAX30102_ADDRESS, static_cast<uint8_t>(1)) != 1) {
    return false;
  }
  value = Wire.read();
  return true;
}

bool initializeMax30102() {
  uint8_t partId = 0;
  if (!readMax30102Register(0xFF, partId) || partId != 0x15) {
    max30102Status = "MAX30102 ausente (I2C 0x57)";
    Serial.println("Cardio: MAX30102 nao detectado no I2C 0x57.");
    return false;
  }
  if (!writeMax30102Register(0x09, 0x40)) {
    max30102Status = "Falha ao reiniciar MAX30102";
    return false;
  }
  delay(100);
  bool configured =
    writeMax30102Register(0x04, 0x00) &&
    writeMax30102Register(0x05, 0x00) &&
    writeMax30102Register(0x06, 0x00) &&
    writeMax30102Register(0x08, 0x5F) &&
    writeMax30102Register(0x09, 0x03) &&
    writeMax30102Register(0x0A, 0x27) &&
    writeMax30102Register(0x0C, 0x24) &&
    writeMax30102Register(0x0D, 0x24);
  max30102Status = configured ? "Coloque o dedo no sensor"
                              : "Falha ao configurar MAX30102";
  if (!configured) {
    Serial.println("Cardio: falha ao configurar o MAX30102.");
  }
  return configured;
}

void updateMax30102(unsigned long now) {
  if (!max30102Ready || now - lastMax30102SampleAt < 5UL) return;
  uint8_t writePointer = 0;
  uint8_t readPointer = 0;
  if (!readMax30102Register(0x04, writePointer) ||
      !readMax30102Register(0x06, readPointer)) {
    max30102Status = "Falha de comunicacao I2C";
    return;
  }
  uint8_t samplesAvailable =
    static_cast<uint8_t>((writePointer - readPointer) & 0x1F);
  if (samplesAvailable == 0) return;

  uint8_t sample[6];
  while (samplesAvailable-- > 0) {
    Wire.beginTransmission(MAX30102_ADDRESS);
    Wire.write(0x07);
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(MAX30102_ADDRESS, static_cast<uint8_t>(6)) != 6) {
      max30102Status = "Falha ao ler o sensor";
      return;
    }
    for (uint8_t& value : sample) value = Wire.read();
    uint32_t red = ((static_cast<uint32_t>(sample[0]) & 0x03) << 16) |
                   (static_cast<uint32_t>(sample[1]) << 8) | sample[2];
    uint32_t ir = ((static_cast<uint32_t>(sample[3]) & 0x03) << 16) |
                  (static_cast<uint32_t>(sample[4]) << 8) | sample[5];
    lastMax30102SampleAt = now;
    max30102FingerPresent = ir >= 20000UL;
    if (!max30102FingerPresent) {
      max30102WindowCount = 0;
      max30102WindowIndex = 0;
      max30102IrBaseline = 0.0f;
      max30102LastPeakAt = 0;
      measuredHeartRate = 0;
      estimatedSpO2 = 0;
      max30102PreviousSample = 0;
      max30102PreviousPreviousSample = 0;
      max30102Status = "Coloque o dedo no sensor";
      continue;
    }

    if (max30102IrBaseline == 0.0f) {
      max30102IrBaseline = static_cast<float>(ir);
    }
    max30102IrBaseline +=
      (static_cast<float>(ir) - max30102IrBaseline) * 0.02f;
    float peakThreshold = max(250.0f, max30102IrBaseline * 0.003f);
    if (max30102PreviousSample > max30102PreviousPreviousSample &&
        max30102PreviousSample >= ir &&
        static_cast<float>(max30102PreviousSample) >
          max30102IrBaseline + peakThreshold) {
      unsigned long peakAt = now;
      if (max30102LastPeakAt != 0) {
        unsigned long interval = peakAt - max30102LastPeakAt;
        if (interval >= 300UL && interval <= 1500UL) {
          measuredHeartRate = static_cast<int>(60000UL / interval);
        }
      }
      max30102LastPeakAt = peakAt;
    }
    max30102PreviousPreviousSample = max30102PreviousSample;
    max30102PreviousSample = ir;
    max30102RedWindow[max30102WindowIndex] = red;
    max30102IrWindow[max30102WindowIndex] = ir;
    max30102WindowIndex =
      (max30102WindowIndex + 1) % MAX30102_WINDOW_SIZE;
    if (max30102WindowCount < MAX30102_WINDOW_SIZE) ++max30102WindowCount;
    if (max30102WindowCount == MAX30102_WINDOW_SIZE) {
      uint32_t redMin = UINT32_MAX;
      uint32_t redMax = 0;
      uint32_t irMin = UINT32_MAX;
      uint32_t irMax = 0;
      uint64_t redTotal = 0;
      uint64_t irTotal = 0;
      for (size_t i = 0; i < MAX30102_WINDOW_SIZE; ++i) {
        redMin = min(redMin, max30102RedWindow[i]);
        redMax = max(redMax, max30102RedWindow[i]);
        irMin = min(irMin, max30102IrWindow[i]);
        irMax = max(irMax, max30102IrWindow[i]);
        redTotal += max30102RedWindow[i];
        irTotal += max30102IrWindow[i];
      }
      uint32_t redDc = static_cast<uint32_t>(
        redTotal / MAX30102_WINDOW_SIZE);
      uint32_t irDc = static_cast<uint32_t>(
        irTotal / MAX30102_WINDOW_SIZE);
      uint32_t redAc = redMax - redMin;
      uint32_t irAc = irMax - irMin;
      if (redDc > 0 && irDc > 0 && irAc > 0) {
        float ratio = (static_cast<float>(redAc) * irDc) /
                      (static_cast<float>(redDc) * irAc);
        float estimate = 110.0f - 25.0f * ratio;
        if (ratio >= 0.4f && ratio <= 2.0f &&
            estimate >= 70.0f && estimate <= 100.0f) {
          estimatedSpO2 = static_cast<int>(estimate + 0.5f);
        }
      }
      max30102Status = "Estimativa experimental (nao medica)";
    } else {
      max30102Status = "Medindo; mantenha o dedo parado";
    }
  }
  if (max30102LastPeakAt != 0 && now - max30102LastPeakAt > 3000UL) {
    measuredHeartRate = 0;
  }
}

String currentDateKey() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 0)) return "";
  char date[9];
  strftime(date, sizeof(date), "%Y%m%d", &timeinfo);
  return String(date);
}

void updateFitnessSensors(unsigned long now) {
  if (!accelerometerReady || now - lastFitnessSampleAt < 40UL) return;
  lastFitnessSampleAt = now;
  float x;
  float y;
  float z;
  if (!airMouseImu.getAccelerometer(x, y, z)) return;
  float magnitude = sqrtf(x * x + y * y + z * z);
  accelerationBaseline += (magnitude - accelerationBaseline) * 0.02f;
  float delta = magnitude - accelerationBaseline;
  bool moving = fabsf(delta) > 0.12f;
  if (sleepTrackingActive && moving) ++sleepMotionEvents;

  if (delta > 0.18f && previousAccelerationDelta <= 0.18f &&
      now - lastStepAt >= 280UL) {
    ++dailyStepCount;
    lastStepAt = now;
    if (dailyStepCount % 10 == 0) {
      String dateKey = currentDateKey();
      if (!dateKey.isEmpty()) {
        stepDateKey = dateKey;
        preferences.putString("step_date", stepDateKey);
      }
      preferences.putUInt("steps", dailyStepCount);
    }
    if (currentScreen == STATE_STEP_COUNTER ||
        currentScreen == STATE_WORKOUT) {
      needsRedraw = true;
    }
  }
  bool stepPeakArmed = true;
  previousAccelerationDelta = delta;

  if (sleepTrackingActive) {
    sleepDurationMinutes = (now - sleepTrackingStartedAt) / 60000UL;
    if (sleepMinuteStartedAt == 0) sleepMinuteStartedAt = now;
    if (now - sleepMinuteStartedAt >= 60000UL) {
      if (sleepMotionEvents < 8) ++sleepRestMinutes;
      sleepMotionEvents = 0;
      sleepMinuteStartedAt = now;
      lastSleepRestMinutes = sleepRestMinutes;
      if (now - lastSleepPersistAt >= 300000UL) {
        preferences.putUInt("sleep_rest", sleepRestMinutes);
        preferences.putUInt("sleep_total", sleepDurationMinutes);
        lastSleepPersistAt = now;
      }
      if (currentScreen == STATE_SLEEP_MONITOR) needsRedraw = true;
    }
  }
  if (workoutActive) {
    workoutElapsedSeconds = (now - workoutStartedAt) / 1000UL;
  }

  String dateKey = currentDateKey();
  if (!dateKey.isEmpty() && !stepDateKey.isEmpty() &&
      dateKey != stepDateKey) {
    dailyStepCount = 0;
    stepDateKey = dateKey;
    preferences.putString("step_date", stepDateKey);
    preferences.putUInt("steps", dailyStepCount);
  } else if (!dateKey.isEmpty() && stepDateKey.isEmpty()) {
    stepDateKey = dateKey;
    preferences.putString("step_date", stepDateKey);
  }
}

void toggleSleepTracking() {
  sleepTrackingActive = !sleepTrackingActive;
  sleepMinuteStartedAt = millis();
  sleepMotionEvents = 0;
  lastSleepPersistAt = millis();
  if (sleepTrackingActive) {
    sleepRestMinutes = 0;
    sleepDurationMinutes = 0;
    sleepTrackingStartedAt = millis();
  } else {
    lastSleepRestMinutes = sleepRestMinutes;
    lastSleepDurationMinutes = sleepDurationMinutes;
    preferences.putUInt("sleep_rest", lastSleepRestMinutes);
    preferences.putUInt("sleep_total", lastSleepDurationMinutes);
  }
  needsRedraw = true;
}

void finishWorkout() {
  if (!workoutActive) return;
  workoutElapsedSeconds = (millis() - workoutStartedAt) / 1000UL;
  lastWorkoutSteps = dailyStepCount - workoutStartSteps;
  lastWorkoutDurationSeconds = workoutElapsedSeconds;
  preferences.putUInt("last_workout", lastWorkoutSteps);
  preferences.putUInt("workout_time", lastWorkoutDurationSeconds);
  workoutActive = false;
  needsRedraw = true;
}

const char* weatherDescription(int code) {
  if (code == 0) return "Ceu limpo";
  if (code <= 3) return "Nublado";
  if (code == 45 || code == 48) return "Nevoeiro";
  if (code >= 51 && code <= 57) return "Garoa";
  if (code >= 61 && code <= 67) return "Chuva";
  if (code >= 71 && code <= 77) return "Neve";
  if (code >= 80 && code <= 82) return "Pancadas";
  if (code >= 85 && code <= 86) return "Neve";
  if (code >= 95) return "Trovoada";
  return "Condicao variavel";
}

void refreshWeather() {
  if (WiFi.status() != WL_CONNECTED) {
    weatherStatus = weatherHasData ? "Offline: exibindo cache"
                                   : "Conecte o Wi-Fi";
    return;
  }
  if (!ensureTlsTime()) {
    weatherStatus = weatherHasData ? "Hora invalida: exibindo cache"
                                   : "Falha ao sincronizar hora";
    return;
  }

  bool useGps = gpsFix && gpsLastFixMillis != 0 &&
                millis() - gpsLastFixMillis <= 10000UL;
  String latitude = useGps ? gpsLatitude : "-23.5505";
  String longitude = useGps ? gpsLongitude : "-46.6333";
  String url = "https://api.open-meteo.com/v1/forecast?latitude=";
  url += latitude;
  url += "&longitude=";
  url += longitude;
  url += "&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,wind_speed_10m&timezone=auto";

  WiFiClientSecure secureClient;
  configureTrustedTls(secureClient);
  secureClient.setTimeout(8000);
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(secureClient, url)) {
    weatherStatus = weatherHasData ? "Falha de rede: exibindo cache"
                                   : "Falha ao abrir servico de clima";
    return;
  }
  http.addHeader("User-Agent", "Smartwatch-OS");
  int responseCode = http.GET();
  if (responseCode != HTTP_CODE_OK) {
    http.end();
    weatherStatus = weatherHasData ? "Clima indisponivel: cache local"
                                   : "Servico de clima indisponivel";
    return;
  }
  String payload = http.getString();
  http.end();
  if (payload.isEmpty() || payload.length() > 8192) {
    weatherStatus = weatherHasData ? "Resposta invalida: exibindo cache"
                                   : "Resposta de clima invalida";
    return;
  }
  JsonDocument document;
  DeserializationError error = deserializeJson(document, payload);
  JsonObject current = document["current"].as<JsonObject>();
  if (error || current.isNull()) {
    weatherStatus = weatherHasData ? "Resposta invalida: exibindo cache"
                                   : "Resposta de clima invalida";
    return;
  }

  float temperature = current["temperature_2m"].as<float>();
  float feelsLike = current["apparent_temperature"].as<float>();
  float wind = current["wind_speed_10m"].as<float>();
  int humidity = current["relative_humidity_2m"].as<int>();
  int code = current["weather_code"].as<int>();
  if (!isfinite(temperature) || !isfinite(feelsLike) ||
      !isfinite(wind) || humidity < 0 || humidity > 100 ||
      code < 0 || code > 99) {
    weatherStatus = weatherHasData ? "Dados invalidos: exibindo cache"
                                   : "Dados meteorologicos invalidos";
    return;
  }

  weatherTemperature = temperature;
  weatherFeelsLike = feelsLike;
  weatherWindSpeed = wind;
  weatherHumidity = humidity;
  weatherCode = code;
  weatherFromGps = useGps;
  weatherHasData = true;
  weatherLastUpdateEpoch = static_cast<unsigned long>(time(nullptr));
  weatherStatus = useGps ? "Atualizado via GPS" : "Atualizado (Sao Paulo)";
  preferences.putFloat("weather_temp", weatherTemperature);
  preferences.putFloat("weather_feels", weatherFeelsLike);
  preferences.putFloat("weather_wind", weatherWindSpeed);
  preferences.putInt("weather_humidity", weatherHumidity);
  preferences.putInt("weather_code", weatherCode);
  preferences.putULong("weather_updated", weatherLastUpdateEpoch);
}

void reportAppDownloadProgress(const char* label, size_t current,
                              size_t total) {
  appStoreDownloadActive = true;
  appStoreDownloadPercent = total > 0
    ? static_cast<int>(min(static_cast<size_t>(100), current * 100 / total))
    : 0;
  appStoreStatus = String(label) + " " +
                   String(appStoreDownloadPercent) + "%";
  unsigned long now = millis();
  if (currentScreen == STATE_APP_STORE &&
      now - appStoreProgressRedrawAt >= 250UL) {
    appStoreProgressRedrawAt = now;
    renderCurrentScreen();
  }
}

bool commitLittleFsFile(const String& temporaryPath,
                        const String& destinationPath) {
  String backupPath = destinationPath + ".bak";
  LittleFS.remove(backupPath);
  bool hasPrevious = LittleFS.exists(destinationPath);
  if (hasPrevious && !LittleFS.rename(destinationPath, backupPath)) {
    LittleFS.remove(temporaryPath);
    return false;
  }
  if (!LittleFS.rename(temporaryPath, destinationPath)) {
    if (hasPrevious) LittleFS.rename(backupPath, destinationPath);
    LittleFS.remove(temporaryPath);
    return false;
  }
  if (hasPrevious) LittleFS.remove(backupPath);
  return true;
}

void finishAppDownload() {
  appStoreDownloadActive = false;
  appStoreDownloadPercent = 0;
  needsRedraw = true;
}

// Percentual de bateria lido do AXP2101 (I2C 0x34, registro 0xA4). -1 = indisponivel.
int readBatteryPercent() {
  Wire.beginTransmission(0x34);
  Wire.write(0xA4);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(0x34, 1) < 1) return -1;
  int value = Wire.read();
  return (value >= 0 && value <= 100) ? value : -1;
}

// Tela exibida antes de o painel entrar em repouso (AOD). Usada ao acordar.
AppState screenBeforeAod = STATE_WELCOME;

// Ponto UNICO de navegacao. Regras do cadastro do nome:
//  - sem nome salvo, so existem WELCOME (cadastro) e AOD (repouso);
//  - durante a digitacao do nome nenhuma outra tela pode ser aberta.
void setScreen(AppState nextScreen) {
  if (nextScreen != STATE_AOD) {
    if (userName.isEmpty()) {
      editingUserName = true;
      nextScreen = STATE_WELCOME;
    } else if (currentScreen == STATE_WELCOME && editingUserName &&
               nextScreen != STATE_WELCOME) {
      return;
    }
  }
  if (nextScreen != currentScreen) {
    previousScreen = currentScreen;
    currentScreen = nextScreen;
    focusIndex = -1;
    screenTransitionUntil = millis() + 220;
    needsRedraw = true;
  }
}

// Acorda o painel e volta exatamente para a tela que estava aberta antes do AOD.
void wakeFromSleep() {
  screenIsOff = false;
  lastActivityTime = millis();
  applyScreenBrightness();
  if (currentScreen == STATE_AOD) {
    setScreen(screenBeforeAod == STATE_AOD ? STATE_WATCH_FACE : screenBeforeAod);
  }
  needsRedraw = true;
}

void saveSettings() {
  preferences.putInt("brightness", screenBrightness);
  preferences.putInt("sound", soundLevel);
  preferences.putInt("timeout", screenTimeoutSeconds);
  preferences.putLong("timezone", timezoneOffsetSeconds);
  preferences.putInt("font", selectedFontIndex);
  preferences.putInt("appearance_color", appearanceColorIndex);
  preferences.putInt("watch_face_style", watchFaceStyle);
  preferences.putInt("wallpaper", wallpaperIndex);
  preferences.putBool("power_save", powerSavingMode);
  preferences.putBool("aod", aodEnabled);
  preferences.putBool("bluetooth", bluetoothEnabled);
  preferences.putBool("sound_muted", bleepMuted);
  preferences.putUChar("lang", appLanguage);
  preferences.putBool("notifications", notificationsEnabled);
  preferences.putBool("notify_sound", notificationSoundsEnabled);
}

void checkForFirmwareUpdate() {
  if (WiFi.status() != WL_CONNECTED) {
    updateStatusMessage = "Wi-Fi desconectado";
    updateAvailable = false;
    needsRedraw = true;
    return;
  }
  if (!ensureTlsTime()) {
    updateStatusMessage = "Falha ao sincronizar hora TLS";
    updateAvailable = false;
    needsRedraw = true;
    return;
  }

  String apiUrl = "https://api.github.com/repos/";
  apiUrl += GITHUB_OWNER;
  apiUrl += "/";
  apiUrl += GITHUB_REPOSITORY;
  apiUrl += "/releases/latest";

  WiFiClientSecure secureClient;
  configureTrustedTls(secureClient);
  HTTPClient http;
  http.setTimeout(8000);
  http.begin(secureClient, apiUrl);
  http.addHeader("Accept", "application/vnd.github+json");
  http.addHeader("User-Agent", "Smartwatch-OS");

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    updateStatusMessage = "Erro ao consultar";
    updateAvailable = false;
    http.end();
    needsRedraw = true;
    return;
  }

  JsonDocument release;
  DeserializationError jsonError = deserializeJson(release, http.getStream());
  http.end();
  if (jsonError) {
    updateStatusMessage = "Resposta invalida";
    updateAvailable = false;
    needsRedraw = true;
    return;
  }

  remoteFirmwareVersion = release["tag_name"] | "";
  remoteFirmwareUrl = "";
  JsonArray assets = release["assets"].as<JsonArray>();
  for (JsonObject asset : assets) {
    String assetName = asset["name"] | "";
    if (assetName == FIRMWARE_ASSET_NAME) {
      remoteFirmwareUrl = asset["browser_download_url"] | "";
      break;
    }
  }

  String normalizedRemote = remoteFirmwareVersion;
  normalizedRemote.replace("v", "");
  updateAvailable =
    normalizedRemote.length() > 0 &&
    remoteFirmwareUrl.length() > 0 &&
    normalizedRemote != FIRMWARE_VERSION;
  updateStatusMessage = updateAvailable ? "Atualizacao disponivel" : "Sistema atualizado";
  needsRedraw = true;
}

void installFirmwareUpdate() {
  if (!updateAvailable || remoteFirmwareUrl.length() == 0) {
    updateStatusMessage = "Verifique primeiro";
    needsRedraw = true;
    return;
  }
  if (WiFi.status() != WL_CONNECTED || !ensureTlsTime()) {
    updateStatusMessage = WiFi.status() == WL_CONNECTED
      ? "Falha ao sincronizar hora TLS" : "Wi-Fi desconectado";
    needsRedraw = true;
    return;
  }

  updateStatusMessage = "Baixando firmware...";
  needsRedraw = true;
  renderCurrentScreen();

  WiFiClientSecure secureClient;
  configureTrustedTls(secureClient);
  secureClient.setTimeout(15000);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.onProgress([](int current, int total) {
    if (total > 0) {
      updateStatusMessage = "Atualizando " + String((current * 100) / total) + "%";
      needsRedraw = true;
    }
  });

  t_httpUpdate_return result = httpUpdate.update(secureClient, remoteFirmwareUrl);
  if (result == HTTP_UPDATE_OK) {
    updateStatusMessage = "Reiniciando...";
  } else if (result == HTTP_UPDATE_NO_UPDATES) {
    updateStatusMessage = "Nenhuma atualizacao";
  } else {
    updateStatusMessage = "Falha na atualizacao";
  }
  needsRedraw = true;
}

void clearTrueTypeFont() {
  if (trueTypeFontLoaded) {
    trueTypeFont.unloadFont();
  }
  free(trueTypeFontData);
  trueTypeFontData = nullptr;
  trueTypeFontSize = 0;
  trueTypeFontLoaded = false;
}

bool loadTrueTypeFontFromLittleFS(const char* path) {
  clearTrueTypeFont();
  File fontFile = LittleFS.open(path, "r");
  if (!fontFile || fontFile.isDirectory()) {
    return false;
  }

  size_t fontSize = fontFile.size();
  if (fontSize == 0) {
    fontFile.close();
    return false;
  }

  uint8_t *fontData = (uint8_t *)ps_malloc(fontSize);
  if (!fontData) {
    fontFile.close();
    return false;
  }

  size_t bytesRead = fontFile.read(fontData, fontSize);
  fontFile.close();
  if (bytesRead != fontSize) {
    free(fontData);
    return false;
  }

  FT_Error result = trueTypeFont.loadFont(fontData, fontSize);
  if (result != 0) {
    free(fontData);
    return false;
  }

  trueTypeFontData = fontData;
  trueTypeFontSize = fontSize;
  trueTypeFont.setDrawer(lcd);
  trueTypeFont.setDebugLevel(OFR_ERROR);
  trueTypeFontLoaded = true;
  return true;
}

bool loadSelectedFont() {
  const FontOption& option = FONT_OPTIONS[selectedFontIndex];
  if (option.path == nullptr) {
    clearTrueTypeFont();
    fontStatus = "Fonte padrao";
    return true;
  }

  if (!loadTrueTypeFontFromLittleFS(option.path)) {
    fontStatus = "Arquivo ausente/invalido";
    Serial.printf("Fonte %s indisponivel em %s.\n", option.name, option.path);
    return false;
  }

  fontStatus = "Fonte carregada";
  return true;
}

void selectFont(int direction) {
  int next = selectedFontIndex;
  for (int tries = 0; tries < FONT_OPTION_COUNT; ++tries) {
    next = (next + direction + FONT_OPTION_COUNT) % FONT_OPTION_COUNT;
    const char* path = FONT_OPTIONS[next].path;
    if (path == nullptr || (littleFsReady && LittleFS.exists(path))) break;
  }
  selectedFontIndex = next;
  preferences.putInt("font", selectedFontIndex);
  loadSelectedFont();
  needsRedraw = true;
}

void FontAwareCanvas::setCursor(int16_t x, int16_t y) {
  Arduino_Canvas::setCursor(x, y);
  fontCursorX = x;
  fontCursorY = y;
  fontLineStartX = x;
}

void FontAwareCanvas::setTextSize(uint8_t size) {
  Arduino_Canvas::setTextSize(size);
  fontPixelSize = static_cast<unsigned int>(size ? size : 1) * 8;
}

void FontAwareCanvas::setTextSize(uint8_t sizeX, uint8_t sizeY) {
  Arduino_Canvas::setTextSize(sizeX, sizeY);
  uint8_t size = sizeX > sizeY ? sizeX : sizeY;
  fontPixelSize = static_cast<unsigned int>(size ? size : 1) * 8;
}

void FontAwareCanvas::setTextSize(uint8_t sizeX, uint8_t sizeY,
                                  uint8_t pixelMargin) {
  Arduino_Canvas::setTextSize(sizeX, sizeY, pixelMargin);
  uint8_t size = sizeX > sizeY ? sizeX : sizeY;
  fontPixelSize = static_cast<unsigned int>(size ? size : 1) * 8;
}

void FontAwareCanvas::setTextColor(uint16_t color) {
  Arduino_Canvas::setTextColor(color);
  fontForeground = color;
  fontBackground = color;
  fontBackgroundOpaque = false;
}

void FontAwareCanvas::setTextColor(uint16_t color, uint16_t background) {
  Arduino_Canvas::setTextColor(color, background);
  fontForeground = color;
  fontBackground = background;
  fontBackgroundOpaque = true;
}

void FontAwareCanvas::setTextWrap(bool wrap) {
  Arduino_Canvas::setTextWrap(wrap);
  fontWrap = wrap;
}

size_t FontAwareCanvas::print(const char* text) {
  if (text == nullptr) {
    return 0;
  }
  if (!trueTypeFontLoaded) {
    return Arduino_Canvas::print(text);
  }

  size_t textLength = strlen(text);
  if (strchr(text, '\n') || strchr(text, '\r')) {
    for (size_t i = 0; i < textLength; ++i) {
      write(static_cast<uint8_t>(text[i]));
    }
    return textLength;
  }

  trueTypeFont.setFontSize(fontPixelSize);
  trueTypeFont.setBackgroundFillMethod(
    fontBackgroundOpaque ? BgFillMethod::Block : BgFillMethod::None);
  uint32_t textWidth = trueTypeFont.getTextWidth("%s", text);
  if (fontWrap && fontCursorX > fontLineStartX &&
      fontCursorX + textWidth > width()) {
    for (size_t i = 0; i < textLength; ++i) {
      write(static_cast<uint8_t>(text[i]));
    }
    return textLength;
  }

  trueTypeFont.drawString(text, fontCursorX, fontCursorY,
                          fontForeground, fontBackground);
  fontCursorX += textWidth;
  Arduino_Canvas::setCursor(fontCursorX, fontCursorY);
  return textLength;
}

size_t FontAwareCanvas::print(const String& text) {
  return print(text.c_str());
}

size_t FontAwareCanvas::println(const char* text) {
  size_t written = print(text);
  return written + Arduino_Canvas::println();
}

size_t FontAwareCanvas::println(const String& text) {
  return println(text.c_str());
}

size_t FontAwareCanvas::write(uint8_t value) {
  if (!trueTypeFontLoaded) {
    return Arduino_Canvas::write(value);
  }
  if (value == '\r') {
    return 1;
  }
  if (value == '\n') {
    utf8Length = 0;
    utf8ExpectedLength = 0;
    fontCursorX = fontLineStartX;
    fontCursorY += fontPixelSize + fontPixelSize / 4;
    Arduino_Canvas::setCursor(fontCursorX, fontCursorY);
    return 1;
  }

  if (utf8ExpectedLength == 0) {
    if (value < 0x80) {
      utf8Bytes[0] = value;
      utf8Length = 1;
      drawFontGlyph();
      utf8Length = 0;
      return 1;
    }

    if ((value & 0xE0) == 0xC0) {
      utf8ExpectedLength = 2;
    } else if ((value & 0xF0) == 0xE0) {
      utf8ExpectedLength = 3;
    } else if ((value & 0xF8) == 0xF0) {
      utf8ExpectedLength = 4;
    } else {
      return 1;
    }
    utf8Bytes[0] = value;
    utf8Length = 1;
    return 1;
  }

  if ((value & 0xC0) != 0x80) {
    utf8Length = 0;
    utf8ExpectedLength = 0;
    return write(value);
  }

  utf8Bytes[utf8Length++] = value;
  if (utf8Length == utf8ExpectedLength) {
    drawFontGlyph();
    utf8Length = 0;
    utf8ExpectedLength = 0;
  }
  return 1;
}

void FontAwareCanvas::drawFontGlyph() {
  utf8Bytes[utf8Length] = '\0';
  trueTypeFont.setFontSize(fontPixelSize);
  trueTypeFont.setBackgroundFillMethod(
    fontBackgroundOpaque ? BgFillMethod::Block : BgFillMethod::None);
  uint32_t glyphWidth = trueTypeFont.getTextWidth("%s", utf8Bytes);
  if (fontWrap && fontCursorX > fontLineStartX &&
      fontCursorX + glyphWidth > width()) {
    fontCursorX = fontLineStartX;
    fontCursorY += fontPixelSize + fontPixelSize / 4;
  }
  trueTypeFont.drawString(reinterpret_cast<const char*>(utf8Bytes),
                          fontCursorX, fontCursorY,
                          fontForeground, fontBackground);
  fontCursorX += glyphWidth;
  Arduino_Canvas::setCursor(fontCursorX, fontCursorY);
}

void drawScreenTransition() {
  unsigned long phase = millis() % 220UL;
  int centerRadius = static_cast<int>(286UL - phase);
  lcd.drawCircle(LCD_WIDTH / 2, LCD_HEIGHT / 2,
                 constrain(centerRadius, 40, 286),
                 appearanceAccentColor());
  lcd.drawCircle(LCD_WIDTH / 2, LCD_HEIGHT / 2,
                 constrain(centerRadius - 18, 24, 268),
                 TFT_DARKGREY);
  lcd.drawCircle(LCD_WIDTH / 2, LCD_HEIGHT / 2,
                 constrain(centerRadius - 36, 12, 250),
                 appearanceAccentColor());
  lcd.flush();
  if (currentScreen == STATE_WELCOME) {
    screenTransitionUntil = 0;
  }
}

void drawTypography(uint8_t size, uint16_t color, uint16_t background,
                    int x, int y, const char* text) {
  if (trueTypeFontLoaded) {
    trueTypeFont.setFontSize(static_cast<unsigned int>(size) * 8);
    trueTypeFont.setBackgroundFillMethod(
      color == background ? BgFillMethod::None : BgFillMethod::Block);
    trueTypeFont.drawString(text, x, y, color, background);
    lcd.setCursor(x + trueTypeFont.getTextWidth("%s", text), y);
    return;
  }

  lcd.setTextSize(size);
  lcd.setTextColor(color, background);
  lcd.setCursor(x, y);
  lcd.print(text);
}

void renderCurrentScreen() {
  lcd.fillScreen(TFT_BLACK);
  focusCount = 0;
  switch (currentScreen) {
    case STATE_WELCOME: drawWelcomeScreen(); break;
    case STATE_MENU: drawMenu(); break;
    case STATE_MEDIA_PLAYER: drawMediaPlayer(); break;
    case STATE_WIFI_ANALYZER: drawWifiAnalyzer(); break;
    case STATE_WIFI_PASSWORD: drawWifiPassword(); break;
    case STATE_WALLPAPERS: drawWallpapers(); break;
    case STATE_VOICE_RECORDER: drawVoiceRecorder(); break;
    case STATE_STEP_COUNTER: drawStepCounter(); break;
    case STATE_TIMER: drawTimer(); break;
    case STATE_ALARM: drawAlarm(); break;
    case STATE_STOPWATCH: drawStopwatch(); break;
    case STATE_GALLERY: drawGallery(); break;
    case STATE_COMPASS: drawCompass(); break;
    case STATE_CALCULATOR: drawCalculator(); break;
    case STATE_SETTINGS: drawSettings(); break;
    case STATE_ABOUT: drawAbout(); break;
    case STATE_CONNECTIVITY: drawConnectivity(); break;
    case STATE_POWER_SAVING: drawPowerSaving(); break;
    case STATE_BRIGHTNESS_CTRL: drawBrightnessCtrl(); break;
    case STATE_APPEARANCE_SETTINGS: drawAppearanceSettings(); break;
    case STATE_DATE_TIME_SETTINGS: drawDateTimeSettings(); break;
    case STATE_SOUND_CTRL: drawSoundCtrl(); break;
    case STATE_NOTIFICATION_SETTINGS: drawNotificationSettings(); break;
    case STATE_SCREEN_TIMEOUT: drawScreenTimeout(); break;
    case STATE_WEATHER: drawWeather(); break;
    case STATE_FLASHLIGHT: drawFlashlight(); break;
    case STATE_HTTP_CLIENT: drawHttpClient(); break;
    case STATE_HAPTIC_CTRL: drawHapticCtrl(); break;
    case STATE_POMODORO: drawPomodoro(); break;
    case STATE_REAL_COMPASS: drawRealCompass(); break;
    case STATE_BLE_MEDIA_CTRL: drawBleMediaCtrl(); break;
    case STATE_HEARTRATE_SPO2: drawHeartRateSpO2(); break;
    case STATE_SLEEP_MONITOR: drawSleepMonitor(); break;
    case STATE_WORKOUT: drawWorkout(); break;
    case STATE_VOICE_ASSISTANT: drawVoiceAssistant(); break;
    case STATE_GPS_TRACKER: drawGpsTracker(); break;
    case STATE_AIR_MOUSE: drawAirMouse(); break;
    case STATE_BLE_NOTIFICATIONS: drawBleNotifications(); break;
    case STATE_PHONE_CALENDAR: drawPhoneCalendar(); break;
    case STATE_PHONE_NOTIFICATIONS: drawPhoneNotifications(); break;
    case STATE_DICE: drawDiceGame(); break;
    case STATE_BREAKOUT: drawBreakout(); break;
    case STATE_PASSWORD_GENERATOR: drawPasswordGenerator(); break;
    case STATE_GPIO_MANAGER: drawGpioManager(); break;
    case STATE_TASK_MANAGER: drawTaskManager(); break;
    case STATE_SERVICE_MANAGER: drawServiceManager(); break;
    case STATE_BOARD_VIEWER: drawBoardViewer(); break;
    case STATE_UNIT_CONVERTER: drawUnitConverter(); break;
    case STATE_VOICE_NOTES: drawVoiceNotes(); break;
    case STATE_NOTE_EDITOR: drawNotesEditor(); break;
    case STATE_SOS_FLASHLIGHT: drawSosFlashlight(); break;
    case STATE_INSTRUMENT_TUNER: drawInstrumentTuner(); break;
    case STATE_BT_SCANNER: drawBtScanner(); break;
    case STATE_RPM_TACHOMETER: drawRpmTachometer(); break;
    case STATE_TODO_LIST: drawTodoList(); break;
    case STATE_ENV_MONITOR: drawEnvMonitor(); break;
    case STATE_EMF_METER: drawEmfMeter(); break;
    case STATE_WIFI_SNIFFER: drawWifiSniffer(); break;
    case STATE_ASTRO_COMPASS: drawAstroCompass(); break;
    case STATE_BLEEP_MIXER: drawBleepMixer(); break;
    case STATE_GPS_VIEWER: drawGpsViewer(); break;
    case STATE_I2C_SCANNER: drawI2CScanner(); break;
    case STATE_SNAKE: drawSnakeGame(); break;
    case STATE_GAME_2048: draw2048Game(); break;
    case STATE_TAMAGOTCHI: drawTamagotchi(); break;
    case STATE_APP_STORE: drawAppStore(); break;
    case STATE_INSTALLED_APPS: drawInstalledApps(); break;
    case STATE_INSTALLED_PACKAGE: drawInstalledPackage(); break;
    case STATE_WATCH_FACE: drawWatchFace(); break;
    case STATE_CONTROL_CENTER: drawControlCenter(); break;
    case STATE_AOD: drawAod(); break;
  }
  drawFocusRing();
  lcd.flush();
  // Transição reativada para todas as telas exceto o cadastro (welcome)
  if (currentScreen == STATE_WELCOME) {
    screenTransitionUntil = 0;
  }
  needsRedraw = false;
}

// ---------------- COMANDOS DE TEXTO PELA SERIAL ----------------
// Linhas iniciadas por '#'. Nao usam letras soltas, que ja sao atalhos de tela.
//   #FORMAT LITTLEFS -> arma a formatacao por 30 s
//   #CONFIRMA        -> executa a formatacao do LittleFS
String serialCommandLine;
bool serialCommandCapture = false;
unsigned long littleFsFormatArmedUntil = 0;

bool remountLittleFsAndCreateDirs() {
  if (!LittleFS.begin(false)) {
    littleFsReady = false;
    fontStatus = "LittleFS indisponivel";
    return false;
  }
  littleFsReady = true;
  LittleFS.mkdir("/apps");
  LittleFS.mkdir("/apps/catalog");
  LittleFS.mkdir("/apps/installed");
  LittleFS.mkdir("/fonts");
  return true;
}

void recoverLittleFsByUser() {
  Serial.println("LittleFS: formatando (confirmado pelo usuario)...");
  LittleFS.end();
  littleFsReady = false;
  if (!LittleFS.format()) {
    Serial.println("LittleFS: falha ao formatar. O relogio segue sem LittleFS.");
    fontStatus = "Falha ao formatar LittleFS";
    return;
  }
  if (!remountLittleFsAndCreateDirs()) {
    Serial.println("LittleFS: formatado, mas a montagem falhou.");
    return;
  }
  Serial.println("LittleFS: formatado e montado. Fontes e apps precisam ser baixados de novo.");
  selectedFontIndex = 0;  // volta para "Padrao GFX", pois as fontes foram apagadas
  preferences.putInt("font", 0);
  loadSelectedFont();
  needsRedraw = true;
}

void handleSerialTextCommand(const String& raw) {
  String line = raw;
  line.trim();
  line.toUpperCase();
  if (line == "FORMAT LITTLEFS") {
    littleFsFormatArmedUntil = millis() + 30000UL;
    Serial.println("ATENCAO: isto apaga fontes e apps baixados.");
    Serial.println("Para confirmar, envie em ate 30 s: #CONFIRMA");
    return;
  }
  if (line == "CONFIRMA") {
    if (littleFsFormatArmedUntil != 0 &&
        static_cast<long>(millis() - littleFsFormatArmedUntil) < 0) {
      littleFsFormatArmedUntil = 0;
      recoverLittleFsByUser();
    } else {
      Serial.println("Nenhuma formatacao pendente. Envie #FORMAT LITTLEFS antes.");
    }
    return;
  }
  Serial.print("Comando desconhecido: ");
  Serial.println(line);
}

// ---------------- BOTOES FISICOS ----------------
// BOOT (GPIO0): toque curto = confirmar; segurar 1 s = bloquear a tela.
// PWR (AXP2101): toque curto = voltar; segurar = desligar o aparelho.
bool confirmButtonDown = false;
bool confirmLongFired = false;
unsigned long confirmPressedAt = 0;
unsigned long lastPmuPoll = 0;
bool confirmPendingSingle = false;
unsigned long confirmFirstReleaseAt = 0;
const unsigned long DOUBLE_TAP_WINDOW_MS = 350UL;

// Abre o app instalado; sem ele (ou sem LittleFS) abre a tela interna.
void openPreferBuiltin(const char* appId, AppState fallback) {
  String id = appId;
  if (littleFsReady && LittleFS.exists(String("/apps/installed/") + id + ".json")) {
    launchInstalledPackage(id);
  } else {
    setScreen(fallback);
  }
}

void lockDisplayNow() {
  if (screenIsOff) return;
  if (aodEnabled) {
    screenIsOff = true;
    screenBeforeAod = currentScreen;
    setScreen(STATE_AOD);
    displayPanel->setBrightness(18);
    renderCurrentScreen();
  } else {
    screenIsOff = true;
    displayPanel->setBrightness(0);
  }
}

void powerOffDevice() {
  Serial.println("Desligando o aparelho (botao PWR).");
  displayPanel->setBrightness(0);
  delay(200);
  if (pmuReady) pmu.shutdown();
  esp_deep_sleep_start();  // sem fonte de acordar configurada, o chip fica desligado
}

void handleHardwareConfirm() {
  lastActivityTime = millis();
  if (screenIsOff) {
    wakeFromSleep();
    return;
  }
  switch (currentScreen) {
    case STATE_WELCOME:
      if (editingUserName) {
        saveUserName();
      } else if (!userName.isEmpty()) {
        setScreen(STATE_WATCH_FACE);
      }
      return;
    case STATE_WIFI_PASSWORD:
      connectWifiFromPassword();
      return;
    case STATE_WATCH_FACE:
      setScreen(STATE_MENU);
      return;
    default:
      break;
  }
  if (focusIndex >= 0 && focusIndex < focusCount) {
    FocusRect r = focusRects[focusIndex];
    dispatchTouchEvent(static_cast<uint16_t>(r.x + r.w / 2),
                       static_cast<uint16_t>(r.y + r.h / 2), 0x00);
    return;
  }
  if (currentScreen == STATE_DICE) startDiceRoll();
}

// BOOT curto (um toque): avanca o foco para o proximo item da tela.
void handleHardwareAdvance() {
  lastActivityTime = millis();
  if (focusCount <= 0) return;
  focusIndex = (focusIndex + 1) % focusCount;
  needsRedraw = true;
}

void handleHardwareBack() {
  lastActivityTime = millis();
  if (screenIsOff) {
    wakeFromSleep();
    return;
  }
  // O cadastro do nome nao pode ser cancelado pelo botao.
  if (currentScreen == STATE_WELCOME || currentScreen == STATE_WATCH_FACE) return;
  if (currentScreen == STATE_MENU) {
    setScreen(STATE_WATCH_FACE);
    return;
  }
  if (currentScreen == STATE_WIFI_PASSWORD) {
    setScreen(STATE_WIFI_ANALYZER);
    return;
  }
  dispatchTouchEvent(LCD_WIDTH / 2, 485, 0x00);  // mesmo ponto de "voltar" da tela
}

void updateHardwareButtons(unsigned long now) {
  bool down = digitalRead(PIN_BUTTON_CONFIRM) == LOW;
  if (down && !confirmButtonDown) {
    confirmButtonDown = true;
    confirmPressedAt = now;
    confirmLongFired = false;
    if (screenIsOff) {  // o aperto acorda a tela e nao dispara acao
      confirmLongFired = true;
      confirmPendingSingle = false;
      wakeFromSleep();
    }
  } else if (down && !confirmLongFired && now - confirmPressedAt >= 1000UL) {
    confirmLongFired = true;
    confirmPendingSingle = false;
    lockDisplayNow();
  } else if (!down && confirmButtonDown) {
    confirmButtonDown = false;
    if (!confirmLongFired) {
      if (confirmPendingSingle && now - confirmFirstReleaseAt <= DOUBLE_TAP_WINDOW_MS) {
        confirmPendingSingle = false;
        handleHardwareConfirm();  // segundo toque: confirma
      } else {
        confirmPendingSingle = true;  // primeiro toque: espera o possivel segundo
        confirmFirstReleaseAt = now;
      }
    }
  }
  if (confirmPendingSingle && now - confirmFirstReleaseAt > DOUBLE_TAP_WINDOW_MS) {
    confirmPendingSingle = false;
    handleHardwareAdvance();
  }

  if (pmuReady && now - lastPmuPoll >= 50UL) {
    lastPmuPoll = now;
    pmu.getIrqStatus();
    if (pmu.isPekeyShortPressIrq()) handleHardwareBack();
    if (pmu.isPekeyLongPressIrq()) {
      pmu.clearIrqStatus();
      powerOffDevice();
    }
    pmu.clearIrqStatus();
  }
}

// Animacoes e rotinas que precisam de quadros regulares (dados, Tamagotchi, Wi-Fi).
void updateScreenAnimations(unsigned long now) {
  if (wifiConnectPending) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnectPending = false;
      wifiConnectStatus = String(tr("Conectado a ")) + wifiSetupSsid;
      preferences.putString("wifi_ssid", wifiSetupSsid);
      preferences.putString("wifi_password", wifiPasswordInput);
    } else if (now - wifiConnectStartedAt > 15000UL) {
      wifiConnectPending = false;
      WiFi.disconnect();
      wifiConnectStatus = String(tr("Falha: verifique a senha"));
    }
    needsRedraw = true;
  }
  if (currentScreen == STATE_DICE && diceAnimating && now - diceAnimStart >= 900UL) {
    diceAnimating = false;
    needsRedraw = true;
  }
  if (screenIsOff) return;
  bool needsFrame = (currentScreen == STATE_DICE && diceAnimating) ||
                    currentScreen == STATE_TAMAGOTCHI ||
                    (currentScreen == STATE_WIFI_PASSWORD && wifiConnectPending);
  if (needsFrame && now - lastAnimationFrame >= 60UL) {
    lastAnimationFrame = now;
    needsRedraw = true;
  }
}

void loop() {
  ArduinoOTA.handle();
  processPhoneBleInput();
  handleTouchCST816T();
  // 'now' DEVE ser lido depois do touch: o touch grava lastActivityTime com um
  // millis() mais recente; com 'now' antigo a subtracao dava underflow
  // (unsigned) e o timeout disparava a cada toque, mandando a tela para o AOD.
  unsigned long now = millis();
  updateAirMouse(now);
  updateFitnessSensors(now);
  updateWifiAnalyzer(now);
  updateScreenAnimations(now);
  updateHardwareButtons(now);
  updateMax30102(now);
  updateWeatherIfDue();

  // Timeout de tela sem bloquear o loop
  if (!screenIsOff &&
      static_cast<long>(now - lastActivityTime) >
        static_cast<long>(screenTimeoutSeconds * 1000UL)) {
    if (aodEnabled) {
      screenIsOff = true;
      screenBeforeAod = currentScreen;
      setScreen(STATE_AOD);
      displayPanel->setBrightness(18);
      renderCurrentScreen();
    } else {
      screenIsOff = true;
      displayPanel->setBrightness(0);
    }
  }

  // Comandos via Serial
  while (Serial.available() > 0) {
    char cmd = Serial.read();
    if (serialCommandCapture) {
      if (cmd == '\r' || cmd == '\n') {
        serialCommandCapture = false;
        handleSerialTextCommand(serialCommandLine);
        serialCommandLine = "";
      } else if (serialCommandLine.length() < 48) {
        serialCommandLine += cmd;
      }
      continue;
    }
    if (cmd == '#') {
      serialCommandCapture = true;
      serialCommandLine = "";
      continue;
    }
    if (cmd == '\r' || cmd == '\n') continue;

    lastActivityTime = now;

    if (screenIsOff) {
      wakeFromSleep();
      continue;
    }

    switch (cmd) {
      case '0': setScreen(STATE_MENU); break;
      case '1': setScreen(STATE_MEDIA_PLAYER); break;
      case '2': setScreen(STATE_WIFI_ANALYZER); break;
      case '3': setScreen(STATE_WALLPAPERS); break;
      case '4': setScreen(STATE_VOICE_RECORDER); break;
      case '5': setScreen(STATE_STEP_COUNTER); break;
      case '6': setScreen(STATE_TIMER); break;
      case '7': setScreen(STATE_ALARM); break;
      case '8': setScreen(STATE_STOPWATCH); break;
      case '9': setScreen(STATE_GALLERY); break;
      case 'a': setScreen(STATE_COMPASS); break;
      case 'b': setScreen(STATE_CALCULATOR); break;
      case 'c': setScreen(STATE_SETTINGS); break;
      case 'd': setScreen(STATE_ABOUT); break;
      case 'e': setScreen(STATE_CONNECTIVITY); break;
      case 'f': setScreen(STATE_BRIGHTNESS_CTRL); break;
      case 'g': setScreen(STATE_BRIGHTNESS_CTRL); break;
      case 'h': setScreen(STATE_SOUND_CTRL); break;
      case 'i': setScreen(STATE_SCREEN_TIMEOUT); break;
      case 'j': setScreen(STATE_WEATHER); break;
      case 'k': setScreen(STATE_FLASHLIGHT); break;
      case 'l': setScreen(STATE_HTTP_CLIENT); break;
      case 'm': setScreen(STATE_HAPTIC_CTRL); break;
      case 'n': setScreen(STATE_POMODORO); break;
      case 'o': setScreen(STATE_REAL_COMPASS); break;
      case 'p': setScreen(STATE_BLE_MEDIA_CTRL); break;
      case 'q': setScreen(STATE_HEARTRATE_SPO2); break;
      case 'r': setScreen(STATE_GPS_VIEWER); break;
      case 'B': setScreen(STATE_BLEEP_MIXER); break;
      case 'G': setScreen(STATE_GPS_VIEWER); break;
      case 'I': setScreen(STATE_I2C_SCANNER); scanI2CDevices(); needsRedraw = true; break;
      case 'A': openAppCatalogScreen(STATE_APP_STORE); break;
      case 'M': openAppCatalogScreen(STATE_INSTALLED_APPS); break;
      case 's': setScreen(STATE_BLE_NOTIFICATIONS); break;
      case 't': setScreen(STATE_UNIT_CONVERTER); break;
      case 'u': setScreen(STATE_VOICE_NOTES); break;
      case 'v': setScreen(STATE_SOS_FLASHLIGHT); break;
      case 'w': setScreen(STATE_INSTRUMENT_TUNER); break;
      case 'x': setScreen(STATE_BT_SCANNER); break;
      case 'y': setScreen(STATE_RPM_TACHOMETER); break;
      case 'z': setScreen(STATE_TODO_LIST); break;
      case '{': setScreen(STATE_ENV_MONITOR); break;
      case '|': setScreen(STATE_EMF_METER); break;
      case '~': setScreen(STATE_WIFI_SNIFFER); break;
      case '!': setScreen(STATE_ASTRO_COMPASS); break;
      case '[': checkForFirmwareUpdate(); break;
      case ']': installFirmwareUpdate(); break;

      case '+':
        if (currentScreen == STATE_BRIGHTNESS_CTRL) {
          screenBrightness = min(255, screenBrightness + 25);
          applyScreenBrightness();
          needsRedraw = true;
          saveSettings();
        } else if (currentScreen == STATE_SOUND_CTRL) {
          soundLevel = min(100, soundLevel + 10);
          needsRedraw = true;
          saveSettings();
        } else if (currentScreen == STATE_SCREEN_TIMEOUT) {
          screenTimeoutSeconds = min(60, screenTimeoutSeconds + 5);
          needsRedraw = true;
          saveSettings();
        }
        break;

      case '-':
        if (currentScreen == STATE_BRIGHTNESS_CTRL) {
          screenBrightness = max(0, screenBrightness - 25);
          applyScreenBrightness();
          needsRedraw = true;
          saveSettings();
        } else if (currentScreen == STATE_SOUND_CTRL) {
          soundLevel = max(0, soundLevel - 10);
          needsRedraw = true;
          saveSettings();
        } else if (currentScreen == STATE_SCREEN_TIMEOUT) {
          screenTimeoutSeconds = max(5, screenTimeoutSeconds - 5);
          needsRedraw = true;
          saveSettings();
        }
        break;
    }
  }

  if (!screenIsOff && currentScreen == STATE_SNAKE &&
      !snakeGameOver && now - lastSnakeMove >= 280UL) {
    updateSnakeGame();
  }
  if (!screenIsOff && currentScreen == STATE_BREAKOUT &&
      breakoutRunning && now - lastBreakoutUpdate >= 32UL) {
    updateBreakout();
  }
  if (!screenIsOff && currentScreen == STATE_TASK_MANAGER &&
      now - taskSnapshotRefreshAt >= 2000UL) {
    refreshTaskSnapshot();
  }
  if (!screenIsOff &&
      (currentScreen == STATE_GPIO_MANAGER ||
       currentScreen == STATE_SERVICE_MANAGER ||
       currentScreen == STATE_BOARD_VIEWER) &&
      now - systemStatusRefreshAt >= 2000UL) {
    systemStatusRefreshAt = now;
    needsRedraw = true;
  }

  // Atualização periódica leve apenas para telas dinâmicas (sem delay)
  if (!screenIsOff &&
      (currentScreen == STATE_APP_STORE ||
       currentScreen == STATE_INSTALLED_APPS) &&
      now - appStoreAnimationUpdateAt >= 100UL &&
      millis() < appStoreAnimationUntil) {
    appStoreAnimationUpdateAt = now;
    needsRedraw = true;
  }
  if (!screenIsOff && (now - lastPeriodicUpdate >= 1000UL)) {
    lastPeriodicUpdate = now;
    if (currentScreen == STATE_GPS_VIEWER ||
        currentScreen == STATE_GPS_TRACKER ||
        currentScreen == STATE_WEATHER || workoutActive) {
      updateGpsReceiver();
      needsRedraw = true;
    }
    if (currentScreen == STATE_STOPWATCH || currentScreen == STATE_STEP_COUNTER || currentScreen == STATE_COMPASS ||
        currentScreen == STATE_WATCH_FACE ||
        currentScreen == STATE_HEARTRATE_SPO2 ||
        currentScreen == STATE_SLEEP_MONITOR ||
        currentScreen == STATE_WORKOUT ||
        currentScreen == STATE_INSTRUMENT_TUNER ||
        currentScreen == STATE_VOICE_ASSISTANT) {
      needsRedraw = true;
    }
    if (currentScreen == STATE_AIR_MOUSE) {
      needsRedraw = true;
    }
  }

  updateTamagotchi(now);

  if (screenIsOff && currentScreen == STATE_AOD &&
      (now - lastAodUpdate >= 60000UL)) {
    lastAodUpdate = now;
    renderCurrentScreen();
  }

  if (!screenIsOff && needsRedraw) {
    renderCurrentScreen();
  }
}

#if ENABLE_HARDWARE_DIAGNOSTIC
void runHardwareDiagnostic() {
  Serial.println("==================================================");
  Serial.println("[DIAG] Iniciando Modo de Diagnostico de Hardware...");
  Serial.println("==================================================");

  // 1. Verificar comunicação I2C com AXP2101 (Endereço padrão AXP2101: 0x34)
  Serial.println("[DIAG] 1. Verificando comunicacao I2C com AXP2101 (0x34)...");
  Wire.beginTransmission(0x34);
  byte errorAxp = Wire.endTransmission();
  if (errorAxp == 0) {
    Serial.println("[DIAG] [SUCESSO] AXP2101 respondeu corretamente no endereco 0x34.");
  } else {
    Serial.printf("[DIAG] [FALHA] AXP2101 nao respondeu no endereco 0x34 (Codigo de erro: %d).\n", errorAxp);
  }

  // 2. Verificar comunicação com o touch FT3168 (endereço 0x38 nesta placa)
  Serial.println("[DIAG] 2. Verificando comunicacao com FT3168 (0x38)...");
  Wire.beginTransmission(0x38);
  byte errorTouch = Wire.endTransmission();
  if (errorTouch == 0) {
    Serial.println("[DIAG] [SUCESSO] FT3168 respondeu corretamente no endereco 0x38.");
  } else {
    Serial.printf("[DIAG] [FALHA] FT3168 nao respondeu no endereco 0x38 (Codigo de erro: %d).\n", errorTouch);
  }

  // 7. Verificar inicialização do sensor QMI8658 (Endereço padrão IMU: 0x6B ou 0x6A)
  Serial.println("[DIAG] 7. Verificando inicializacion do sensor QMI8658...");
  Wire.beginTransmission(0x6B);
  byte errorImu = Wire.endTransmission();
  if (errorImu == 0) {
    Serial.println("[DIAG] [SUCESSO] QMI8658 detectado no endereco 0x6B.");
  } else {
    Wire.beginTransmission(0x6A);
    errorImu = Wire.endTransmission();
    if (errorImu == 0) {
      Serial.println("[DIAG] [SUCESSO] QMI8658 detectado no endereco alternativo 0x6A.");
    } else {
      Serial.printf("[DIAG] [FALHA] QMI8658 nao detectado nos enderecos 0x6B/0x6A (Codigo de erro: %d).\n", errorImu);
    }
  }

  // 3. Verificar inicialização do CO5300
  Serial.println("[DIAG] 3. Verificando inicializacao do CO5300...");
  bool lcdInitOk = lcd.begin();
  if (lcdInitOk) {
    Serial.println("[DIAG] [SUCESSO] Controlador CO5300 inicializado com sucesso.");
  } else {
    Serial.println("[DIAG] [FALHA] Falha ao inicializar o controlador CO5300.");
  }

  // 4. Testar envio de dados pela interface QSPI
  Serial.println("[DIAG] 4. Testando envio de dados pela interface QSPI...");
  if (lcdInitOk) {
    lcd.fillScreen(TFT_BLACK);
    bool qspiFlushOk = true;
    // Tenta efetuar o flush (envio QSPI)
    lcd.flush();
    Serial.println("[DIAG] [SUCESSO] Transmissao de dados QSPI executada com sucesso.");
  } else {
    Serial.println("[DIAG] [FALHA] Transmissao QSPI ignorada devido a falha no CO5300.");
  }

  // 5. Testar cores na tela: vermelho, verde, azul, branco e preto
  Serial.println("[DIAG] 5. Testando cores na tela AMOLED (Vermelho, Verde, Azul, Branco, Preto)...");
  if (lcdInitOk) {
    uint16_t testColors[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE, TFT_BLACK};
    const char* colorNames[] = {"Vermelho", "Verde", "Azul", "Branco", "Preto"};
    for (int i = 0; i < 5; i++) {
      lcd.fillScreen(testColors[i]);
      lcd.flush();
      Serial.printf("[DIAG]   -> Cor exibida: %s\n", colorNames[i]);
      delay(150);
    }
    Serial.println("[DIAG] [SUCESSO] Teste de cores concluido.");
  } else {
    Serial.println("[DIAG] [FALHA] Teste de cores ignorado devido a falha no display.");
  }

  // 6. Verificar configuração de brilho
  Serial.println("[DIAG] 6. Verificando configuracao de brilho...");
  Serial.printf("[DIAG]   -> Brilho atual configurado: %d / 255\n", screenBrightness);
  applyScreenBrightness();
  Serial.println("[DIAG] [SUCESSO] Configuracao de brilho aplicada com sucesso.");

  Serial.println("==================================================");
  Serial.println("[DIAG] Fim do Diagnostico de Hardware.");
  Serial.println("==================================================");
}
#endif

#define BOOT_TRACE(n) do { Serial.println("[BOOT] etapa " #n); Serial.flush(); delay(30); } while (0)

// ---------------- ANIMACAO DE INICIALIZACAO ----------------
// Roda logo apos o display e o touch, antes do LittleFS, das fontes e dos sensores.
// Usa apenas a fonte padrao GFX, que nao depende de nenhum arquivo.
uint16_t bootColor565(uint8_t r8, uint8_t g8, uint8_t b8) {
  return ((r8 >> 3) << 11) | ((g8 >> 2) << 5) | (b8 >> 3);
}

void drawBootRing(int cx, int cy, int radius, float fraction, uint16_t color) {
  const int segments = 90;
  int lit = static_cast<int>(fraction * segments);
  for (int i = 0; i < lit; ++i) {
    float a0 = -PI / 2 + i * (2 * PI / segments);
    float a1 = a0 + 2 * PI / segments;
    for (int t = -2; t <= 2; ++t) {  // anel com 5 px de espessura
      int rr = radius + t;
      lcd.drawLine(static_cast<int>(cx + cos(a0) * rr), static_cast<int>(cy + sin(a0) * rr),
                   static_cast<int>(cx + cos(a1) * rr), static_cast<int>(cy + sin(a1) * rr), color);
    }
  }
}

void playBootAnimation() {
  const uint16_t accent = 0x07FF;  // ciano
  const int cx = LCD_WIDTH / 2;
  const int cy = LCD_HEIGHT / 2;
  const float duration = 2200.0f;
  const int targetBrightness = effectiveScreenBrightness();

  displayPanel->setBrightness(0);
  unsigned long start = millis();
  while (true) {
    float t = static_cast<float>(millis() - start);
    if (t >= duration) break;

    float progress = t / duration;
    float ease = 1.0f - (1.0f - progress) * (1.0f - progress);  // desacelera no fim

    lcd.fillScreen(TFT_BLACK);
    drawBootRing(cx, cy, 96, ease, accent);

    // ponto central pulsando
    int pulse = static_cast<int>(sin(t / 110.0f) * 3.0f);
    lcd.fillCircle(cx, cy, 9 + pulse, accent);

    // titulo e subtitulo aparecem depois do anel comecar
    float textFade = (t - 900.0f) / 700.0f;
    if (textFade < 0.0f) textFade = 0.0f;
    if (textFade > 1.0f) textFade = 1.0f;
    uint8_t g = static_cast<uint8_t>(255.0f * textFade);
    uint16_t textColor = bootColor565(g, g, g);

    const char* title = "SMARTWATCH";
    lcd.setTextSize(3);
    lcd.setTextColor(textColor, TFT_BLACK);
    lcd.setCursor((LCD_WIDTH - static_cast<int>(strlen(title)) * 18) / 2, cy + 120);
    lcd.print(title);

    const char* subtitle = "Iniciando...";
    lcd.setTextSize(1);
    lcd.setCursor((LCD_WIDTH - static_cast<int>(strlen(subtitle)) * 6) / 2, cy + 152);
    lcd.print(subtitle);

    lcd.flush();

    // brilho sobe nos primeiros 400 ms
    float rise = t / 400.0f;
    if (rise > 1.0f) rise = 1.0f;
    displayPanel->setBrightness(static_cast<int>(targetBrightness * rise));
    delay(16);
  }

  // apagamento suave antes de entrar no sistema
  for (int b = targetBrightness; b > 0; b -= 12) {
    displayPanel->setBrightness(b);
    delay(12);
  }
  lcd.fillScreen(TFT_BLACK);
  lcd.flush();
  applyScreenBrightness();
}

void setup() {
  Serial.begin(115200);
  // USB CDC reconecta a cada reinicio: espera o monitor para nao perder as primeiras linhas.
  {
    unsigned long waitStart = millis();
    while (!Serial && millis() - waitStart < 3000) delay(10);
  }
  delay(500);
  BOOT_TRACE(0_serial);

  Serial.println("[POWER] Inicializacao do gerenciamento de energia.");
  // AXP2101 / PMIC rails initialization (if present on board I2C bus)
  Serial.println("[I2C] Inicializacao do barramento.");
  i2cBusReady = Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(30);  // evita travar o loop se um periferico I2C nao responder
  pinMode(PIN_BUTTON_CONFIRM, INPUT_PULLUP);
  pmuReady = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuReady) {
    pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ | XPOWERS_AXP2101_PKEY_LONG_IRQ);
    pmu.clearIrqStatus();
  }
  Serial.printf("[PMU] AXP2101 %s.\n", pmuReady ? "OK" : "indisponivel");
  delay(50);
  if (i2cBusReady) {
    Serial.println("[I2C] Barramento I2C inicializado com sucesso.");
  } else {
    Serial.println("[I2C] Falha ao inicializar o barramento I2C.");
  }

  preferences.begin("smartwatch", false);
  BOOT_TRACE(1_preferences);

  // Executa o Modo de Diagnóstico se ativado por configuração (#define ENABLE_HARDWARE_DIAGNOSTIC 0)
#if ENABLE_HARDWARE_DIAGNOSTIC
  runHardwareDiagnostic();
#endif

  randomSeed(micros());
  loadNotes();
  screenBrightness = constrain(preferences.getInt("brightness", 180), 0, 255);
  soundLevel = constrain(preferences.getInt("sound", 75), 0, 100);
  bleepMuted = preferences.getBool("sound_muted", false);
  appLanguage = preferences.getUChar("lang", LANG_PT) % LANG_COUNT;
  notificationsEnabled = preferences.getBool("notifications", true);
  notificationSoundsEnabled = preferences.getBool("notify_sound", true);
  screenTimeoutSeconds = constrain(preferences.getInt("timeout", 15), 5, 60);
  powerSavingMode = preferences.getBool("power_save", false);
  aodEnabled = preferences.getBool("aod", true);
  timezoneOffsetSeconds = constrain(
    preferences.getLong("timezone", -3L * 3600L),
    -12L * 3600L, 14L * 3600L);
  appearanceColorIndex = constrain(
    preferences.getInt("appearance_color", 0), 0, APPEARANCE_COLOR_COUNT - 1);
  watchFaceStyle = constrain(
    preferences.getInt("watch_face_style", 0), 0, WATCH_FACE_STYLE_COUNT - 1);
  wallpaperIndex = constrain(
    preferences.getInt("wallpaper", 0), 0, WALLPAPER_COUNT - 1);
  snakeBestScore = max(
    0, static_cast<int>(preferences.getInt("snake_best", 0)));
  game2048BestScore = max(
    0, static_cast<int>(preferences.getInt("2048_best", 0)));
  loadTamagotchi();
  dailyStepCount = preferences.getUInt("steps", 0);
  stepDateKey = preferences.getString("step_date", "");
  lastWorkoutSteps = preferences.getUInt("last_workout", 0);
  lastSleepRestMinutes = preferences.getUInt("sleep_rest", 0);
  lastSleepDurationMinutes = preferences.getUInt("sleep_total", 0);
  lastWorkoutDurationSeconds = preferences.getUInt("workout_time", 0);
  weatherTemperature = preferences.getFloat("weather_temp", 0.0f);
  weatherFeelsLike = preferences.getFloat("weather_feels", 0.0f);
  weatherWindSpeed = preferences.getFloat("weather_wind", 0.0f);
  weatherHumidity = preferences.getInt("weather_humidity", 0);
  weatherCode = preferences.getInt("weather_code", -1);
  weatherLastUpdateEpoch = preferences.getULong("weather_updated", 0);
  weatherHasData = weatherCode >= 0;
  weatherStatus = weatherHasData ? "Cache local" : "Sem dados de clima";
  bluetoothEnabled = preferences.getBool("bluetooth", true);
  userName = preferences.getString("username", "");
  nameInput = userName;
  editingUserName = userName.isEmpty();
  selectedFontIndex = preferences.getInt("font", 0);
  if (selectedFontIndex < 0 || selectedFontIndex >= FONT_OPTION_COUNT) {
    selectedFontIndex = 0;
  }

  BOOT_TRACE(2_settings_carregados);
  WiFi.mode(WIFI_STA);
  BOOT_TRACE(3_wifi_mode);
  String savedWifiSsid = preferences.getString("wifi_ssid", "");
  if (!savedWifiSsid.isEmpty()) {
    String savedWifiPassword = preferences.getString("wifi_password", "");
    WiFi.begin(savedWifiSsid.c_str(), savedWifiPassword.c_str());
  }

  // Se o diagnóstico já inicializou a tela e as cores, podemos apenas garantir o estado normal ou reiniciar se necessário.
  // Caso o diagnóstico esteja desativado (#define ENABLE_HARDWARE_DIAGNOSTIC 0), inicializa o display normalmente:
#if !ENABLE_HARDWARE_DIAGNOSTIC
  Serial.println("[DISPLAY] Inicializacao do CO5300.");
  if (!lcd.begin()) {
    Serial.println("[DISPLAY] ERRO: Falha ao inicializar o display CO5300.");
  } else {
    Serial.println("[DISPLAY] CO5300 inicializado com sucesso.");
  }
  Serial.println("[DISPLAY] Configuracao do brilho.");
  applyScreenBrightness();
  lcd.fillScreen(TFT_BLACK);
  lcd.flush();
#endif

  BOOT_TRACE(4_display);
  Serial.println("[TOUCH] Inicializacao do touch.");
  initTouchFT3168();
  BOOT_TRACE(5_touch);
  playBootAnimation();

  // Inicialização do Sistema de Arquivos Interno (LittleFS) para Galeria e Mídia
  // formatOnFail=false: nunca formatar automaticamente (preserva dados do usuario).
  if (!LittleFS.begin(false)) {
    Serial.println("Erro ao montar o LittleFS!");
    fontStatus = "LittleFS indisponivel";
  } else {
    littleFsReady = true;
    Serial.println("LittleFS montado com sucesso!");
    LittleFS.mkdir("/apps");
    LittleFS.mkdir("/apps/catalog");
    LittleFS.mkdir("/apps/installed");
    LittleFS.mkdir("/fonts");
    BOOT_TRACE(6a_littlefs_ok);
    loadSelectedFont();
  }
  BOOT_TRACE(6_littlefs_fonte);

  // Inicialização do barramento I2C para Sensores (IMU / Acelerômetro / Toque CST816T)
  airMouseSensorReady = false;
  BOOT_TRACE(7_imu);
  max30102Ready = initializeMax30102();
  BOOT_TRACE(8_max30102);
  gpsLine.reserve(96);
  gpsSerial.begin(9600, SERIAL_8N1, 44, 43);
  gpsServiceStarted = true;
  BOOT_TRACE(9_gps);

  // Configuração NTP inicial
  configTime(timezoneOffsetSeconds, 0, "pool.ntp.org", "time.nist.gov");
  ArduinoOTA.setHostname("smartwatch-os-v4");
  ArduinoOTA.begin();
  otaServiceStarted = true;
  BOOT_TRACE(10_ota);

  phoneBleInputQueue = xQueueCreate(12, sizeof(PhoneBleLine));
  if (!phoneBleInputQueue) {
    Serial.println("BLE celular: falha ao criar fila de recepcao.");
  }

  if (bluetoothEnabled) {
    static const BLEUUID uartServiceUuid("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
    static const BLEUUID txCharacteristicUuid("6E400003-B5A3-F393-E0A9-E50E24DCCA9E");
    static const BLEUUID rxCharacteristicUuid("6E400002-B5A3-F393-E0A9-E50E24DCCA9E");

    BOOT_TRACE(11_ble_begin);
    BTStatus bleStatus = BLE.begin("Smartwatch_OS_V4");
    BOOT_TRACE(12_ble_begin_ok);
    if (!bleStatus) {
      Serial.printf("Erro ao iniciar BLE: %s\n", bleStatus.toString());
    } else {
      BLESecurity security = BLE.getSecurity();
      security.setIOCapability(BLEIOCapability::NoInputNoOutput);
      security.setAuthenticationMode(true, false, true);
      bleServer = BLE.createServer();
      bleServer.onConnect([](BLEServer&, const BLEConnInfo&) {
        airMouseClientConnected = true;
      });
      bleServer.onDisconnect([](BLEServer&, const BLEConnInfo&, uint8_t) {
        airMouseClientConnected = false;
        airMouseEnabled = false;
        airMouseButtons = 0;
        phoneCompanionConnected = false;
        activeConsumerUsage = 0;
        consumerUsageReleaseAt = 0;
        BLE.startAdvertising();
      });
      BOOT_TRACE(13_ble_server);
      BLEService uartService = bleServer.createService(uartServiceUuid);
      phoneBleTxCharacteristic = uartService.createCharacteristic(
        txCharacteristicUuid,
        BLEProperty::Notify,
        BLEPermission::None);
      phoneBleTxCharacteristic.setValue("READY");
      phoneBleRxCharacteristic = uartService.createCharacteristic(
        rxCharacteristicUuid,
        BLEProperty::Write | BLEProperty::WriteNR,
        BLEPermission::WriteOpen);
      phoneBleRxCharacteristic.onWrite(
        [](BLECharacteristic& characteristic, const BLEConnInfo&) {
          size_t length = 0;
          const uint8_t* data = characteristic.getValue(&length);
          if (!data || !phoneBleInputQueue) return;
          for (size_t i = 0; i < length; ++i) {
            char byte = static_cast<char>(data[i]);
            if (byte == '\r') continue;
            if (byte == '\n') {
              PhoneBleLine message = {};
              message.length = static_cast<uint16_t>(phoneBlePartialLength);
              memcpy(message.data, phoneBlePartialLine, phoneBlePartialLength);
              message.data[phoneBlePartialLength] = '\0';
              if (message.length > 0 &&
                  xQueueSend(phoneBleInputQueue, &message, 0) != pdTRUE) {
                Serial.println("BLE celular: fila cheia; mensagem descartada.");
              }
              phoneBlePartialLength = 0;
            } else if (phoneBlePartialLength <
                       sizeof(phoneBlePartialLine) - 1) {
              phoneBlePartialLine[phoneBlePartialLength++] = byte;
            } else {
              phoneBlePartialLength = 0;
              Serial.println("BLE celular: linha excedeu o limite.");
            }
          }
        });
      BOOT_TRACE(14_ble_uart);
      bleHidDevice = new BLEHIDDevice(bleServer);
      BOOT_TRACE(15_ble_hid_criado);
      if (bleHidDevice) {
        bleHidDevice->manufacturer("Smartwatch OS");
        bleHidDevice->pnp(0x02, 0x303A, 0x0001, 0x0100);
        bleHidDevice->hidInfo(0x00, 0x01);
        bleHidDevice->reportMap(AIR_MOUSE_REPORT_MAP,
                                sizeof(AIR_MOUSE_REPORT_MAP));
        bleHidDevice->setBatteryLevel(100);
        airMouseInputReport = bleHidDevice->inputReport(1);
        mediaInputReport = bleHidDevice->inputReport(2);
      } else {
        Serial.println("BLE HID indisponivel: falha ao alocar o dispositivo.");
      }
      BOOT_TRACE(16_ble_hid_config);
      bleServer.start();
      BLEAdvertising advertising = BLE.getAdvertising();
      advertising.addServiceUUID(uartServiceUuid);
      advertising.addServiceUUID(BLEUUID("1812"));
      advertising.setAppearance(BLE_APPEARANCE_HID_MOUSE);
      advertising.setScanResponse(true);
      BLE.startAdvertising();
      bleServiceStarted = true;
    }
  }

  BOOT_TRACE(17_fim_setup);
  lastActivityTime = millis();
  // Sem nome cadastrado: cadastro obrigatorio (teclado). Com nome: saudacao.
  editingUserName = userName.isEmpty();
  nameStatus = "";
  nameEditReturnScreen = STATE_WELCOME;
  screenBeforeAod = STATE_WELCOME;
  currentScreen = STATE_WELCOME;
  previousScreen = STATE_WELCOME;
  needsRedraw = true;
}

// -----------------------------------------------------------------
// INTERFACE DE MENU MODERNA E PREMIUM (ESTILO SMARTWATCH 410x502)
// -----------------------------------------------------------------

void drawStatusBar() {
    // Barra superior discreta: Hora, Status de Bateria e Conexão
    lcd.fillRect(0, 0, 410, 35, TFT_BLACK);
    lcd.drawFastHLine(0, 35, 410, 0x2104);  // Linha sutil de separação

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);

    // Hora atual simulada ou via NTP
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 0)) {
      char timeStr[10];
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
      lcd.setCursor(20, 10);
      lcd.println(timeStr);
    } else {
      lcd.setCursor(20, 10);
      lcd.println("--:--");
    }

    // Indicador de Conexão Wi-Fi / BT
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setCursor(180, 10);
    lcd.println(WiFi.status() == WL_CONNECTED ? "Wi-Fi" : "Offline");

    // Bateria e Autonomia estimada
    int statusBattery = readBatteryPercent();
    lcd.setTextColor(statusBattery >= 0 && statusBattery <= 15 ? TFT_RED : TFT_GREEN, TFT_BLACK);
    lcd.setCursor(340, 10);
    if (statusBattery >= 0) {
      lcd.print(statusBattery);
      lcd.println("%");
    } else {
      lcd.println("--%");
    }
  }

  void drawIconArc(int cx, int cy, int r, float a0, float a1, uint16_t color) {
    float prevX = cx + cos(a0) * r;
    float prevY = cy + sin(a0) * r;
    for (int step = 1; step <= 12; ++step) {
      float a = a0 + (a1 - a0) * step / 12.0f;
      float nx = cx + cos(a) * r;
      float ny = cy + sin(a) * r;
      lcd.drawLine((int)prevX, (int)prevY, (int)nx, (int)ny, color);
      prevX = nx;
      prevY = ny;
    }
  }

  // Icones redesenhados. Retorna false para os indices que ainda usam o desenho antigo.
  bool drawPolishedMenuIcon(int id, int x, int y, uint16_t color) {
    switch (id) {
      case 16:  // Conectar: elos de corrente
        lcd.drawRoundRect(x - 14, y - 6, 17, 12, 6, color);
        lcd.drawRoundRect(x - 3, y - 6, 17, 12, 6, color);
        return true;
      case 17:  // Wi-Fi: arcos com ponto
        drawIconArc(x, y + 10, 8, -2.36f, -0.79f, color);
        drawIconArc(x, y + 10, 15, -2.36f, -0.79f, color);
        drawIconArc(x, y + 10, 22, -2.36f, -0.79f, color);
        lcd.fillCircle(x, y + 10, 3, color);
        return true;
      case 19:  // GPS Viewer: pino de mapa
        lcd.fillCircle(x, y - 4, 9, color);
        lcd.fillTriangle(x - 8, y, x + 8, y, x, y + 14, color);
        lcd.fillCircle(x, y - 4, 3, TFT_BLACK);
        return true;
      case 36:  // Snake: corpo em zigue-zague e comida
        lcd.fillRoundRect(x - 12, y + 4, 5, 5, 1, color);
        lcd.fillRoundRect(x - 6, y + 4, 5, 5, 1, color);
        lcd.fillRoundRect(x, y + 4, 5, 5, 1, color);
        lcd.fillRoundRect(x, y - 2, 5, 5, 1, color);
        lcd.fillRoundRect(x + 6, y - 2, 5, 5, 1, color);
        lcd.fillRoundRect(x + 6, y - 8, 5, 5, 1, color);
        lcd.fillCircle(x + 11, y + 9, 3, color);
        return true;
      case 37:  // 2048: quatro blocos
        lcd.fillRoundRect(x - 12, y - 12, 11, 11, 2, color);
        lcd.drawRoundRect(x + 1, y - 12, 11, 11, 2, color);
        lcd.drawRoundRect(x - 12, y + 1, 11, 11, 2, color);
        lcd.fillRoundRect(x + 1, y + 1, 11, 11, 2, color);
        return true;
      case 38:  // Tamagochi: ovo com olhos
        lcd.fillCircle(x, y + 2, 12, color);
        lcd.fillCircle(x, y - 3, 10, color);
        lcd.fillCircle(x - 4, y - 1, 2, TFT_BLACK);
        lcd.fillCircle(x + 4, y - 1, 2, TFT_BLACK);
        lcd.drawLine(x - 3, y + 5, x + 3, y + 5, TFT_BLACK);
        return true;
      case 39:  // Air Mouse
        lcd.drawRoundRect(x - 8, y - 12, 16, 24, 8, color);
        lcd.drawLine(x, y - 12, x, y - 2, color);
        lcd.fillCircle(x, y - 6, 2, color);
        return true;
      case 42:  // Dado
        lcd.drawRoundRect(x - 12, y - 12, 24, 24, 5, color);
        lcd.fillCircle(x - 5, y - 5, 2, color);
        lcd.fillCircle(x, y, 2, color);
        lcd.fillCircle(x + 5, y + 5, 2, color);
        return true;
      case 43:  // Breakout: tijolos, bola e raquete
        lcd.fillRect(x - 13, y - 12, 8, 4, color);
        lcd.fillRect(x - 3, y - 12, 8, 4, color);
        lcd.fillRect(x + 7, y - 12, 6, 4, color);
        lcd.fillCircle(x + 2, y + 2, 3, color);
        lcd.fillRoundRect(x - 12, y + 10, 24, 3, 1, color);
        return true;
      case 44:  // Senhas: chave
        lcd.drawCircle(x - 6, y, 6, color);
        lcd.fillRect(x, y - 2, 14, 4, color);
        lcd.fillRect(x + 9, y + 2, 3, 6, color);
        lcd.fillRect(x + 4, y + 2, 3, 4, color);
        return true;
      default:
        return false;
    }
  }

  void drawMenuIcon(int appIndex, int centerX, int centerY, uint16_t color) {
    if (drawPolishedMenuIcon(appIndex, centerX, centerY, color)) return;
    int x = centerX;
    int y = centerY;
    switch (appIndex) {
      case 0:
        lcd.drawLine(x - 10, y - 10, x - 10, y + 10, color);
        lcd.drawLine(x - 4, y - 10, x - 4, y + 10, color);
        lcd.drawLine(x + 2, y - 10, x + 12, y - 4, color);
        lcd.drawLine(x + 12, y - 4, x + 2, y + 2, color);
        lcd.drawLine(x + 2, y + 2, x + 12, y + 8, color);
        lcd.drawLine(x + 12, y + 8, x + 2, y + 14, color);
        break;
      case 1:
        lcd.drawRoundRect(x - 12, y - 10, 24, 20, 3, color);
        lcd.drawCircle(x + 6, y - 5, 2, color);
        lcd.drawLine(x - 9, y + 7, x - 2, y, color);
        lcd.drawLine(x - 2, y, x + 2, y + 4, color);
        lcd.drawLine(x + 2, y + 4, x + 6, y - 1, color);
        lcd.drawLine(x + 6, y - 1, x + 10, y + 7, color);
        break;
      case 2:
        lcd.drawCircle(x - 5, y, 6, color);
        lcd.drawCircle(x + 2, y - 4, 8, color);
        lcd.drawCircle(x + 9, y, 5, color);
        lcd.drawFastHLine(x - 10, y + 6, 20, color);
        break;
      case 3:
        lcd.drawCircle(x - 5, y - 5, 6, color);
        lcd.drawCircle(x + 5, y - 5, 6, color);
        lcd.drawLine(x - 10, y - 3, x, y + 11, color);
        lcd.drawLine(x + 10, y - 3, x, y + 11, color);
        break;
      case 4:
        lcd.fillRoundRect(x - 10, y - 9, 8, 15, 3, color);
        lcd.fillCircle(x - 6, y - 11, 3, color);
        lcd.fillRoundRect(x + 3, y - 2, 8, 15, 3, color);
        lcd.fillCircle(x + 7, y - 4, 3, color);
        break;
      case 5:
        lcd.drawCircle(x, y, 10, color);
        lcd.drawLine(x, y, x, y - 7, color);
        lcd.drawLine(x, y, x + 6, y + 3, color);
        lcd.drawLine(x - 8, y - 11, x - 12, y - 15, color);
        lcd.drawLine(x + 8, y - 11, x + 12, y - 15, color);
        break;
      case 6:
        lcd.drawCircle(x, y + 1, 10, color);
        lcd.drawFastHLine(x - 4, y - 13, 8, color);
        lcd.drawFastVLine(x, y - 15, 4, color);
        lcd.drawLine(x, y + 1, x + 6, y - 5, color);
        lcd.drawLine(x, y + 1, x, y + 7, color);
        break;
      case 7:
        lcd.drawCircle(x, y, 7, color);
        lcd.drawCircle(x, y, 2, color);
        lcd.drawFastHLine(x - 12, y, 5, color);
        lcd.drawFastHLine(x + 8, y, 5, color);
        lcd.drawFastVLine(x, y - 12, 5, color);
        lcd.drawFastVLine(x, y + 8, 5, color);
        lcd.drawLine(x - 9, y - 9, x - 6, y - 6, color);
        lcd.drawLine(x + 9, y - 9, x + 6, y - 6, color);
        lcd.drawLine(x - 9, y + 9, x - 6, y + 6, color);
        lcd.drawLine(x + 9, y + 9, x + 6, y + 6, color);
        break;
      case 8:
        lcd.drawCircle(x, y, 11, color);
        lcd.fillCircle(x, y - 6, 2, color);
        lcd.drawFastVLine(x, y - 2, 10, color);
        break;
      case 9:
        lcd.drawCircle(x, y + 1, 10, color);
        lcd.drawFastHLine(x - 4, y - 13, 8, color);
        lcd.drawFastVLine(x, y - 15, 4, color);
        lcd.drawLine(x, y + 1, x - 5, y - 4, color);
        lcd.drawLine(x, y + 1, x + 6, y + 1, color);
        break;
      case 10:
        lcd.drawCircle(x, y + 2, 9, color);
        lcd.drawLine(x, y - 7, x - 2, y - 13, color);
        lcd.drawLine(x - 2, y - 13, x + 5, y - 10, color);
        lcd.drawLine(x + 5, y - 10, x + 1, y - 6, color);
        break;
      case 11:
        lcd.drawRoundRect(x - 10, y - 14, 20, 28, 3, color);
        lcd.drawFastHLine(x - 7, y - 7, 14, color);
        for (int row = 0; row < 2; ++row) {
          for (int col = 0; col < 3; ++col) {
            lcd.fillCircle(x - 5 + col * 5, y + row * 7, 1, color);
          }
        }
        break;
      case 12:
        lcd.drawRoundRect(x - 5, y - 13, 10, 17, 5, color);
        lcd.drawLine(x - 10, y - 2, x - 10, y + 2, color);
        lcd.drawLine(x + 10, y - 2, x + 10, y + 2, color);
        lcd.drawFastHLine(x - 10, y + 1, 20, color);
        lcd.drawFastVLine(x, y + 4, 7, color);
        lcd.drawFastHLine(x - 5, y + 11, 10, color);
        break;
      case 13:
        lcd.drawCircle(x, y, 11, color);
        lcd.drawLine(x, y - 9, x + 5, y + 5, color);
        lcd.drawLine(x + 5, y + 5, x - 5, y + 2, color);
        lcd.drawLine(x - 5, y + 2, x, y - 9, color);
        break;
      case 14:
        lcd.drawRoundRect(x - 5, y - 11, 10, 20, 2, color);
        lcd.drawFastHLine(x - 4, y - 5, 8, color);
        lcd.drawFastHLine(x - 4, y + 5, 8, color);
        lcd.drawFastHLine(x - 7, y + 12, 14, color);
        break;
      case 15:
        lcd.drawCircle(x - 6, y, 7, color);
        lcd.drawCircle(x + 6, y, 7, color);
        lcd.drawFastHLine(x - 2, y - 2, 4, color);
        lcd.drawFastHLine(x - 2, y + 2, 4, color);
        break;
      case 16:
        lcd.drawFastVLine(x - 8, y + 4, 6, color);
        lcd.drawFastVLine(x - 3, y, 10, color);
        lcd.drawFastVLine(x + 3, y - 5, 15, color);
        lcd.drawFastVLine(x + 8, y - 10, 20, color);
        break;
      case 17:
        for (int row = 0; row < 3; ++row) {
          int lineY = y - 9 + row * 8;
          lcd.drawRect(x - 12, lineY, 5, 5, color);
          lcd.drawFastHLine(x - 4, lineY + 2, 16, color);
        }
        lcd.drawLine(x - 11, y - 7, x - 9, y - 5, color);
        lcd.drawLine(x - 9, y - 5, x - 6, y - 10, color);
        break;
      case 18:
        lcd.drawFastVLine(x + 5, y - 12, 21, color);
        lcd.drawFastHLine(x + 1, y - 12, 8, color);
        lcd.fillCircle(x - 2, y + 9, 4, color);
        lcd.drawLine(x - 2, y + 9, x + 5, y + 5, color);
        break;
      case 19:
        lcd.drawCircle(x, y - 4, 8, color);
        lcd.drawCircle(x, y - 4, 3, color);
        lcd.drawLine(x - 7, y + 1, x, y + 12, color);
        lcd.drawLine(x + 7, y + 1, x, y + 12, color);
        break;
      case 20:
        lcd.drawRect(x - 8, y - 8, 16, 16, color);
        for (int pin = -6; pin <= 6; pin += 4) {
          lcd.drawFastVLine(x + pin, y - 12, 4, color);
          lcd.drawFastVLine(x + pin, y + 8, 4, color);
          lcd.drawFastHLine(x - 12, y + pin, 4, color);
          lcd.drawFastHLine(x + 8, y + pin, 4, color);
        }
        break;
      case 21:
        lcd.drawLine(x - 8, y - 11, x - 8, y + 4, color);
        lcd.drawLine(x + 8, y - 11, x + 8, y + 4, color);
        lcd.drawLine(x - 8, y + 4, x, y + 12, color);
        lcd.drawLine(x + 8, y + 4, x, y + 12, color);
        lcd.drawFastHLine(x - 8, y - 11, 5, color);
        lcd.drawFastHLine(x + 3, y - 11, 5, color);
        break;
      case 22:
        lcd.drawFastVLine(x, y - 13, 26, color);
        lcd.drawLine(x, y - 13, x + 9, y - 5, color);
        lcd.drawLine(x + 9, y - 5, x, y + 1, color);
        lcd.drawLine(x, y + 1, x + 9, y + 8, color);
        lcd.drawLine(x + 9, y + 8, x, y + 13, color);
        lcd.drawLine(x - 7, y - 7, x + 7, y + 8, color);
        lcd.drawLine(x - 7, y + 7, x + 7, y - 8, color);
        break;
      case 23:
        lcd.drawLine(x - 12, y + 7, x - 9, y - 2, color);
        lcd.drawLine(x - 9, y - 2, x - 3, y - 9, color);
        lcd.drawLine(x - 3, y - 9, x + 4, y - 9, color);
        lcd.drawLine(x + 4, y - 9, x + 10, y - 2, color);
        lcd.drawLine(x + 10, y - 2, x + 12, y + 7, color);
        lcd.drawFastHLine(x - 12, y + 7, 24, color);
        lcd.drawLine(x, y + 5, x + 6, y - 5, color);
        lcd.fillCircle(x, y + 5, 2, color);
        break;
      case 24:
        lcd.drawRoundRect(x - 5, y - 12, 10, 20, 5, color);
        lcd.fillCircle(x, y + 8, 5, color);
        lcd.drawFastVLine(x, y - 7, 14, color);
        break;
      case 25:
        lcd.drawLine(x - 11, y + 5, x, y - 8, color);
        lcd.drawLine(x, y - 8, x + 11, y + 5, color);
        lcd.drawFastHLine(x - 11, y + 5, 22, color);
        lcd.drawLine(x - 7, y + 10, x + 7, y + 10, color);
        lcd.drawLine(x - 4, y + 14, x + 4, y + 14, color);
        lcd.fillCircle(x, y - 2, 2, color);
        break;
      case 26:
        lcd.drawCircle(x, y, 9, color);
        lcd.drawLine(x - 12, y, x + 12, y, color);
        lcd.drawLine(x, y - 12, x, y + 12, color);
        lcd.drawLine(x - 8, y - 8, x + 8, y + 8, color);
        lcd.drawLine(x + 8, y - 8, x - 8, y + 8, color);
        break;
      case 27:
        lcd.drawRoundRect(x - 10, y - 7, 20, 19, 3, color);
        lcd.drawLine(x - 6, y - 7, x - 3, y - 12, color);
        lcd.drawLine(x + 6, y - 7, x + 3, y - 12, color);
        lcd.drawFastHLine(x - 6, y - 12, 12, color);
        break;
      case 28:
        lcd.drawRoundRect(x - 12, y - 8, 24, 17, 3, color);
        lcd.drawFastHLine(x - 9, y - 11, 9, color);
        lcd.drawLine(x - 6, y, x - 2, y + 4, color);
        lcd.drawLine(x - 2, y + 4, x + 7, y - 5, color);
        break;
      case 29:
        lcd.drawRoundRect(x - 11, y - 10, 22, 20, 3, color);
        lcd.drawLine(x - 7, y + 6, x - 1, y, color);
        lcd.drawLine(x - 1, y, x + 4, y + 3, color);
        lcd.drawLine(x + 4, y + 3, x + 8, y - 6, color);
        lcd.fillCircle(x - 7, y + 6, 2, color);
        lcd.fillCircle(x + 8, y - 6, 2, color);
        break;
      case 30:
        for (int i = 0; i < 5; ++i) {
          int height = (i % 2 == 0) ? 8 : 16;
          lcd.drawFastVLine(x - 10 + i * 5, y - height / 2, height, color);
        }
        break;
      case 31:
        lcd.drawFastHLine(x - 12, y + 9, 24, color);
        for (int tick = 0; tick < 6; ++tick) {
          int tickHeight = (tick % 2 == 0) ? 10 : 6;
          lcd.drawFastVLine(x - 11 + tick * 4, y + 9 - tickHeight,
                            tickHeight, color);
        }
        break;
      case 32:
        lcd.drawRoundRect(x - 12, y - 9, 24, 18, 3, color);
        lcd.drawFastHLine(x - 7, y, 14, color);
        lcd.drawFastVLine(x, y - 6, 12, color);
        break;
      case 33:
        lcd.drawFastVLine(x - 5, y - 10, 22, color);
        lcd.drawFastHLine(x - 5, y - 10, 9, color);
        lcd.fillCircle(x - 11, y + 8, 3, color);
        lcd.drawLine(x - 11, y + 8, x - 5, y + 4, color);
        lcd.drawLine(x + 5, y - 12, x + 11, y - 6, color);
        lcd.drawLine(x + 11, y - 6, x + 5, y, color);
        lcd.drawLine(x + 5, y, x + 11, y + 6, color);
        lcd.drawLine(x + 11, y + 6, x + 5, y + 12, color);
        break;
      case 34:
        lcd.drawCircle(x, y, 4, color);
        lcd.drawCircle(x, y, 9, color);
        lcd.drawCircle(x, y, 14, color);
        break;
      case 35:
        lcd.drawRoundRect(x - 5, y - 5, 10, 10, 2, color);
        lcd.drawLine(x - 5, y - 5, x - 12, y - 12, color);
        lcd.drawLine(x + 5, y - 5, x + 12, y - 12, color);
        lcd.drawLine(x - 5, y + 5, x - 12, y + 12, color);
        lcd.drawLine(x + 5, y + 5, x + 12, y + 12, color);
        lcd.drawFastHLine(x - 12, y - 13, 8, color);
        lcd.drawFastHLine(x + 4, y - 13, 8, color);
        lcd.drawFastHLine(x - 12, y + 13, 8, color);
        lcd.drawFastHLine(x + 4, y + 13, 8, color);
        break;
      case 36:
        lcd.fillRoundRect(x - 10, y - 9, 7, 7, 2, color);
        lcd.fillRoundRect(x - 2, y - 1, 7, 7, 2, color);
        lcd.fillRoundRect(x + 5, y - 9, 7, 7, 2, color);
        lcd.fillCircle(x - 7, y + 9, 3, color);
        break;
      case 37:
        lcd.drawRect(x - 12, y - 12, 24, 24, color);
        lcd.drawFastVLine(x, y - 12, 24, color);
        lcd.drawFastHLine(x - 12, y, 24, color);
        lcd.fillRect(x - 10, y - 10, 7, 7, color);
        lcd.fillRect(x + 3, y + 3, 7, 7, color);
        break;
      case 38:
        lcd.drawCircle(x, y, 11, color);
        lcd.drawLine(x - 7, y - 7, x - 11, y - 13, color);
        lcd.drawLine(x - 11, y - 13, x - 2, y - 10, color);
        lcd.drawLine(x + 7, y - 7, x + 11, y - 13, color);
        lcd.drawLine(x + 11, y - 13, x + 2, y - 10, color);
        lcd.fillCircle(x - 4, y - 2, 1, color);
        lcd.fillCircle(x + 4, y - 2, 1, color);
        lcd.drawFastHLine(x - 3, y + 5, 6, color);
        break;
      case 39:
        lcd.drawRoundRect(x - 8, y - 13, 16, 26, 7, color);
        lcd.drawFastVLine(x, y - 12, 9, color);
        lcd.drawFastVLine(x - 2, y + 1, 4, color);
        lcd.drawFastVLine(x + 2, y + 1, 4, color);
        break;
      case 40:
        lcd.drawRoundRect(x - 11, y - 12, 22, 24, 4, color);
        lcd.drawFastHLine(x - 10, y - 5, 20, color);
        lcd.drawFastVLine(x - 4, y - 1, 4, color);
        lcd.drawFastVLine(x + 3, y - 1, 4, color);
        break;
      case 41:
        lcd.drawRoundRect(x - 12, y - 10, 24, 20, 5, color);
        lcd.drawFastHLine(x - 7, y - 4, 14, color);
        lcd.drawFastHLine(x - 7, y, 10, color);
        lcd.drawFastHLine(x - 7, y + 4, 6, color);
        break;
      case 42:
        lcd.drawCircle(x, y, 11, color);
        lcd.fillCircle(x - 4, y - 4, 2, color);
        lcd.fillCircle(x + 4, y + 4, 2, color);
        break;
      case 43:
        lcd.drawRoundRect(x - 12, y - 10, 24, 20, 4, color);
        lcd.drawFastHLine(x - 9, y - 4, 18, color);
        lcd.drawFastHLine(x - 9, y, 18, color);
        lcd.fillCircle(x, y + 6, 2, color);
        break;
      case 44:
        lcd.drawRoundRect(x - 10, y - 12, 20, 24, 4, color);
        lcd.drawFastHLine(x - 6, y - 5, 12, color);
        lcd.drawFastHLine(x - 6, y, 12, color);
        lcd.drawFastHLine(x - 6, y + 5, 8, color);
        break;
      case 45:
        lcd.drawLine(x - 8, y - 8, x + 2, y - 8, color);
        lcd.drawLine(x + 2, y - 8, x + 2, y + 8, color);
        lcd.drawLine(x + 2, y + 8, x + 8, y + 8, color);
        lcd.fillCircle(x - 9, y - 8, 2, color);
        lcd.fillCircle(x + 9, y + 8, 2, color);
        break;
      case 46:
        lcd.drawFastHLine(x - 8, y - 7, 16, color);
        lcd.drawFastHLine(x - 8, y, 12, color);
        lcd.drawFastHLine(x - 8, y + 7, 16, color);
        lcd.fillCircle(x - 11, y - 7, 2, color);
        lcd.fillCircle(x - 11, y, 2, color);
        lcd.fillCircle(x - 11, y + 7, 2, color);
        break;
      case 47:
        lcd.drawCircle(x, y, 5, color);
        lcd.fillCircle(x, y, 2, color);
        lcd.drawFastHLine(x - 11, y, 4, color);
        lcd.drawFastHLine(x + 7, y, 4, color);
        lcd.drawFastVLine(x, y - 11, 4, color);
        lcd.drawFastVLine(x, y + 7, 4, color);
        break;
      case 48:
        lcd.drawRoundRect(x - 7, y - 7, 14, 14, 2, color);
        lcd.drawFastHLine(x - 11, y - 4, 4, color);
        lcd.drawFastHLine(x - 11, y + 4, 4, color);
        lcd.drawFastHLine(x + 7, y - 4, 4, color);
        lcd.drawFastHLine(x + 7, y + 4, 4, color);
        lcd.drawFastVLine(x - 4, y - 11, 4, color);
        lcd.drawFastVLine(x + 4, y - 11, 4, color);
        lcd.drawFastVLine(x - 4, y + 7, 4, color);
        lcd.drawFastVLine(x + 4, y + 7, 4, color);
        break;
      default:
        lcd.drawCircle(x, y, 10, color);
        lcd.drawFastHLine(x - 5, y, 10, color);
        lcd.drawFastVLine(x, y - 5, 10, color);
        break;
    }
  }

  void drawPageTabIcon(int page, int centerX, int centerY, uint16_t color) {
    int x = centerX;
    int y = centerY;
    if (page == 0) {
      lcd.drawLine(x - 6, y, x, y - 5, color);
      lcd.drawLine(x, y - 5, x + 6, y, color);
      lcd.drawRect(x - 4, y, 8, 6, color);
    } else if (page == 1) {
      lcd.drawLine(x - 5, y + 5, x + 4, y - 4, color);
      lcd.drawCircle(x + 5, y - 5, 3, color);
      lcd.drawCircle(x - 6, y + 6, 2, color);
    } else if (page == 2) {
      lcd.drawLine(x - 6, y, x - 3, y, color);
      lcd.drawLine(x - 3, y, x - 1, y - 4, color);
      lcd.drawLine(x - 1, y - 4, x + 2, y + 4, color);
      lcd.drawLine(x + 2, y + 4, x + 4, y, color);
      lcd.drawLine(x + 4, y, x + 6, y, color);
    } else if (page == 3) {
      lcd.drawRoundRect(x - 5, y - 2, 10, 8, 2, color);
      lcd.drawLine(x - 3, y - 2, x - 2, y - 5, color);
      lcd.drawLine(x + 3, y - 2, x + 2, y - 5, color);
      lcd.drawFastHLine(x - 2, y - 5, 4, color);
    } else if (page == 4) {
      lcd.drawRoundRect(x - 7, y - 5, 14, 10, 3, color);
      lcd.drawFastHLine(x - 4, y, 3, color);
      lcd.drawFastVLine(x - 2, y - 2, 5, color);
      lcd.fillCircle(x + 3, y - 1, 1, color);
      lcd.fillCircle(x + 5, y + 2, 1, color);
    } else if (page == 5) {
      lcd.drawRoundRect(x - 5, y - 8, 10, 16, 5, color);
      lcd.drawFastVLine(x, y - 7, 6, color);
    } else if (page == 6) {
      lcd.drawRoundRect(x - 6, y - 6, 12, 12, 3, color);
      lcd.drawFastHLine(x - 4, y - 2, 8, color);
      lcd.drawFastVLine(x - 2, y + 1, 3, color);
      lcd.drawFastVLine(x + 2, y + 1, 3, color);
    } else if (page == 7) {
      lcd.drawRoundRect(x - 6, y - 6, 12, 12, 3, color);
      lcd.fillCircle(x - 2, y - 2, 1, color);
      lcd.fillCircle(x + 2, y + 2, 1, color);
    } else {
      lcd.drawRoundRect(x - 6, y - 6, 12, 12, 2, color);
      lcd.drawFastHLine(x - 9, y - 3, 3, color);
      lcd.drawFastHLine(x - 9, y + 3, 3, color);
      lcd.drawFastHLine(x + 6, y - 3, 3, color);
      lcd.drawFastHLine(x + 6, y + 3, 3, color);
      lcd.drawFastVLine(x - 3, y - 9, 3, color);
      lcd.drawFastVLine(x + 3, y - 9, 3, color);
      lcd.drawFastVLine(x - 3, y + 6, 3, color);
      lcd.drawFastVLine(x + 3, y + 6, 3, color);
    }
  }

  void drawMenu() {
    lcd.fillScreen(TFT_BLACK);
    drawWallpaperBackdrop();
    drawStatusBar();

    int titleOffset = 0;
    if (millis() < menuPageAnimationUntil) {
      titleOffset = menuPageAnimationDirection * 18;
    }
    drawTypography(2, TFT_WHITE, TFT_BLACK, 30 + titleOffset, 55,
                   menuPage == 0 ? tr("Essenciais") :
                   menuPage == 1 ? tr("Ferramentas") :
                   menuPage == 2 ? tr("Sensores e Audio") :
                   menuPage == 3 ? tr("Loja de Aplicativos") :
                   menuPage == 4 ? tr("Jogos") :
                   menuPage == 5 ? tr("Air Mouse") :
                   menuPage == 6 ? tr("Celular") :
                   menuPage == 7 ? tr("Extras") :
                   menuPage == 8 ? tr("Sistema") : tr("Saude e Voz"));

    static const char* const labels[52] = {
      "Midia", "Galeria", "Clima",
      "Saude", "Passos", "Alarme",
      "Timer", "Ajustes", "Sobre",
      "Cron.", "Pomodoro", "Calcular",
      "Gravador", "Bussola", "Lanterna",
      "Conectar", "Wi-Fi", "Tarefas",
      "Bleep Mix", "GPS Viewer", "I2C Scan",
      "Afinador", "BT Scan", "RPM",
      "Ambiente", "Wi-Fi RF", "Bussola",
      "App Store", "Instalados", "Satelites",
      "Notas", "Unidades", "SOS",
      "Midia BLE", "EMF", "GPS",
      "Snake", "2048", "Tamagochi", "Air Mouse",
      "Agenda", "Notificacoes",
      "Dado", "Breakout", "Senhas",
      "GPIO", "Tarefas", "Servicos", "Placa",
      "Sono", "Treino", "Assistente"
    };
    static const uint16_t colors[52] = {
      0x015F, 0x211F, 0x04E0,
      0xF8A4, 0x7F1F, 0xFD20,
      0x051F, 0x7BEF, 0xA155,
      0x5ADF, 0xF81F, 0x041F,
      0xFDE0, 0x051F, 0xFFE0,
      0x07FF, 0x04E0, 0xF81F,
      0xF81F, 0x07E0, 0x07FF,
      0xFFE0, 0x001F, 0xFD20,
      0x04E0, 0x015F, 0x051F,
      0x07FF, 0x7BEF, 0x07E0,
      0xF81F, 0xFD20, 0xF800,
      0x015F, 0x7BEF, 0x04E0,
      0x07E0, 0xFDA0, 0xF81F, 0x07FF,
      0x051F, 0x07FF,
      0xFDA0, 0xF800, 0x07E0,
      0x07FF, 0xFD20, 0x07E0, 0xA155,
      0x051F, 0x07E0, 0xF81F
    };

    int itemCount = menuPage == 4 ? 3 :
                    menuPage == 5 ? 1 :
                    menuPage == 6 ? 2 :
                    menuPage == 7 ? 3 :
                    menuPage == 9 ? 3 :
                    menuPage == 8 ? 4 : 9;
    for (int i = 0; i < itemCount; i++) {
      int item = menuPage == 5 ? 39 :
                 menuPage == 6 ? 40 + i :
                 menuPage == 7 ? 42 + i :
                 menuPage == 9 ? 49 + i :
                 menuPage == 8 ? 45 + i : menuPage * 9 + i;
      int col = menuPage == 5 ? 1 :
                menuPage == 6 || menuPage == 7 || menuPage == 9 ? i :
                menuPage == 8 ? i % 2 : i % 3;
      int row = menuPage == 8 ? i / 2 : menuPage >= 4 ? 1 : i / 3;
      int x = menuPage == 8 ? 82 + col * 134 : 20 + col * 128;
      int y = 100 + row * 112;

      uint16_t baseColor = colors[item];
      int selectionTile = menuPage == 5 ? 1 : i;
      bool selected = (menuSelectedTile == selectionTile &&
                       millis() < menuSelectionUntil);
      focusAdd(x, y, 112, 96);
      lcd.fillRoundRect(x, y, 112, 96, 22, selected ? 0x2104 : 0x1082);
      lcd.drawRoundRect(x, y, 112, 96, 22, selected ? appearanceAccentColor() : baseColor);
      int iconRadius = 23 + ((millis() / 180) % 2);
      lcd.fillCircle(x + 56, y + 38, selected ? iconRadius : 23, baseColor);
      if (selected) {
        lcd.drawCircle(x + 56, y + 38, iconRadius + 5, appearanceAccentColor());
      }

      drawMenuIcon(item, x + 56, y + 38, TFT_WHITE);

      lcd.setTextColor(selected ? appearanceAccentColor() : TFT_WHITE, 0x1082);
      lcd.setTextSize(1);
      const char* itemLabel = tr(labels[item]);
      lcd.setCursor(x + 56 - (strlen(itemLabel) * 3), y + 76);
      lcd.print(itemLabel);
    }

    lcd.drawRoundRect(125, 451, 250, 32, 16, 0x2104);
    for (int page = 0; page < MENU_PAGE_COUNT; ++page) {
      int tabX = 130 + page * 24;
      bool active = menuPage == page;
      if (active) {
        lcd.fillRoundRect(tabX, 454, 23, 26, 7, 0x2104);
        lcd.drawRoundRect(tabX, 454, 23, 26, 7, appearanceAccentColor());
      }
      drawPageTabIcon(page, tabX + 11, 467,
                      active ? appearanceAccentColor() : 0x7BEF);
    }

    lcd.setTextColor(0x7BEF, TFT_BLACK);
    lcd.setCursor(18, 482);
    lcd.print("<");
    lcd.setCursor(382, 482);
    lcd.print(">");
  }

  void drawMediaPlayer() {
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 50);
    lcd.println("Media (LittleFS)");
    lcd.drawRect(50, 120, 310, 200, TFT_WHITE);
    lcd.setCursor(70, 210);
    lcd.setTextSize(1);
    lcd.println("[ Reproduzindo arquivos do LittleFS ]");
  }

  // Varredura Wi-Fi assincrona: o desenho apenas mostra o ultimo resultado.
  struct WifiAnalyzerEntry {
    String ssid;
    int rssi;
    bool open;
  };
  WifiAnalyzerEntry wifiAnalyzerList[8];
  int wifiAnalyzerCount = 0;
  bool wifiAnalyzerScanning = false;
  bool wifiAnalyzerHasResult = false;
  unsigned long wifiAnalyzerLastScan = 0;

  void updateWifiAnalyzer(unsigned long now) {
    if (currentScreen != STATE_WIFI_ANALYZER) return;

    if (wifiAnalyzerScanning) {
      int found = WiFi.scanComplete();
      if (found == WIFI_SCAN_RUNNING) return;
      wifiAnalyzerScanning = false;
      wifiAnalyzerHasResult = true;
      wifiAnalyzerLastScan = now;
      wifiAnalyzerCount = found > 0 ? min(found, 8) : 0;
      for (int i = 0; i < wifiAnalyzerCount; ++i) {
        wifiAnalyzerList[i].ssid = WiFi.SSID(i);
        wifiAnalyzerList[i].rssi = WiFi.RSSI(i);
        wifiAnalyzerList[i].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
      }
      WiFi.scanDelete();
      needsRedraw = true;
      return;
    }

    if (wifiAnalyzerLastScan == 0 || now - wifiAnalyzerLastScan > 10000UL) {
      // Nao desconecta a rede atual: so garante o modo estacao.
      if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
      if (WiFi.scanNetworks(true) != WIFI_SCAN_FAILED) {
        wifiAnalyzerScanning = true;
      } else {
        wifiAnalyzerLastScan = now;
        wifiAnalyzerHasResult = true;
        wifiAnalyzerCount = 0;
        needsRedraw = true;
      }
    }
  }

  void drawWifiAnalyzer() {
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 50);
    lcd.println("WiFi Analyzer");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 120);
    lcd.println(tr(wifiAnalyzerScanning ? "Escaneando redes proximas..."
                                        : "Redes proximas (atualiza a cada 10 s)"));

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(40, 138);
    if (WiFi.status() == WL_CONNECTED) {
      lcd.print("Conectado: ");
      lcd.print(WiFi.SSID());
    } else if (!wifiConnectStatus.isEmpty()) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.print(wifiConnectStatus);
    } else {
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.print(tr("Toque numa rede para conectar"));
    }

    int yPos = 160;
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    if (!wifiAnalyzerHasResult) {
      lcd.setCursor(40, yPos);
      lcd.println(tr("Aguardando primeira varredura..."));
    } else if (wifiAnalyzerCount == 0) {
      lcd.setCursor(40, yPos);
      lcd.println(tr("Nenhuma rede encontrada."));
    } else {
      for (int i = 0; i < wifiAnalyzerCount; ++i) {
        focusAdd(36, yPos - 4, 368, 22);
        lcd.setCursor(40, yPos);
        lcd.print(i + 1);
        lcd.print(": ");
        lcd.print(wifiAnalyzerList[i].ssid);
        lcd.print(" (");
        lcd.print(wifiAnalyzerList[i].rssi);
        lcd.print("dBm)");
        if (!wifiAnalyzerList[i].open) lcd.print(" *");
        yPos += 25;
      }
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(134, 463);
    lcd.print(tr("Toque abaixo para voltar"));
  }

  void handleWifiAnalyzerTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
      return;
    }
    if (touchX < 30 || touchX > 400) return;
    for (int i = 0; i < wifiAnalyzerCount; ++i) {
      int rowY = 160 + i * 25;
      if (touchY >= rowY - 4 && touchY <= rowY + 18) {
        wifiSetupSsid = wifiAnalyzerList[i].ssid;
        wifiConnectStatus = "";
        // Preenche a senha salva apenas se for a mesma rede.
        bool sameAsSaved = wifiSetupSsid == preferences.getString("wifi_ssid", "");
        wifiPasswordInput = sameAsSaved ? preferences.getString("wifi_password", "") : "";
        wifiKeyboardPage = 0;
        wifiKeyboardUpper = false;
        setScreen(STATE_WIFI_PASSWORD);
        if (wifiAnalyzerList[i].open) {
          wifiPasswordInput = "";
          connectWifiFromPassword();
        }
        needsRedraw = true;
        return;
      }
    }
  }

  const char* const WIFI_KB_LETTERS[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
  const char* const WIFI_KB_SYMBOLS[4] = {"!@#$%^&*()", "-_=+[]{};:", ".,?/\\|<>'\"", "~`^"};
  const int WIFI_KB_TOP = 108;
  const int WIFI_KB_ROW_STEP = 42;
  const int WIFI_KB_KEY_W = 35;
  const int WIFI_KB_KEY_STEP = 39;
  const int WIFI_KB_BOTTOM = 276;

  const char* wifiKbRow(int row) {
    return wifiKeyboardPage == 0 ? WIFI_KB_LETTERS[row] : WIFI_KB_SYMBOLS[row];
  }

  int wifiKbRowX0(int keyCount) {
    return (LCD_WIDTH - (keyCount * WIFI_KB_KEY_W + (keyCount - 1) * 4)) / 2;
  }

  // Tecla sob o toque: letra/simbolo ou um dos codigos SYM, SHIFT, SPACE, DEL, OK.
  String wifiKeyAt(uint16_t x, uint16_t y) {
    if (y >= WIFI_KB_BOTTOM && y <= WIFI_KB_BOTTOM + 36) {
      if (x >= 12 && x <= 71) return "SYM";
      if (x >= 76 && x <= 125) return "SHIFT";
      if (x >= 130 && x <= 259) return "SPACE";
      if (x >= 264 && x <= 323) return "DEL";
      if (x >= 328 && x <= 397) return "OK";
      return "";
    }
    if (y < WIFI_KB_TOP) return "";
    int row = (y - WIFI_KB_TOP) / WIFI_KB_ROW_STEP;
    if (row < 0 || row > 3 || (y - WIFI_KB_TOP) % WIFI_KB_ROW_STEP > 36) return "";
    const char* keys = wifiKbRow(row);
    int n = strlen(keys);
    int x0 = wifiKbRowX0(n);
    if (x < x0) return "";
    int col = (x - x0) / WIFI_KB_KEY_STEP;
    if (col >= n || (x - x0) % WIFI_KB_KEY_STEP > WIFI_KB_KEY_W - 1) return "";
    char c = keys[col];
    if (wifiKeyboardPage == 0 && wifiKeyboardUpper && c >= 'a' && c <= 'z') {
      c = c - 'a' + 'A';
    }
    return String(c);
  }

  void connectWifiFromPassword() {
    if (wifiSetupSsid.isEmpty()) return;
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.begin(wifiSetupSsid.c_str(), wifiPasswordInput.c_str());
    wifiConnectPending = true;
    wifiConnectStartedAt = millis();
    wifiConnectStatus = String(tr("Conectando..."));
    needsRedraw = true;
  }

  void drawWifiPassword() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setCursor(12, 22);
    lcd.print(tr("< VOLTAR"));
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(100, 22);
    String ssidLine = String(tr("Rede: ")) + wifiSetupSsid;
    if (ssidLine.length() > 40) ssidLine = ssidLine.substring(0, 40);
    lcd.print(ssidLine);

    lcd.setTextColor(wifiConnectPending ? TFT_ORANGE : TFT_GREEN, TFT_BLACK);
    lcd.setCursor(12, 48);
    lcd.print(wifiConnectStatus.isEmpty() ? String(tr("Toque OK para conectar")) : wifiConnectStatus);

    // Campo da senha: mostra o fim do texto se ele for longo.
    lcd.drawRoundRect(12, 60, 386, 36, 8, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    String shown = wifiPasswordInput;
    if (shown.length() > 28) shown = shown.substring(shown.length() - 28);
    lcd.setCursor(20, 70);
    lcd.print(shown);
    lcd.print("_");

    for (int row = 0; row < 4; ++row) {
      const char* keys = wifiKbRow(row);
      int n = strlen(keys);
      int x0 = wifiKbRowX0(n);
      int y = WIFI_KB_TOP + row * WIFI_KB_ROW_STEP;
      for (int col = 0; col < n; ++col) {
        int x = x0 + col * WIFI_KB_KEY_STEP;
        char c = keys[col];
        if (wifiKeyboardPage == 0 && wifiKeyboardUpper && c >= 'a' && c <= 'z') c = c - 'a' + 'A';
        focusAdd(x, y, WIFI_KB_KEY_W, 36);
        lcd.fillRoundRect(x, y, WIFI_KB_KEY_W, 36, 6, 0x1082);
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setTextSize(2);
        lcd.setCursor(x + 11, y + 10);
        lcd.print(c);
      }
    }

    struct BottomKey { int x; int w; const char* label; };
    const BottomKey bottom[5] = {
      {12, 60, wifiKeyboardPage == 0 ? "#+=" : "ABC"},
      {76, 50, "SHIFT"},
      {130, 130, nullptr},
      {264, 60, nullptr},
      {328, 70, "OK"},
    };
    for (int i = 0; i < 5; ++i) {
      const char* label = bottom[i].label;
      if (i == 2) label = tr("ESPACO");
      if (i == 3) label = tr("APAGAR");
      uint16_t fill = i == 4 ? appearanceAccentColor() : 0x2104;
      focusAdd(bottom[i].x, WIFI_KB_BOTTOM, bottom[i].w, 36);
      lcd.fillRoundRect(bottom[i].x, WIFI_KB_BOTTOM, bottom[i].w, 36, 6, fill);
      lcd.setTextColor(TFT_WHITE, fill);
      lcd.setTextSize(1);
      lcd.setCursor(bottom[i].x + bottom[i].w / 2 - static_cast<int>(strlen(label)) * 3, WIFI_KB_BOTTOM + 14);
      lcd.print(label);
    }

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(60, 330);
    lcd.print(tr("Toque OK para conectar"));
  }

  void handleWifiPasswordTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY >= 10 && touchY <= 44 && touchX <= 110) {
      setScreen(STATE_WIFI_ANALYZER);
      return;
    }
    String key = wifiKeyAt(touchX, touchY);
    if (key.isEmpty()) return;
    if (key == "SYM") {
      wifiKeyboardPage = wifiKeyboardPage == 0 ? 1 : 0;
    } else if (key == "SHIFT") {
      wifiKeyboardUpper = !wifiKeyboardUpper;
    } else if (key == "SPACE") {
      if (wifiPasswordInput.length() < 63) wifiPasswordInput += ' ';
    } else if (key == "DEL") {
      if (wifiPasswordInput.length() > 0) wifiPasswordInput.remove(wifiPasswordInput.length() - 1);
    } else if (key == "OK") {
      connectWifiFromPassword();
      return;
    } else if (wifiPasswordInput.length() < 63) {
      wifiPasswordInput += key;
    }
    needsRedraw = true;
  }

  void drawWallpapers() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(105, 28);
    lcd.println("WALLPAPERS");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(45, 65);
    lcd.print("Toque em um tema:");
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setCursor(280, 65);
    lcd.print(wallpaperIndex + 1);
    lcd.print("/");
    lcd.print(WALLPAPER_COUNT);

    for (int index = 0; index < WALLPAPER_COUNT; ++index) {
      int col = index % 3;
      int row = index / 3;
      int x = 25 + col * 130;
      int y = 88 + row * 108;
      int selected = index == wallpaperIndex;
      lcd.fillRoundRect(x, y, 118, 94, 12, 0x1082);
      lcd.drawRoundRect(x, y, 118, 94, 12,
                        selected ? appearanceAccentColor() : TFT_DARKGREY);

      switch (index) {
        case 0:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x001F);
          lcd.fillCircle(x + 35, y + 38, 18, TFT_MAGENTA);
          lcd.fillCircle(x + 78, y + 27, 11, TFT_CYAN);
          break;
        case 1:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0xF800);
          lcd.fillCircle(x + 59, y + 42, 23, TFT_ORANGE);
          lcd.drawFastHLine(x + 10, y + 69, 98, TFT_YELLOW);
          break;
        case 2:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x020C);
          lcd.drawCircle(x + 58, y + 70, 42, TFT_CYAN);
          lcd.drawCircle(x + 58, y + 70, 34, TFT_BLUE);
          lcd.fillCircle(x + 88, y + 24, 8, TFT_YELLOW);
          break;
        case 3:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, TFT_BLACK);
          for (int n = 0; n < 7; ++n) {
            lcd.drawFastVLine(x + 12 + n * 14,
                              y + 10 + (n % 3) * 8, 34, TFT_GREEN);
          }
          break;
        case 4:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x0841);
          lcd.drawCircle(x + 58, y + 55, 38, TFT_CYAN);
          lcd.drawCircle(x + 58, y + 55, 26, TFT_MAGENTA);
          break;
        case 5:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x2104);
          for (int n = 0; n < 4; ++n) {
            lcd.drawRect(x + 16 + n * 22, y + 18 + (n % 2) * 20,
                         16, 16, appearanceAccentColor());
          }
          break;
        case 6:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x0010);
          lcd.fillTriangle(x + 6, y + 88, x + 112, y + 6,
                           x + 112, y + 88, 0xF81F);
          break;
        case 7:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, TFT_BLACK);
          lcd.fillCircle(x + 82, y + 28, 15, TFT_WHITE);
          for (int n = 0; n < 5; ++n) {
            lcd.fillCircle(x + 18 + n * 20, y + 20 + (n % 2) * 18,
                           2, TFT_YELLOW);
          }
          break;
        case 8:
          lcd.fillRoundRect(x + 6, y + 6, 106, 82, 8, 0x1082);
          lcd.drawLine(x + 20, y + 70, x + 58, y + 18,
                       appearanceAccentColor());
          lcd.drawLine(x + 58, y + 18, x + 98, y + 70,
                       TFT_CYAN);
          lcd.drawLine(x + 20, y + 70, x + 98, y + 70,
                       TFT_MAGENTA);
          break;
      }

      lcd.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY, 0x1082);
      lcd.setTextSize(1);
      lcd.setCursor(x + 10, y + 78);
      lcd.print(WALLPAPER_NAMES[index]);
    }

    lcd.fillRoundRect(35, 420, 340, 45, 12, 0x1082);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(70, 436);
    lcd.print("Mostrador + menu principal");
  }

  void drawWallpaperBackdrop() {
    switch (wallpaperIndex) {
      case 1:
        lcd.fillTriangle(0, 0, 210, 0, 0, 210, 0x4000);
        lcd.fillCircle(390, 455, 85, 0x8000);
        break;
      case 2:
        lcd.drawCircle(15, 390, 115, 0x021F);
        lcd.drawCircle(15, 390, 90, 0x021F);
        lcd.drawCircle(390, 110, 125, 0x001F);
        break;
      case 3:
        for (int y = 16; y < LCD_HEIGHT; y += 34) {
          lcd.drawFastHLine(0, y, LCD_WIDTH, 0x0120);
        }
        break;
      case 4:
        lcd.drawCircle(205, 235, 190, 0x180F);
        lcd.drawCircle(205, 235, 160, 0x012F);
        break;
      case 5:
        for (int x = 8; x < LCD_WIDTH; x += 48) {
          lcd.drawFastVLine(x, 0, LCD_HEIGHT, 0x1082);
        }
        for (int y = 10; y < LCD_HEIGHT; y += 48) {
          lcd.drawFastHLine(0, y, LCD_WIDTH, 0x1082);
        }
        break;
      case 6:
        lcd.fillTriangle(0, 350, 130, 170, 190, 480, 0x2008);
        lcd.fillTriangle(410, 20, 410, 260, 260, 160, 0x4008);
        break;
      case 7:
        for (int i = 0; i < 15; ++i) {
          lcd.fillCircle((i * 73) % LCD_WIDTH,
                         (i * 97) % LCD_HEIGHT, 2, 0x7BEF);
        }
        break;
      case 8:
        lcd.drawTriangle(10, 455, 195, 40, 390, 455, 0x1082);
        lcd.drawTriangle(55, 430, 195, 105, 350, 430, 0x200F);
        break;
      default:
        lcd.fillCircle(18, 455, 70, 0x001F);
        lcd.fillCircle(394, 20, 90, 0x200F);
        break;
    }
  }

  void drawVoiceRecorder() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 50);
    lcd.println("Gravador (I2S)");
    lcd.fillCircle(205, 250, 50, TFT_RED);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(115, 330);
    lcd.println("Gravando via Microfone I2S");
    lcd.setCursor(140, 355);
    lcd.println("Toque para parar");
  }

  void drawStepCounter() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 50);
    lcd.println("Passos de Hoje");
    lcd.setTextSize(4);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(120, 132);
    lcd.print(dailyStepCount);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(82, 205);
    lcd.print("Meta: 10.000 | Distancia estimada: ");
    lcd.print(dailyStepCount * 0.72f / 1000.0f, 2);
    lcd.print(" km");
    lcd.setCursor(60, 242);
    lcd.setTextColor(accelerometerReady ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
    lcd.println(accelerometerReady ? "Acelerometro QMI8658 ativo"
                                   : "IMU indisponivel; sem contagem real");
    lcd.fillRoundRect(42, 300, 326, 58, 12, 0x1082);
    lcd.drawRoundRect(42, 300, 326, 58, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(130, 324);
    lcd.print("ABRIR TREINO");
    lcd.fillRoundRect(42, 373, 326, 58, 12, 0x1082);
    lcd.drawRoundRect(42, 373, 326, 58, 12, TFT_BLUE);
    lcd.setCursor(121, 397);
    lcd.print("MONITORAR SONO");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(158, 480);
    lcd.print("Toque abaixo para voltar");
  }

  void drawTimer() {
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(140, 50);
    lcd.println("Timer");
    lcd.setTextSize(4);
    lcd.setCursor(110, 200);
    lcd.println("05:00");
  }

  void drawAlarm() {
    lcd.setTextColor(TFT_BLUE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(140, 50);
    lcd.println("Alarme");
    lcd.setTextSize(3);
    lcd.setCursor(130, 180);
    lcd.println("07:00 AM");
  }

  void drawStopwatch() {
    lcd.fillRect(40, 150, 330, 150, TFT_BLACK);
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(130, 50);
    lcd.println("Cronometro");
    lcd.setTextSize(4);
    lcd.setCursor(110, 180);
    lcd.println("00:14.32");
  }

void drawWelcomeKey(int x, int y, int width, int height, const char* label) {
  lcd.fillRoundRect(x, y, width, height, 8, 0x1082);
  lcd.drawRoundRect(x, y, width, height, 8, 0x39E7);
  lcd.setTextColor(TFT_WHITE, 0x1082);
  lcd.setTextSize(1);
  lcd.setCursor(x + (width - static_cast<int>(strlen(label)) * 6) / 2,
                y + (height - 8) / 2);
  lcd.print(label);
}

void drawWelcomeScreen() {
  lcd.fillScreen(TFT_BLACK);

  if (!editingUserName) {
    lcd.fillCircle(205, 112, 62, 0x0124);
    lcd.fillCircle(205, 112, 45, 0x0220);
    lcd.fillCircle(205, 112, 28, 0x4000);
    drawTypography(2, appearanceAccentColor(), TFT_BLACK, 140, 205, "Bem-vindo");
    drawTypography(3, TFT_WHITE, TFT_BLACK, 35, 245, userName.c_str());
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(92, 295);
    lcd.println("Seu smartwatch esta pronto");
    drawWelcomeKey(35, 350, 155, 64, "Editar nome");
    drawWelcomeKey(220, 350, 155, 64, "Iniciar");
    lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(116, 447);
    lcd.print("Smartwatch OS v4");
    return;
  }

  drawTypography(2, appearanceAccentColor(), TFT_BLACK, 112, 22, "Boas-vindas!");
  drawTypography(1, TFT_WHITE, TFT_BLACK, 80, 57, "Como quer ser chamado?");
  lcd.fillRoundRect(24, 84, 362, 48, 10, 0x1082);
  lcd.drawRoundRect(24, 84, 362, 48, 10, appearanceAccentColor());
  lcd.setTextColor(TFT_WHITE, 0x1082);
  lcd.setTextSize(2);
  lcd.setCursor(38, 100);
  if (nameInput.isEmpty()) {
    lcd.print("Digite seu nome");
  } else {
    lcd.print(nameInput);
  }

  static const char* const firstRow = "qwertyuiop";
  static const char* const secondRow = "asdfghjkl";
  static const char* const thirdRow = "zxcvbnm";
  for (int i = 0; i < 10; ++i) {
    char label[] = {firstRow[i], '\0'};
    drawWelcomeKey(12 + i * 39, 150, 35, 36, label);
  }
  for (int i = 0; i < 9; ++i) {
    char label[] = {secondRow[i], '\0'};
    drawWelcomeKey(31 + i * 39, 194, 35, 36, label);
  }
  for (int i = 0; i < 7; ++i) {
    char label[] = {thirdRow[i], '\0'};
    drawWelcomeKey(69 + i * 39, 238, 35, 36, label);
  }
  drawWelcomeKey(342, 238, 54, 36, "Apagar");

  static const char* const accentKeys[] = {
    "á", "é", "í", "ó", "ú", "ã", "õ", "ç"
  };
  for (int i = 0; i < 8; ++i) {
    drawWelcomeKey(21 + i * 47, 282, 43, 36, accentKeys[i]);
  }
  drawWelcomeKey(75, 326, 260, 36, "Espaco");

  lcd.setTextColor(nameStatus.isEmpty() ? TFT_LIGHTGREY : TFT_ORANGE, TFT_BLACK);
  lcd.setTextSize(1);
  lcd.setCursor(34, 378);
  lcd.print(nameStatus.isEmpty() ? "Ate 18 caracteres" : nameStatus);
  drawWelcomeKey(34, 405, 155, 58, "Cancelar");
  drawWelcomeKey(220, 405, 155, 58, "Salvar");
}

void appendNameCharacter(const char* text) {
  size_t currentCharacters = 0;
  for (size_t i = 0; i < nameInput.length(); ++i) {
    if ((static_cast<uint8_t>(nameInput[i]) & 0xC0) != 0x80) {
      ++currentCharacters;
    }
  }

  size_t addedCharacters = 0;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    if ((static_cast<uint8_t>(text[i]) & 0xC0) != 0x80) {
      ++addedCharacters;
    }
  }
  if (currentCharacters + addedCharacters > USERNAME_MAX_LENGTH) {
    nameStatus = "Limite de 18 caracteres";
    needsRedraw = true;
    return;
  }

  nameInput += text;
  nameStatus = "";
  needsRedraw = true;
}

void deleteNameCharacter() {
  if (nameInput.isEmpty()) {
    return;
  }

  int index = nameInput.length() - 1;
  while (index > 0 &&
         (static_cast<uint8_t>(nameInput[index]) & 0xC0) == 0x80) {
    --index;
  }
  nameInput.remove(index);
  nameStatus = "";
  needsRedraw = true;
}

void saveUserName() {
  userName = nameInput;
  userName.trim();
  if (userName.isEmpty()) {
    nameStatus = "Digite seu nome para continuar";
    needsRedraw = true;
    return;
  }

  char firstCharacter = userName.charAt(0);
  if (firstCharacter >= 'a' && firstCharacter <= 'z') {
    userName.setCharAt(0, firstCharacter - 'a' + 'A');
  }
  preferences.putString("username", userName);
  nameInput = userName;
  nameStatus = "";
  editingUserName = false;
  needsRedraw = true;
  setScreen(nameEditReturnScreen);
}

void handleWelcomeTouch(uint16_t touchX, uint16_t touchY) {
  Serial.printf("TOQUE NOME: X=%u Y=%u\n", touchX, touchY);
  if (currentScreen != STATE_WELCOME) return;
  if (!editingUserName) {
    if (touchY >= 350 && touchY <= 414) {
      if (touchX < LCD_WIDTH / 2) {
        editingUserName = true;
        nameEditReturnScreen = STATE_WELCOME;
        nameInput = userName;
        nameStatus = "";
        needsRedraw = true;
      } else {
        setScreen(STATE_WATCH_FACE);
      }
    }
    return;
  }

  if (touchY >= 150 && touchY <= 186 && touchX >= 12 && touchX <= 398) {
    int key = (touchX - 12) / 39;
    if (key >= 0 && key < 10 && (touchX - 12) % 39 < 35) {
      static const char* const row = "qwertyuiop";
      char character[] = {row[key], '\0'};
      appendNameCharacter(character);
    }
    return;
  }

  if (touchY >= 194 && touchY <= 230 && touchX >= 31 && touchX <= 377) {
    int key = (touchX - 31) / 39;
    if (key >= 0 && key < 9 && (touchX - 31) % 39 < 35) {
      static const char* const row = "asdfghjkl";
      char character[] = {row[key], '\0'};
      appendNameCharacter(character);
    }
    return;
  }

  if (touchY >= 238 && touchY <= 274) {
    if (touchX >= 342 && touchX <= 396) {
      deleteNameCharacter();
      return;
    }
    if (touchX >= 69 && touchX < 342) {
      int key = (touchX - 69) / 39;
      if (key >= 0 && key < 7 && (touchX - 69) % 39 < 35) {
        static const char* const row = "zxcvbnm";
        char character[] = {row[key], '\0'};
        appendNameCharacter(character);
      }
      return;
    }
  }

  if (touchY >= 282 && touchY <= 318 && touchX >= 21 && touchX <= 393) {
    int key = (touchX - 21) / 47;
    if (key >= 0 && key < 8 && (touchX - 21) % 47 < 43) {
      static const char* const accents[] = {
        "á", "é", "í", "ó", "ú", "ã", "õ", "ç"
      };
      appendNameCharacter(accents[key]);
    }
    return;
  }

  if (touchY >= 326 && touchY <= 362 && touchX >= 75 && touchX <= 335) {
    appendNameCharacter(" ");
    return;
  }

  if (touchY >= 405 && touchY <= 463) {
    if (touchX >= 220 && touchX <= 375) {
      saveUserName();
    } else if (touchX >= 34 && touchX <= 189) {
      if (userName.isEmpty()) {
        nameStatus = "Digite seu nome para continuar";
        needsRedraw = true;
      } else {
        nameInput = userName;
        nameStatus = "";
        editingUserName = false;
        needsRedraw = true;
        setScreen(nameEditReturnScreen);
      }
    }
  }
}

  void drawWatchFace() {
    lcd.fillScreen(TFT_BLACK);
    switch (wallpaperIndex) {
      case 1:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x4000);
        lcd.fillCircle(205, 190, 150, 0xF800);
        break;
      case 2:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x020C);
        lcd.drawCircle(205, 210, 170, TFT_CYAN);
        lcd.drawCircle(205, 210, 145, TFT_BLUE);
        break;
      case 3:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, TFT_BLACK);
        for (int y = 40; y < LCD_HEIGHT; y += 28) {
          lcd.drawFastHLine(20, y, 370, 0x0220);
        }
        break;
      case 4:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x0841);
        lcd.drawCircle(205, 205, 180, TFT_MAGENTA);
        lcd.drawCircle(205, 205, 155, TFT_CYAN);
        break;
      case 5:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x2104);
        for (int x = 40; x < 380; x += 45) {
          lcd.drawRect(x, 80, 28, 28, appearanceAccentColor());
          lcd.drawFastHLine(x + 28, 94, 17, 0x7BEF);
        }
        break;
      case 6:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x0010);
        lcd.fillTriangle(0, 410, 205, 80, 410, 410, 0x4000);
        break;
      case 7:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, TFT_BLACK);
        for (int i = 0; i < 18; ++i) {
          lcd.fillCircle((i * 67) % 410, (i * 113) % 480,
                         i % 3 + 1, TFT_YELLOW);
        }
        break;
      case 8:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x1082);
        lcd.drawTriangle(205, 70, 70, 360, 340, 360,
                         appearanceAccentColor());
        lcd.drawTriangle(205, 110, 110, 330, 300, 330, TFT_CYAN);
        break;
      default:
        lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x0010);
        lcd.fillCircle(205, 205, 190, 0x001F);
        lcd.fillCircle(310, 120, 70, 0x780F);
        break;
    }

    struct tm timeinfo = {};
    timeinfo.tm_hour = 12;
    char timeStr[10] = "12:00";
    char dateStr[24] = "SEG 10 DEZ";
    if (getLocalTime(&timeinfo, 0)) {
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
      strftime(dateStr, sizeof(dateStr), "%a %d %b", &timeinfo);
    }

    if (watchFaceStyle == 2) {
      const int centerX = 205;
      const int centerY = 205;
      const int radius = 96;
      const double pi = 3.14159265358979323846;
      int hour = timeinfo.tm_hour;
      int minute = timeinfo.tm_min;

      lcd.drawCircle(centerX, centerY, radius, appearanceAccentColor());
      for (int tick = 0; tick < 12; ++tick) {
        double angle = tick * pi / 6.0 - pi / 2.0;
        int innerRadius = tick % 3 == 0 ? radius - 14 : radius - 8;
        lcd.drawLine(
          centerX + static_cast<int>(cos(angle) * innerRadius),
          centerY + static_cast<int>(sin(angle) * innerRadius),
          centerX + static_cast<int>(cos(angle) * (radius - 3)),
          centerY + static_cast<int>(sin(angle) * (radius - 3)),
          appearanceAccentColor());
      }

      double minuteAngle = minute * pi / 30.0 - pi / 2.0;
      double hourAngle = ((hour % 12) + minute / 60.0) * pi / 6.0 - pi / 2.0;
      lcd.drawLine(centerX, centerY,
                   centerX + static_cast<int>(cos(hourAngle) * 52),
                   centerY + static_cast<int>(sin(hourAngle) * 52),
                   TFT_WHITE);
      lcd.drawLine(centerX, centerY,
                   centerX + static_cast<int>(cos(minuteAngle) * 75),
                   centerY + static_cast<int>(sin(minuteAngle) * 75),
                   appearanceAccentColor());
      lcd.fillCircle(centerX, centerY, 5, appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, TFT_BLACK);
      lcd.setTextSize(2);
      lcd.setCursor(118, 330);
      lcd.print(dateStr);
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(125, 410);
      lcd.print("Deslize para o menu");
      return;
    }

    if (watchFaceStyle == 3) {
      char secondsStr[3] = "00";
      strftime(secondsStr, sizeof(secondsStr), "%S", &timeinfo);
      lcd.fillRoundRect(30, 105, 350, 210, 28, 0x0841);
      lcd.drawRoundRect(30, 105, 350, 210, 28, appearanceAccentColor());
      drawTypography(8, appearanceAccentColor(), 0x0841, 58, 155, timeStr);
      lcd.setTextColor(TFT_WHITE, 0x0841);
      lcd.setTextSize(3);
      lcd.setCursor(170, 270);
      lcd.print(secondsStr);
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(118, 385);
      lcd.print(dateStr);
      return;
    }

    if (watchFaceStyle == 4) {
      lcd.fillRoundRect(25, 85, 195, 250, 24, 0x1082);
      drawTypography(5, appearanceAccentColor(), 0x1082, 42, 180, timeStr);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setTextSize(1);
      lcd.setCursor(70, 275);
      lcd.print(dateStr);

      const int cx = 305;
      const int cy = 210;
      lcd.drawCircle(cx, cy, 76, appearanceAccentColor());
      double pi = 3.14159265358979323846;
      int hour = timeinfo.tm_hour;
      int minute = timeinfo.tm_min;
      double minuteAngle = minute * pi / 30.0 - pi / 2.0;
      double hourAngle = ((hour % 12) + minute / 60.0) * pi / 6.0 - pi / 2.0;
      lcd.drawLine(cx, cy, cx + static_cast<int>(cos(hourAngle) * 38),
                   cy + static_cast<int>(sin(hourAngle) * 38), TFT_WHITE);
      lcd.drawLine(cx, cy, cx + static_cast<int>(cos(minuteAngle) * 58),
                   cy + static_cast<int>(sin(minuteAngle) * 58),
                   appearanceAccentColor());
      lcd.fillCircle(cx, cy, 5, TFT_WHITE);
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(125, 410);
      lcd.print("Deslize para o menu");
      return;
    }

    if (watchFaceStyle == 5) {
      const int cx = 205;
      const int cy = 205;
      const int radius = 145;
      lcd.fillCircle(cx, cy, radius + 12, 0x1082);
      lcd.drawCircle(cx, cy, radius, appearanceAccentColor());
      lcd.drawCircle(cx, cy, radius - 18, 0x7BEF);
      double pi = 3.14159265358979323846;
      int hour = timeinfo.tm_hour;
      int minute = timeinfo.tm_min;
      int second = timeinfo.tm_sec;
      for (int tick = 0; tick < 60; ++tick) {
        double angle = tick * pi / 30.0 - pi / 2.0;
        int inner = tick % 5 == 0 ? radius - 22 : radius - 10;
        lcd.drawLine(cx + static_cast<int>(cos(angle) * inner),
                     cy + static_cast<int>(sin(angle) * inner),
                     cx + static_cast<int>(cos(angle) * (radius - 5)),
                     cy + static_cast<int>(sin(angle) * (radius - 5)),
                     tick % 5 == 0 ? TFT_WHITE : 0x7BEF);
      }
      double minuteAngle = minute * pi / 30.0 - pi / 2.0;
      double hourAngle = ((hour % 12) + minute / 60.0) * pi / 6.0 - pi / 2.0;
      double secondAngle = second * pi / 30.0 - pi / 2.0;
      lcd.drawLine(cx, cy, cx + static_cast<int>(cos(hourAngle) * 58),
                   cy + static_cast<int>(sin(hourAngle) * 58), TFT_WHITE);
      lcd.drawLine(cx, cy, cx + static_cast<int>(cos(minuteAngle) * 98),
                   cy + static_cast<int>(sin(minuteAngle) * 98),
                   appearanceAccentColor());
      lcd.drawLine(cx, cy, cx + static_cast<int>(cos(secondAngle) * 112),
                   cy + static_cast<int>(sin(secondAngle) * 112), TFT_RED);
      lcd.fillCircle(cx, cy, 7, appearanceAccentColor());
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(118, 385);
      lcd.print(dateStr);
      return;
    }

    if (watchFaceStyle == 6) {
      lcd.fillRoundRect(25, 105, 360, 190, 22, 0x1082);
      lcd.drawRoundRect(25, 105, 360, 190, 22, appearanceAccentColor());
      String hourText = String(timeStr[0]) + String(timeStr[1]);
      String minuteText = String(timeStr[3]) + String(timeStr[4]);
      lcd.fillRoundRect(45, 145, 145, 110, 18, 0x2104);
      lcd.fillRoundRect(220, 145, 145, 110, 18, 0x2104);
      lcd.setTextColor(appearanceAccentColor(), 0x2104);
      lcd.setTextSize(4);
      lcd.setCursor(71, 180);
      lcd.print(hourText);
      lcd.setCursor(246, 180);
      lcd.print(minuteText);
      lcd.setTextColor(TFT_WHITE, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(118, 335);
      lcd.print(dateStr);
      lcd.setCursor(125, 410);
      lcd.print("Deslize para o menu");
      return;
    }

    if (watchFaceStyle == 7) {
      char secondsStr[3] = "00";
      strftime(secondsStr, sizeof(secondsStr), "%S", &timeinfo);
      lcd.drawRoundRect(30, 95, 350, 220, 30, appearanceAccentColor());
      lcd.fillRoundRect(48, 113, 314, 184, 20, 0x1082);
      drawTypography(6, TFT_WHITE, 0x1082, 75, 165, timeStr);
      lcd.setTextColor(appearanceAccentColor(), 0x1082);
      lcd.setTextSize(3);
      lcd.setCursor(290, 245);
      lcd.print(secondsStr);
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(118, 385);
      lcd.print(dateStr);
      return;
    }

    if (watchFaceStyle == 1) {
      drawTypography(7, appearanceAccentColor(), TFT_BLACK, 52, 150, timeStr);
      lcd.setTextColor(TFT_WHITE, TFT_BLACK);
      lcd.setTextSize(2);
      lcd.setCursor(118, 245);
      lcd.print(dateStr);
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(125, 410);
      lcd.print("Deslize para o menu");
      return;
    }

    drawTypography(6, appearanceAccentColor(), TFT_BLACK, 72, 125, timeStr);

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(118, 205);
    lcd.print(dateStr);

    lcd.drawRoundRect(35, 270, 340, 95, 24, 0x2104);
    lcd.fillRoundRect(50, 285, 95, 65, 18, 0x4000);
    lcd.setTextColor(TFT_RED, 0x4000);
    lcd.setTextSize(2);
    lcd.setCursor(72, 300);
    if (max30102FingerPresent && measuredHeartRate > 0) {
      lcd.print(measuredHeartRate);
    } else {
      lcd.print("--");
    }
    lcd.setTextSize(1);
    lcd.setCursor(64, 332);
    lcd.print("BPM");

    lcd.fillRoundRect(158, 285, 95, 65, 18, 0x0220);
    lcd.setTextColor(TFT_GREEN, 0x0220);
    lcd.setTextSize(2);
    lcd.setCursor(180, 300);
    lcd.print(dailyStepCount);
    lcd.setTextSize(1);
    lcd.setCursor(172, 332);
    lcd.print("PASSOS");

    lcd.fillRoundRect(266, 285, 95, 65, 18, 0x015F);
    lcd.setTextColor(appearanceAccentColor(), 0x015F);
    lcd.setTextSize(2);
    lcd.setCursor(292, 300);
    if (max30102FingerPresent && estimatedSpO2 > 0) {
      lcd.print(estimatedSpO2);
    } else {
      lcd.print("--");
    }
    lcd.setTextSize(1);
    lcd.setCursor(282, 332);
    lcd.print("SPO2%");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(125, 410);
    lcd.print("Deslize para o menu");

    lcd.drawRoundRect(165, 445, 80, 28, 14,
                      powerSavingMode ? TFT_GREEN : appearanceAccentColor());
  }

  void drawAod() {
    lcd.fillScreen(TFT_BLACK);
    struct tm timeinfo;
    bool hasTime = getLocalTime(&timeinfo, 0);
    char timeStr[10] = "--:--";
    char dateStr[32] = "";
    const char* weekday = "";
    if (hasTime) {
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
      weekday = weekdayName(timeinfo.tm_wday);
      if (appLanguage == LANG_EN) {
        snprintf(dateStr, sizeof(dateStr), "%s %d", monthShortName(timeinfo.tm_mon), timeinfo.tm_mday);
      } else {
        snprintf(dateStr, sizeof(dateStr), "%d %s", timeinfo.tm_mday, monthShortName(timeinfo.tm_mon));
      }
    }
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor((LCD_WIDTH - static_cast<int>(strlen(weekday)) * 12) / 2, 130);
    lcd.print(weekday);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(5);
    lcd.setCursor((LCD_WIDTH - 5 * 30) / 2, 180);
    lcd.print(timeStr);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor((LCD_WIDTH - static_cast<int>(strlen(dateStr)) * 12) / 2, 310);
    lcd.print(dateStr);
  }

  void spawnSnakeFood() {
    int emptyCells[SNAKE_MAX_LENGTH];
    int emptyCount = 0;
    for (int y = 0; y < SNAKE_ROWS; ++y) {
      for (int x = 0; x < SNAKE_COLUMNS; ++x) {
        bool occupied = false;
        for (int i = 0; i < snakeLength; ++i) {
          if (snakeX[i] == x && snakeY[i] == y) {
            occupied = true;
            break;
          }
        }
        if (!occupied) {
          emptyCells[emptyCount++] = y * SNAKE_COLUMNS + x;
        }
      }
    }
    if (emptyCount == 0) {
      snakeGameOver = true;
      return;
    }
    int foodCell = emptyCells[random(emptyCount)];
    snakeFoodX = foodCell % SNAKE_COLUMNS;
    snakeFoodY = foodCell / SNAKE_COLUMNS;
  }

  void resetSnakeGame() {
    snakeLength = 3;
    snakeX[0] = 6;
    snakeX[1] = 5;
    snakeX[2] = 4;
    snakeY[0] = snakeY[1] = snakeY[2] = 4;
    snakeDirectionX = 1;
    snakeDirectionY = 0;
    snakeScore = 0;
    snakeGameOver = false;
    spawnSnakeFood();
    lastSnakeMove = millis();
    needsRedraw = true;
  }

  void setSnakeDirection(int dx, int dy) {
    if (snakeGameOver || (dx == -snakeDirectionX && dy == -snakeDirectionY)) {
      return;
    }
    snakeDirectionX = dx;
    snakeDirectionY = dy;
  }

  void updateSnakeGame() {
    lastSnakeMove = millis();
    int nextX = snakeX[0] + snakeDirectionX;
    int nextY = snakeY[0] + snakeDirectionY;
    bool eating = nextX == snakeFoodX && nextY == snakeFoodY;

    if (nextX < 0 || nextX >= SNAKE_COLUMNS ||
        nextY < 0 || nextY >= SNAKE_ROWS) {
      snakeGameOver = true;
    } else {
      int collisionLimit = snakeLength - (eating ? 0 : 1);
      for (int i = 0; i < collisionLimit; ++i) {
        if (snakeX[i] == nextX && snakeY[i] == nextY) {
          snakeGameOver = true;
          break;
        }
      }
    }

    if (!snakeGameOver) {
      if (eating && snakeLength < SNAKE_MAX_LENGTH) {
        ++snakeLength;
        snakeScore += 10;
        if (snakeScore > snakeBestScore) {
          snakeBestScore = snakeScore;
          preferences.putInt("snake_best", snakeBestScore);
        }
      }
      for (int i = snakeLength - 1; i > 0; --i) {
        snakeX[i] = snakeX[i - 1];
        snakeY[i] = snakeY[i - 1];
      }
      snakeX[0] = nextX;
      snakeY[0] = nextY;
      if (eating) {
        if (snakeLength == SNAKE_MAX_LENGTH) {
          snakeGameOver = true;
        } else {
          spawnSnakeFood();
        }
      }
    }

    if (snakeGameOver && snakeScore > snakeBestScore) {
      snakeBestScore = snakeScore;
      preferences.putInt("snake_best", snakeBestScore);
    }
    needsRedraw = true;
  }

  void drawSnakeGame() {
    const int cellSize = 25;
    const int boardX = 55;
    const int boardY = 88;
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(145, 25);
    lcd.print("Snake");
    lcd.fillRoundRect(306, 34, 82, 38, 10, 0x1082);
    lcd.drawRoundRect(306, 34, 82, 38, 10, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(326, 49);
    lcd.print("NOVO");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(38, 62);
    lcd.print("Pontos: ");
    lcd.print(snakeScore);
    lcd.setCursor(190, 62);
    lcd.print("Recorde: ");
    lcd.print(snakeBestScore);

    lcd.drawRect(boardX - 2, boardY - 2,
                 SNAKE_COLUMNS * cellSize + 4,
                 SNAKE_ROWS * cellSize + 4, 0x7BEF);
    for (int row = 0; row < SNAKE_ROWS; ++row) {
      for (int col = 0; col < SNAKE_COLUMNS; ++col) {
        lcd.drawRect(boardX + col * cellSize, boardY + row * cellSize,
                     cellSize, cellSize, 0x1082);
      }
    }
    lcd.fillCircle(boardX + snakeFoodX * cellSize + cellSize / 2,
                   boardY + snakeFoodY * cellSize + cellSize / 2,
                   8, TFT_RED);
    for (int i = snakeLength - 1; i >= 0; --i) {
      uint16_t color = i == 0 ? appearanceAccentColor() : 0x5DFA;
      lcd.fillRoundRect(boardX + snakeX[i] * cellSize + 2,
                        boardY + snakeY[i] * cellSize + 2,
                        cellSize - 4, cellSize - 4, 5, color);
    }

    if (snakeGameOver) {
      lcd.fillRoundRect(96, 169, 218, 66, 12, 0x2104);
      lcd.drawRoundRect(96, 169, 218, 66, 12, TFT_RED);
      lcd.setTextColor(TFT_RED, 0x2104);
      lcd.setTextSize(2);
      lcd.setCursor(151, 185);
      lcd.print("FIM DE JOGO");
    }

    static const char* const arrows[] = {"^", "<", "v", ">"};
    static const int buttonX[] = {165, 80, 165, 250};
    static const int buttonY[] = {330, 383, 383, 383};
    for (int i = 0; i < 4; ++i) {
      lcd.fillRoundRect(buttonX[i], buttonY[i], 80, 46, 10, 0x1082);
      lcd.drawRoundRect(buttonX[i], buttonY[i], 80, 46, 10,
                        appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setTextSize(2);
      lcd.setCursor(buttonX[i] + 34, buttonY[i] + 14);
      lcd.print(arrows[i]);
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(134, 463);
    lcd.print("Toque abaixo para voltar");
  }

  void spawn2048Tile() {
    int emptyCells[16];
    int emptyCount = 0;
    for (int i = 0; i < 16; ++i) {
      if (game2048Board[i / 4][i % 4] == 0) {
        emptyCells[emptyCount++] = i;
      }
    }
    if (emptyCount == 0) return;
    int cell = emptyCells[random(emptyCount)];
    game2048Board[cell / 4][cell % 4] = random(10) == 0 ? 4 : 2;
  }

  bool canMove2048() {
    for (int row = 0; row < 4; ++row) {
      for (int col = 0; col < 4; ++col) {
        uint16_t value = game2048Board[row][col];
        if (value == 0) return true;
        if (col < 3 && value == game2048Board[row][col + 1]) return true;
        if (row < 3 && value == game2048Board[row + 1][col]) return true;
      }
    }
    return false;
  }

  void reset2048Game() {
    memset(game2048Board, 0, sizeof(game2048Board));
    game2048Score = 0;
    game2048Over = false;
    spawn2048Tile();
    spawn2048Tile();
    needsRedraw = true;
  }

  void move2048Game(int direction) {
    if (game2048Over) return;
    bool changed = false;
    for (int line = 0; line < 4; ++line) {
      uint16_t input[4];
      uint16_t output[4] = {};
      int count = 0;
      for (int pos = 0; pos < 4; ++pos) {
        int row = (direction == 2) ? pos :
                  (direction == 3) ? 3 - pos : line;
        int col = (direction == 0) ? pos :
                  (direction == 1) ? 3 - pos : line;
        uint16_t value = game2048Board[row][col];
        if (value != 0) input[count++] = value;
      }

      int outputCount = 0;
      for (int i = 0; i < count; ++i) {
        if (i + 1 < count && input[i] == input[i + 1]) {
          output[outputCount] = input[i] * 2;
          game2048Score += output[outputCount];
          ++outputCount;
          ++i;
        } else {
          output[outputCount++] = input[i];
        }
      }

      for (int pos = 0; pos < 4; ++pos) {
        int row = (direction == 2) ? pos :
                  (direction == 3) ? 3 - pos : line;
        int col = (direction == 0) ? pos :
                  (direction == 1) ? 3 - pos : line;
        if (game2048Board[row][col] != output[pos]) changed = true;
        game2048Board[row][col] = output[pos];
      }
    }

    if (changed) {
      spawn2048Tile();
      if (game2048Score > game2048BestScore) {
        game2048BestScore = game2048Score;
        preferences.putInt("2048_best", game2048BestScore);
      }
      game2048Over = !canMove2048();
      needsRedraw = true;
    }
  }

  uint16_t game2048TileColor(uint16_t value) {
    switch (value) {
      case 2: return 0xDEFB;
      case 4: return 0xD6B8;
      case 8: return 0xFD20;
      case 16: return 0xFC60;
      case 32: return 0xF9A0;
      case 64: return 0xF800;
      case 128: return 0xEEC0;
      case 256: return 0xE6A0;
      case 512: return 0xD620;
      case 1024: return 0xC520;
      default: return value >= 2048 ? 0xA400 : 0x7BEF;
    }
  }

  void draw2048Game() {
    const int cellSize = 68;
    const int gap = 6;
    const int boardX = 58;
    const int boardY = 92;
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(148, 25);
    lcd.print("2048");
    lcd.fillRoundRect(304, 34, 84, 40, 10, 0x1082);
    lcd.drawRoundRect(304, 34, 84, 40, 10, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(315, 50);
    lcd.print("NOVO JOGO");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(38, 65);
    lcd.print("Pontos: ");
    lcd.print(game2048Score);
    lcd.print("   Recorde: ");
    lcd.print(game2048BestScore);

    for (int row = 0; row < 4; ++row) {
      for (int col = 0; col < 4; ++col) {
        int x = boardX + col * (cellSize + gap);
        int y = boardY + row * (cellSize + gap);
        uint16_t value = game2048Board[row][col];
        uint16_t background = value == 0 ? 0x2104 : game2048TileColor(value);
        lcd.fillRoundRect(x, y, cellSize, cellSize, 8, background);
        if (value != 0) {
          char valueText[8];
          snprintf(valueText, sizeof(valueText), "%u",
                   static_cast<unsigned int>(value));
          uint8_t textSize = value >= 1024 ? 1 : 2;
          lcd.setTextSize(textSize);
          lcd.setTextColor(value <= 4 ? 0x2104 : TFT_WHITE, background);
          int textWidth = strlen(valueText) * 6 * textSize;
          lcd.setCursor(x + (cellSize - textWidth) / 2, y + 26);
          lcd.print(valueText);
        }
      }
    }

    if (game2048Over) {
      lcd.fillRoundRect(85, 204, 242, 64, 12, 0x2104);
      lcd.drawRoundRect(85, 204, 242, 64, 12, TFT_RED);
      lcd.setTextColor(TFT_RED, 0x2104);
      lcd.setTextSize(2);
      lcd.setCursor(118, 224);
      lcd.print("SEM MOVIMENTOS");
    }

    static const char* const arrows[] = {"<", "^", "v", ">"};
    for (int i = 0; i < 4; ++i) {
      int x = 22 + i * 94;
      focusAdd(x, 393, 82, 48);
      lcd.fillRoundRect(x, 393, 82, 48, 10, 0x1082);
      lcd.drawRoundRect(x, 393, 82, 48, 10, appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setTextSize(2);
      lcd.setCursor(x + 35, 408);
      lcd.print(arrows[i]);
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(134, 463);
    lcd.print("Toque abaixo para voltar");
  }

  void loadTamagotchi() {
    petHunger = constrain(preferences.getInt("pet_hunger", 75), 0, 100);
    petHappiness = constrain(preferences.getInt("pet_happy", 75), 0, 100);
    petEnergy = constrain(preferences.getInt("pet_energy", 80), 0, 100);
    petCleanliness = constrain(preferences.getInt("pet_clean", 80), 0, 100);
    lastPetUpdate = millis();
  }

  void saveTamagotchi() {
    preferences.putInt("pet_hunger", petHunger);
    preferences.putInt("pet_happy", petHappiness);
    preferences.putInt("pet_energy", petEnergy);
    preferences.putInt("pet_clean", petCleanliness);
  }

  void updateTamagotchi(unsigned long now) {
    const unsigned long careInterval = 600000UL;
    unsigned long elapsed = now - lastPetUpdate;
    if (elapsed < careInterval) return;
    int intervals = static_cast<int>(elapsed / careInterval);
    lastPetUpdate += static_cast<unsigned long>(intervals) * careInterval;
    petHunger = max(0, petHunger - intervals * 2);
    petHappiness = max(0, petHappiness - intervals);
    petEnergy = max(0, petEnergy - intervals);
    petCleanliness = max(0, petCleanliness - intervals);
    saveTamagotchi();
    if (currentScreen == STATE_TAMAGOTCHI) needsRedraw = true;
  }

  void drawTamagotchiBar(const char* label, int value, int y, uint16_t color) {
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(28, y);
    lcd.print(label);
    lcd.drawRoundRect(120, y - 2, 250, 13, 5, 0x7BEF);
    if (value > 0) {
      lcd.fillRoundRect(121, y - 1, value * 248 / 100, 11, 4, color);
    }
  }

  void drawPetHeart(int x, int y, uint16_t color) {
    lcd.fillCircle(x - 4, y, 4, color);
    lcd.fillCircle(x + 4, y, 4, color);
    lcd.fillTriangle(x - 8, y + 2, x + 8, y + 2, x, y + 12, color);
  }

  void drawTamagotchi() {
    unsigned long now = millis();
    bool playing = petAction >= 0 && now < petActionUntil;
    int phase = playing ? static_cast<int>((1200UL - (petActionUntil - now)) / 60UL) : 0;
    int bounce = static_cast<int>(sin(now / 280.0) * 4.0);  // respiracao suave
    int cy = 169 + bounce;
    bool sleeping = playing && petAction == 2;
    bool blink = (now % 3200UL) < 140UL;

    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(130, 25);
    lcd.print("Tamagochi");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(115, 58);
    lcd.print("Cuide do seu bichinho!");

    uint16_t petColor = petHappiness < 25 ? TFT_ORANGE : appearanceAccentColor();
    lcd.fillCircle(205, cy, 54, petColor);
    lcd.fillCircle(167, cy - 42, 17, petColor);
    lcd.fillCircle(243, cy - 42, 17, petColor);
    if (sleeping || blink) {
      lcd.drawLine(180, cy - 9, 196, cy - 9, TFT_BLACK);
      lcd.drawLine(214, cy - 9, 230, cy - 9, TFT_BLACK);
    } else {
      lcd.fillCircle(188, cy - 9, 5, TFT_BLACK);
      lcd.fillCircle(222, cy - 9, 5, TFT_BLACK);
    }
    if (petHappiness < 25) {  // boca triste
      lcd.drawLine(194, cy + 21, 201, cy + 15, TFT_BLACK);
      lcd.drawLine(201, cy + 15, 209, cy + 15, TFT_BLACK);
      lcd.drawLine(209, cy + 15, 216, cy + 21, TFT_BLACK);
    } else {  // boca feliz
      lcd.drawLine(194, cy + 15, 201, cy + 21, TFT_BLACK);
      lcd.drawLine(201, cy + 21, 209, cy + 21, TFT_BLACK);
      lcd.drawLine(209, cy + 21, 216, cy + 15, TFT_BLACK);
    }

    if (playing) {
      if (petAction == 0) {  // comida: pedacos caindo
        for (int i = 0; i < 3; ++i) {
          int fy = 120 + ((phase * 9 + i * 35) % 90);
          lcd.fillCircle(165 + i * 40, fy, 5, TFT_YELLOW);
        }
      } else if (petAction == 1) {  // brincar: coracoes subindo
        for (int i = 0; i < 2; ++i) {
          drawPetHeart(150 + i * 110, 200 - ((phase * 5 + i * 20) % 50), TFT_MAGENTA);
        }
      } else if (petAction == 2) {  // dormir: Zzz
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setTextSize(2);
        lcd.setCursor(300, 120 - (phase % 12));
        lcd.print("z");
        lcd.setCursor(316, 100 - (phase % 12));
        lcd.print("z");
      } else if (petAction == 3) {  // banho: bolhas
        for (int i = 0; i < 4; ++i) {
          lcd.drawCircle(120 + i * 60, 200 - ((phase * 6 + i * 17) % 55), 6, TFT_CYAN);
        }
      }
    }

    const char* mood = petHunger < 25 ? "Com fome" :
                       petEnergy < 25 ? "Cansado" :
                       petCleanliness < 25 ? "Precisa de banho" :
                       petHappiness < 25 ? "Entediado" : "Feliz";
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(180, 232);
    lcd.print(mood);
    drawTamagotchiBar("Fome", petHunger, 264, TFT_ORANGE);
    drawTamagotchiBar("Alegria", petHappiness, 289, TFT_MAGENTA);
    drawTamagotchiBar("Energia", petEnergy, 314, TFT_GREEN);
    drawTamagotchiBar("Limpeza", petCleanliness, 339, appearanceAccentColor());

    static const char* const actions[] = {"COMIDA", "BRINCAR", "DORMIR", "BANHO"};
    for (int i = 0; i < 4; ++i) {
      int x = 7 + i * 100;
      bool active = playing && petAction == i;
      uint16_t fill = active ? appearanceAccentColor() : 0x1082;
      focusAdd(x, 374, 96, 54);
      lcd.fillRoundRect(x, 374, 96, 54, 10, fill);
      lcd.drawRoundRect(x, 374, 96, 54, 10, appearanceAccentColor());
      const char* label = tr(actions[i]);
      lcd.setTextColor(TFT_WHITE, fill);
      lcd.setTextSize(1);
      lcd.setCursor(x + 48 - static_cast<int>(strlen(label)) * 3, 397);
      lcd.print(label);
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(134, 463);
    lcd.print(tr("Toque abaixo para voltar"));
  }

  uint32_t secureRandomBelow(uint32_t upperBound) {
    if (upperBound == 0) return 0;
    uint32_t threshold = (0U - upperBound) % upperBound;
    uint32_t value;
    do {
      value = esp_random();
    } while (value < threshold);
    return value % upperBound;
  }

  void startDiceRoll() {
    diceRolled = true;
    diceResult = static_cast<int>(secureRandomBelow(diceFaces)) + 1;
    diceAnimating = true;
    diceAnimStart = millis();
    needsRedraw = true;
  }

  void drawDiceGame() {
    // Durante a rolagem: o numero troca a cada frame e a caixa treme.
    int shake = diceAnimating ? (((millis() / 45) % 2) ? 5 : -5) : 0;
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(148, 25);
    lcd.print(tr("DADOS"));

    static const int faces[] = {6, 12, 20};
    for (int i = 0; i < 3; ++i) {
      int x = 25 + i * 120;
      uint16_t color = diceFaces == faces[i] ? appearanceAccentColor() : 0x2104;
      focusAdd(x, 88, 110, 48);
      lcd.fillRoundRect(x, 88, 110, 48, 10, color);
      lcd.drawRoundRect(x, 88, 110, 48, 10, TFT_WHITE);
      lcd.setTextColor(TFT_WHITE, color);
      lcd.setTextSize(2);
      lcd.setCursor(x + 33, 103);
      lcd.print("D");
      lcd.print(faces[i]);
    }

    lcd.fillRoundRect(108 + shake, 166, 194, 194, 24, 0x2104);
    lcd.drawRoundRect(108 + shake, 166, 194, 194, 24, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setTextSize(6);
    String resultText = diceAnimating ? String(random(1, diceFaces + 1))
                      : (diceRolled ? String(diceResult) : "?");
    lcd.setCursor(205 + shake - static_cast<int>(resultText.length()) * 18, 230);
    lcd.print(resultText);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(183, 368);
    lcd.print("D");
    lcd.print(diceFaces);

    focusAdd(122, 401, 166, 48);
    lcd.fillRoundRect(122, 401, 166, 48, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(161, 416);
    lcd.print(tr("ROLAR"));
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(134, 471);
    lcd.print(tr("Toque abaixo para voltar"));
  }

  void resetBreakout() {
    for (int row = 0; row < BREAKOUT_ROWS; ++row) {
      for (int column = 0; column < BREAKOUT_COLUMNS; ++column) {
        breakoutBricks[row][column] = true;
      }
    }
    breakoutScore = 0;
    breakoutLives = 3;
    breakoutBallX = 205.0f;
    breakoutBallY = 337.0f;
    breakoutVelocityX = 2.4f;
    breakoutVelocityY = -3.2f;
    breakoutPaddleX = 165;
    breakoutRunning = true;
    breakoutGameOver = false;
    breakoutWon = false;
    lastBreakoutUpdate = millis();
    needsRedraw = true;
  }

  void updateBreakout() {
    lastBreakoutUpdate = millis();
    breakoutBallX += breakoutVelocityX;
    breakoutBallY += breakoutVelocityY;

    if (breakoutBallX < 27.0f || breakoutBallX > 383.0f) {
      breakoutVelocityX = -breakoutVelocityX;
      breakoutBallX = constrain(breakoutBallX, 27.0f, 383.0f);
    }
    if (breakoutBallY < 91.0f) {
      breakoutVelocityY = fabsf(breakoutVelocityY);
    }

    bool brickHit = false;
    for (int row = 0; row < BREAKOUT_ROWS && !brickHit; ++row) {
      for (int column = 0; column < BREAKOUT_COLUMNS; ++column) {
        if (!breakoutBricks[row][column]) continue;
        int brickX = 30 + column * 50;
        int brickY = 105 + row * 26;
        if (breakoutBallX + 5.0f >= brickX &&
            breakoutBallX - 5.0f <= brickX + 42 &&
            breakoutBallY + 5.0f >= brickY &&
            breakoutBallY - 5.0f <= brickY + 17) {
          breakoutBricks[row][column] = false;
          breakoutScore += 10;
          breakoutVelocityY = -breakoutVelocityY;
          brickHit = true;
          break;
        }
      }
    }

    const int paddleY = 365;
    if (breakoutVelocityY > 0.0f &&
        breakoutBallY + 5.0f >= paddleY &&
        breakoutBallY - 5.0f <= paddleY + 10 &&
        breakoutBallX >= breakoutPaddleX - 5 &&
        breakoutBallX <= breakoutPaddleX + 85) {
      breakoutVelocityY = -fabsf(breakoutVelocityY);
      float impact = (breakoutBallX - (breakoutPaddleX + 40.0f)) / 40.0f;
      breakoutVelocityX = impact * 3.4f;
      if (fabsf(breakoutVelocityX) < 0.8f) {
        breakoutVelocityX = breakoutVelocityX < 0 ? -0.8f : 0.8f;
      }
    }

    if (breakoutBallY > 414.0f) {
      --breakoutLives;
      if (breakoutLives <= 0) {
        breakoutGameOver = true;
        breakoutRunning = false;
      } else {
        breakoutBallX = breakoutPaddleX + 40.0f;
        breakoutBallY = 337.0f;
        breakoutVelocityX = 2.4f;
        breakoutVelocityY = -3.2f;
      }
    }

    bool anyBricks = false;
    for (int row = 0; row < BREAKOUT_ROWS && !anyBricks; ++row) {
      for (int column = 0; column < BREAKOUT_COLUMNS; ++column) {
        if (breakoutBricks[row][column]) {
          anyBricks = true;
          break;
        }
      }
    }
    if (!anyBricks) {
      breakoutWon = true;
      breakoutRunning = false;
    }
    needsRedraw = true;
  }

  void drawBreakout() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(139, 23);
    lcd.print("BREAKOUT");
    lcd.fillRoundRect(300, 20, 92, 35, 8, 0x2104);
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setTextSize(1);
    lcd.setCursor(314, 33);
    lcd.print("REINICIAR");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(30, 70);
    lcd.print("Pontos: ");
    lcd.print(breakoutScore);
    lcd.setCursor(315, 70);
    lcd.print("Vidas: ");
    lcd.print(breakoutLives);

    for (int row = 0; row < BREAKOUT_ROWS; ++row) {
      uint16_t colors[] = {TFT_RED, TFT_ORANGE, TFT_YELLOW, TFT_GREEN};
      for (int column = 0; column < BREAKOUT_COLUMNS; ++column) {
        if (!breakoutBricks[row][column]) continue;
        int x = 30 + column * 50;
        int y = 105 + row * 26;
        lcd.fillRoundRect(x, y, 42, 17, 4, colors[row]);
      }
    }

    lcd.drawFastHLine(24, 356, 362, 0x39E7);
    lcd.fillRoundRect(breakoutPaddleX, 365, 80, 10, 5, appearanceAccentColor());
    lcd.fillCircle(static_cast<int>(breakoutBallX),
                   static_cast<int>(breakoutBallY), 5, TFT_WHITE);

    const char* centerLabel = breakoutGameOver ? "FIM" :
                              breakoutWon ? "VENCEU" :
                              breakoutRunning ? "PAUSAR" : "INICIAR";
    lcd.fillRoundRect(22, 407, 110, 42, 9, 0x2104);
    lcd.fillRoundRect(150, 407, 110, 42, 9, appearanceAccentColor());
    lcd.fillRoundRect(278, 407, 110, 42, 9, 0x2104);
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setCursor(67, 423);
    lcd.print("<");
    lcd.setCursor(323, 423);
    lcd.print(">");
    lcd.setTextColor(TFT_WHITE, appearanceAccentColor());
    lcd.setCursor(205 - static_cast<int>(strlen(centerLabel)) * 3, 423);
    lcd.print(centerLabel);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(105, 472);
    lcd.print("Toque nas laterais para mover");

    if (breakoutGameOver || breakoutWon) {
      lcd.fillRoundRect(90, 235, 230, 54, 12, 0x0000);
      lcd.drawRoundRect(90, 235, 230, 54, 12, appearanceAccentColor());
      lcd.setTextColor(breakoutWon ? TFT_GREEN : TFT_RED, TFT_BLACK);
      lcd.setTextSize(2);
      lcd.setCursor(breakoutWon ? 142 : 137, 253);
      lcd.print(breakoutWon ? "VOCE VENCEU" : "FIM DE JOGO");
    }
  }

  void generatePassword() {
    String characterSets[4];
    int setCount = 0;
    String allCharacters;
    if (passwordIncludeUpper) {
      characterSets[setCount++] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    }
    if (passwordIncludeLower) {
      characterSets[setCount++] = "abcdefghijklmnopqrstuvwxyz";
    }
    if (passwordIncludeDigits) {
      characterSets[setCount++] = "0123456789";
    }
    if (passwordIncludeSymbols) {
      characterSets[setCount++] = "!@#$%^&*()-_=+[]{}?";
    }
    for (int i = 0; i < setCount; ++i) allCharacters += characterSets[i];
    if (allCharacters.isEmpty()) {
      generatedPassword = "";
      passwordStatus = "Selecione ao menos um grupo";
      return;
    }

    generatedPassword = "";
    generatedPassword.reserve(passwordLength);
    for (int i = 0; i < setCount; ++i) {
      generatedPassword += characterSets[i][secureRandomBelow(characterSets[i].length())];
    }
    while (generatedPassword.length() < passwordLength) {
      generatedPassword += allCharacters[secureRandomBelow(allCharacters.length())];
    }
    for (int i = generatedPassword.length() - 1; i > 0; --i) {
      int swapIndex = secureRandomBelow(i + 1);
      char current = generatedPassword[i];
      generatedPassword.setCharAt(i, generatedPassword[swapIndex]);
      generatedPassword.setCharAt(swapIndex, current);
    }
    passwordStatus = "Gerada neste relogio";
  }

  void drawPasswordGenerator() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 24);
    lcd.print("GERADOR DE SENHAS");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(35, 88);
    lcd.print("Comprimento");
    lcd.fillRoundRect(245, 70, 50, 42, 8, 0x2104);
    lcd.fillRoundRect(315, 70, 50, 42, 8, 0x2104);
    lcd.setTextSize(2);
    lcd.setCursor(263, 83);
    lcd.print("-");
    lcd.setCursor(334, 83);
    lcd.print("+");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(185, 83);
    lcd.print(passwordLength);

    const char* labels[] = {"Maiusculas", "Minusculas", "Numeros", "Simbolos"};
    bool enabled[] = {passwordIncludeUpper, passwordIncludeLower,
                      passwordIncludeDigits, passwordIncludeSymbols};
    for (int i = 0; i < 4; ++i) {
      int x = 24 + (i % 2) * 184;
      int y = 132 + (i / 2) * 56;
      uint16_t color = enabled[i] ? appearanceAccentColor() : 0x2104;
      lcd.fillRoundRect(x, y, 170, 44, 9, color);
      lcd.drawRoundRect(x, y, 170, 44, 9, TFT_WHITE);
      lcd.setTextColor(TFT_WHITE, color);
      lcd.setTextSize(1);
      lcd.setCursor(x + 20, y + 17);
      lcd.print(enabled[i] ? "[x] " : "[ ] ");
      lcd.print(labels[i]);
    }

    lcd.fillRoundRect(95, 260, 220, 52, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(155, 277);
    lcd.print("GERAR");

    lcd.fillRoundRect(23, 331, 364, 90, 12, 0x1082);
    lcd.drawRoundRect(23, 331, 364, 90, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(2);
    if (generatedPassword.isEmpty()) {
      lcd.setCursor(117, 366);
      lcd.print("Sua senha aparece aqui");
    } else {
      int textSize = generatedPassword.length() > 30 ? 1 : 2;
      int textWidth = static_cast<int>(generatedPassword.length()) * 6 * textSize;
      lcd.setTextSize(textSize);
      lcd.setCursor(max(28, (410 - textWidth) / 2), 368);
      lcd.print(generatedPassword);
    }
    lcd.setTextColor(passwordStatus.startsWith("Selecione") ? TFT_RED : TFT_LIGHTGREY,
                     TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(205 - static_cast<int>(passwordStatus.length()) * 3, 438);
    lcd.print(passwordStatus);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(134, 472);
    lcd.print("Toque abaixo para voltar");
  }

  void drawBoardPinRow(const char* label, const char* pins,
                       const char* status, uint16_t statusColor, int y) {
    lcd.fillRoundRect(20, y, 370, 50, 9, 0x1082);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(31, y + 7);
    lcd.print(label);
    lcd.setTextColor(statusColor, 0x1082);
    lcd.setCursor(318, y + 7);
    lcd.print(status);
    lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
    lcd.setCursor(31, y + 28);
    lcd.print(pins);
  }

  void drawGpioManager() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(123, 24);
    lcd.print("GERENCIADOR GPIO");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(56, 55);
    lcd.print("Mapa de pinos reservados pela firmware (somente leitura)");

    drawBoardPinRow("Display CO5300 / QSPI",
                    "GPIO 4-7 dados, 11 clock, 12 CS, 8 reset",
                    "SEMPRE", TFT_GREEN, 82);
    drawBoardPinRow("Barramento I2C compartilhado",
                    "GPIO 15 SDA / GPIO 14 SCL - toque e sensores",
                    i2cBusReady ? "ATIVO" : "ERRO", i2cBusReady ? TFT_GREEN : TFT_RED, 137);
    drawBoardPinRow("GPS serial UART1",
                    "GPIO 44 RX / GPIO 43 TX - 9600 baud",
                    gpsServiceStarted ? "ATIVO" : "OFF",
                    gpsServiceStarted ? TFT_GREEN : TFT_DARKGREY, 192);
    drawBoardPinRow("Audio I2S",
                    "GPIO 41 BCLK, 45 WS, 40 DOUT, 42 DIN, 16 MCLK",
                    bleepI2SStarted ? "ATIVO" : "SOB DEMANDA",
                    bleepI2SStarted ? TFT_GREEN : TFT_ORANGE, 247);
    drawBoardPinRow("Enable do amplificador de audio",
                    "GPIO 46 - saida HIGH quando o audio inicializa",
                    bleepI2SStarted ? "ATIVO" : "SOB DEMANDA",
                    bleepI2SStarted ? TFT_GREEN : TFT_ORANGE, 302);

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(65, 373);
    lcd.print("Nao altera GPIOs nem mede nivel eletrico em tempo real.");
    lcd.setCursor(134, 472);
    lcd.print("Toque abaixo para voltar");
  }

  void refreshTaskSnapshot() {
    taskSnapshotCount = uxTaskGetSystemState(
      taskSnapshots, TASK_SNAPSHOT_CAPACITY, nullptr);
    taskSnapshotOverflow = uxTaskGetNumberOfTasks() > TASK_SNAPSHOT_CAPACITY;
    taskSnapshotRefreshAt = millis();

    UBaseType_t pageCount = taskSnapshotCount == 0 ? 0 :
      (taskSnapshotCount + TASKS_PER_PAGE - 1) / TASKS_PER_PAGE;
    if (pageCount == 0 || taskSnapshotPage >= pageCount) {
      taskSnapshotPage = pageCount == 0 ? 0 : pageCount - 1;
    }
    needsRedraw = true;
  }

  const char* taskStateLabel(eTaskState state) {
    switch (state) {
      case eRunning: return "RODANDO";
      case eReady: return "PRONTA";
      case eBlocked: return "BLOQUEADA";
      case eSuspended: return "SUSPENSA";
      case eDeleted: return "ENCERRADA";
      default: return "OUTRA";
    }
  }

  void drawTaskManager() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(111, 24);
    lcd.print("TAREFAS FREERTOS");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(28, 57);
    lcd.print("Heap livre: ");
    lcd.print(esp_get_free_heap_size() / 1024);
    lcd.print(" KB  |  Tarefas: ");
    lcd.print(taskSnapshotCount);
    if (taskSnapshotOverflow) lcd.print("+");

    UBaseType_t firstTask = taskSnapshotPage * TASKS_PER_PAGE;
    UBaseType_t lastTask = min(
      taskSnapshotCount, firstTask + TASKS_PER_PAGE);
    if (taskSnapshotCount == 0) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(75, 190);
      lcd.print("Lista de tarefas indisponivel");
    } else {
      for (UBaseType_t index = firstTask; index < lastTask; ++index) {
        int y = 81 + static_cast<int>(index - firstTask) * 47;
        const char* taskName = taskSnapshots[index].pcTaskName;
        lcd.fillRoundRect(20, y, 370, 42, 8, 0x1082);
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setCursor(30, y + 6);
        lcd.print(taskName ? taskName : "(sem nome)");
        lcd.setTextColor(TFT_CYAN, 0x1082);
        lcd.setCursor(283, y + 6);
        lcd.print(taskStateLabel(taskSnapshots[index].eCurrentState));
        lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
        lcd.setCursor(30, y + 24);
        lcd.print("Prioridade ");
        lcd.print(taskSnapshots[index].uxCurrentPriority);
        lcd.print("  |  Stack livre ");
        lcd.print(taskSnapshots[index].usStackHighWaterMark);
        lcd.print(" palavras");
      }
    }

    if (taskSnapshotOverflow) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(87, 370);
      lcd.print("Mostrando lista parcial (limite 24)");
    }
    UBaseType_t pageCount = taskSnapshotCount == 0 ? 0 :
      (taskSnapshotCount + TASKS_PER_PAGE - 1) / TASKS_PER_PAGE;
    lcd.fillRoundRect(25, 392, 110, 42, 9, 0x2104);
    lcd.fillRoundRect(275, 392, 110, 42, 9, 0x2104);
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setCursor(58, 408);
    lcd.print("< ANTER");
    lcd.setCursor(305, 408);
    lcd.print("PROX >");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(180, 408);
    lcd.print(pageCount ? String(taskSnapshotPage + 1) + "/" +
                           String(pageCount) : String("--/--"));
    lcd.setCursor(97, 472);
    lcd.print("Monitor somente leitura; toque abaixo para voltar");
  }

  void drawServiceRow(const char* label, const char* detail,
                      const char* status, bool healthy, int y) {
    lcd.fillRoundRect(20, y, 370, 40, 8, 0x1082);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(31, y + 5);
    lcd.print(label);
    lcd.setTextColor(healthy ? TFT_GREEN : TFT_ORANGE, 0x1082);
    lcd.setCursor(308, y + 5);
    lcd.print(status);
    lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
    lcd.setCursor(31, y + 22);
    lcd.print(detail);
  }

  void drawServiceManager() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(112, 23);
    lcd.print("SERVICOS DO SISTEMA");

    bool wifiConnected = WiFi.status() == WL_CONNECTED;
    String wifiAddress = wifiConnected ? WiFi.localIP().toString() : "Desconectado";
    drawServiceRow("Bluetooth / BLE HID",
                   phoneCompanionConnected ? "Companion conectado" :
                   "BLE aguardando conexao",
                   bleServiceStarted ? "ATIVO" : "OFF",
                   bleServiceStarted, 62);
    drawServiceRow("Wi-Fi",
                   wifiAddress.c_str(),
                   wifiConnected ? "ONLINE" : "OFFLINE",
                   wifiConnected, 106);
    drawServiceRow("Atualizacao OTA",
                   wifiConnected ? "Pronto para receber firmware" :
                   "Aguardando conexao Wi-Fi",
                   otaServiceStarted ? "ARMADO" : "OFF",
                   otaServiceStarted && wifiConnected, 150);
    drawServiceRow("LittleFS",
                   littleFsReady ? "Armazenamento interno montado" :
                   "Falha ao montar armazenamento",
                   littleFsReady ? "OK" : "ERRO",
                   littleFsReady, 194);
    drawServiceRow("Barramento I2C / IMU",
                   airMouseSensorReady ? "Sensores I2C inicializados" :
                   "Barramento ativo; IMU indisponivel",
                   i2cBusReady ? "ATIVO" : "ERRO",
                   i2cBusReady, 238);
    drawServiceRow("GPS UART1",
                   gpsFix ? "Sinal GPS com fix valido" :
                   "UART iniciado; aguardando fix",
                   gpsFix ? "FIX" : gpsServiceStarted ? "BUSCA" : "OFF",
                   gpsServiceStarted && gpsFix, 282);
    drawServiceRow("Audio I2S / codec",
                   bleepAudioReady ? "Codec de audio pronto" :
                   "Ativa ao abrir o Bleep Mixer",
                   bleepAudioReady ? "PRONTO" : "DORMENTE",
                   bleepAudioReady, 326);
    drawServiceRow("Companion do celular",
                   phoneCompanionConnected ? "Agenda e notificacoes conectadas" :
                   "Requer o app Companion Android",
                   phoneCompanionConnected ? "ONLINE" : "OFFLINE",
                   phoneCompanionConnected, 370);

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(134, 472);
    lcd.print("Toque abaixo para voltar");
  }

  void drawBoardViewer() {
    lcd.fillScreen(TFT_BLACK);
    esp_chip_info_t chipInfo;
    esp_chip_info(&chipInfo);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(114, 22);
    lcd.print("VISUALIZADOR DA PLACA");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(76, 52);
    lcd.print("ESP32-S3  |  ");
    lcd.print(chipInfo.cores);
    lcd.print(" nucleos  |  Rev ");
    lcd.print(chipInfo.revision);
    lcd.print("  |  Heap ");
    lcd.print(esp_get_free_heap_size() / 1024);
    lcd.print(" KB");

    drawBoardPinRow("Display AMOLED CO5300 / QSPI",
                    "GPIO 4-7 dados | 11 clock | 12 CS | 8 reset",
                    "ATIVO", TFT_GREEN, 77);
    drawBoardPinRow("Toque e sensores I2C",
                    "GPIO 15 SDA | GPIO 14 SCL",
                    i2cBusReady ? "ATIVO" : "ERRO",
                    i2cBusReady ? TFT_GREEN : TFT_RED, 131);
    drawBoardPinRow("Receptor GPS / UART1",
                    "GPIO 44 RX | GPIO 43 TX | 9600 baud",
                    gpsServiceStarted ? "ATIVO" : "OFF",
                    gpsServiceStarted ? TFT_GREEN : TFT_DARKGREY, 185);
    drawBoardPinRow("Audio / I2S (sob demanda)",
                    "GPIO 41 BCLK | 45 WS | 40 DOUT | 42 DIN | 16 MCLK",
                    bleepI2SStarted ? "ATIVO" : "DORMENTE",
                    bleepI2SStarted ? TFT_GREEN : TFT_ORANGE, 239);
    drawBoardPinRow("Enable do amplificador de audio",
                    "GPIO 46 - saida HIGH ao iniciar o audio",
                    bleepI2SStarted ? "ATIVO" : "DORMENTE",
                    bleepI2SStarted ? TFT_GREEN : TFT_ORANGE, 293);

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(72, 352);
    lcd.print("Enderecos I2C detectados na ultima varredura: ");
    lcd.print(i2cAddressCount);
    lcd.fillRoundRect(117, 383, 176, 44, 9, 0x2104);
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setCursor(153, 400);
    lcd.print("FAZER SCAN I2C");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(134, 472);
    lcd.print("Toque abaixo para voltar");
  }

  void handleSnakeTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
    } else if (touchY >= 34 && touchY <= 72 &&
               touchX >= 306 && touchX <= 388) {
      resetSnakeGame();
    } else if (touchY >= 330 && touchY <= 376 &&
               touchX >= 165 && touchX <= 245) {
      setSnakeDirection(0, -1);
    } else if (touchY >= 383 && touchY <= 429) {
      if (touchX >= 80 && touchX <= 160) {
        setSnakeDirection(-1, 0);
      } else if (touchX >= 165 && touchX <= 245) {
        setSnakeDirection(0, 1);
      } else if (touchX >= 250 && touchX <= 330) {
        setSnakeDirection(1, 0);
      }
    }
  }

  void handle2048Touch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
    } else if (touchY >= 34 && touchY <= 74 &&
               touchX >= 304 && touchX <= 388) {
      reset2048Game();
    } else if (touchY >= 393 && touchY <= 441) {
      if (touchX >= 22 && touchX <= 104) {
        move2048Game(0);
      } else if (touchX >= 116 && touchX <= 198) {
        move2048Game(2);
      } else if (touchX >= 210 && touchX <= 292) {
        move2048Game(3);
      } else if (touchX >= 304 && touchX <= 386) {
        move2048Game(1);
      }
    }
  }

  void handleTamagotchiTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
      return;
    }
    if (touchY < 374 || touchY > 428) return;

    int action = -1;
    if (touchX >= 7 && touchX < 107) action = 0;
    else if (touchX >= 107 && touchX < 207) action = 1;
    else if (touchX >= 207 && touchX < 307) action = 2;
    else if (touchX >= 307 && touchX <= 403) action = 3;
    if (action < 0) return;

    if (action == 0) {
      petHunger = min(100, petHunger + 25);
      petCleanliness = max(0, petCleanliness - 4);
    } else if (action == 1) {
      petHappiness = min(100, petHappiness + 20);
      petEnergy = max(0, petEnergy - 14);
      petHunger = max(0, petHunger - 5);
    } else if (action == 2) {
      petEnergy = min(100, petEnergy + 30);
      petHunger = max(0, petHunger - 4);
    } else {
      petCleanliness = min(100, petCleanliness + 35);
      petHappiness = min(100, petHappiness + 3);
    }
    petAction = action;
    petActionUntil = millis() + 1200UL;
    saveTamagotchi();
    needsRedraw = true;
  }

  void handleDiceTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
      return;
    }
    if (touchY >= 88 && touchY <= 136) {
      if (touchX >= 25 && touchX <= 135) diceFaces = 6;
      else if (touchX >= 145 && touchX <= 255) diceFaces = 12;
      else if (touchX >= 265 && touchX <= 375) diceFaces = 20;
      else return;
      startDiceRoll();
    } else if (touchY >= 166 && touchY <= 360) {
      if (touchX < 108 || touchX > 302) return;
      startDiceRoll();
    } else if (touchY >= 401 && touchY <= 449) {
      if (touchX < 122 || touchX > 288) return;
      startDiceRoll();
    } else {
      return;
    }
    needsRedraw = true;
  }

  void handleBreakoutTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
      return;
    }
    if (touchY >= 20 && touchY <= 58 &&
        touchX >= 300 && touchX <= 395) {
      resetBreakout();
    } else if (touchY >= 407 && touchY <= 449) {
      if (touchX < 140) {
        breakoutPaddleX = max(25, breakoutPaddleX - 32);
      } else if (touchX > 270) {
        breakoutPaddleX = min(305, breakoutPaddleX + 32);
      } else if (breakoutGameOver || breakoutWon) {
        resetBreakout();
      } else {
        breakoutRunning = !breakoutRunning;
        lastBreakoutUpdate = millis();
      }
    } else if (touchY >= 280 && touchY < 400) {
      breakoutPaddleX = constrain(static_cast<int>(touchX) - 40, 25, 305);
      if (breakoutGameOver || breakoutWon) resetBreakout();
    } else {
      return;
    }
    needsRedraw = true;
  }

  void handlePasswordTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      generatedPassword = "";
      passwordStatus = "";
      setScreen(STATE_MENU);
      return;
    }
    if (touchY >= 70 && touchY <= 112) {
      if (touchX >= 245 && touchX <= 295) {
        passwordLength = max(6, passwordLength - 1);
      } else if (touchX >= 315 && touchX <= 365) {
        passwordLength = min(32, passwordLength + 1);
      } else {
        return;
      }
    } else if (touchY >= 132 && touchY <= 176) {
      if (touchX >= 24 && touchX <= 194) {
        passwordIncludeUpper = !passwordIncludeUpper;
      } else if (touchX >= 208 && touchX <= 378) {
        passwordIncludeDigits = !passwordIncludeDigits;
      } else {
        return;
      }
    } else if (touchY >= 188 && touchY <= 232) {
      if (touchX >= 24 && touchX <= 194) {
        passwordIncludeLower = !passwordIncludeLower;
      } else if (touchX >= 208 && touchX <= 378) {
        passwordIncludeSymbols = !passwordIncludeSymbols;
      } else {
        return;
      }
    } else if (touchY >= 260 && touchY <= 312) {
      generatePassword();
    } else {
      return;
    }
    if (touchY < 260) {
      generatedPassword = "";
      passwordStatus = "";
    }
    needsRedraw = true;
  }

  void handleTaskManagerTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
    } else if (touchY >= 392 && touchY <= 434) {
      UBaseType_t pageCount = taskSnapshotCount == 0 ? 0 :
        (taskSnapshotCount + TASKS_PER_PAGE - 1) / TASKS_PER_PAGE;
      if (touchX >= 25 && touchX <= 135 && taskSnapshotPage > 0) {
        --taskSnapshotPage;
        needsRedraw = true;
      } else if (touchX >= 275 && touchX <= 385 &&
                 taskSnapshotPage + 1 < pageCount) {
        ++taskSnapshotPage;
        needsRedraw = true;
      }
    }
  }

  void handleBoardViewerTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_MENU);
    } else if (touchY >= 383 && touchY <= 427 &&
               touchX >= 117 && touchX <= 293) {
      scanI2CDevices();
      needsRedraw = true;
    }
  }

  void handleNotesListTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY >= 30 && touchY <= 70 &&
        touchX >= 314 && touchX <= 392) {
      for (int i = 0; i < NOTE_COUNT; ++i) {
        if (userNotes[i].isEmpty()) {
          openNoteEditor(i);
          return;
        }
      }
      noteStatus = "Limite de 8 notas atingido";
      needsRedraw = true;
      return;
    }

    if (touchY >= 80 && touchY <= 423) {
      int noteIndex = (touchY - 80) / 43;
      if (noteIndex < 0 || noteIndex >= NOTE_COUNT) return;
      if (userNotes[noteIndex].isEmpty()) {
        openNoteEditor(noteIndex);
      } else if (touchX >= 342 && touchX <= 390) {
        deleteNote(noteIndex);
      } else {
        openNoteEditor(noteIndex);
      }
      return;
    }

    if (touchY > 450) setScreen(STATE_MENU);
  }

  void handleNotesEditorTouch(uint16_t touchX, uint16_t touchY) {
    if (touchY > 450) {
      setScreen(STATE_VOICE_NOTES);
      return;
    }

    if (touchY >= 160 && touchY <= 194 &&
        touchX >= 12 && touchX <= 402) {
      int keyIndex = (touchX - 12) / 39;
      if (keyIndex < 10 && (touchX - 12) % 39 < 36) {
        static const char* const row = "qwertyuiop";
        char character[] = {row[keyIndex], '\0'};
        if (notesUppercase) character[0] -= ('a' - 'A');
        appendNoteText(character);
      }
      return;
    }
    if (touchY >= 198 && touchY <= 232 &&
        touchX >= 24 && touchX <= 384) {
      int keyIndex = (touchX - 24) / 40;
      if (keyIndex < 9 && (touchX - 24) % 40 < 36) {
        static const char* const row = "asdfghjkl";
        char character[] = {row[keyIndex], '\0'};
        if (notesUppercase) character[0] -= ('a' - 'A');
        appendNoteText(character);
      }
      return;
    }
    if (touchY >= 236 && touchY <= 270) {
      if (touchX >= 370 && touchX <= 400) {
        removeLastNoteCharacter();
      } else if (touchX >= 45 && touchX <= 333) {
        int keyIndex = (touchX - 45) / 40;
        if (keyIndex < 7 && (touchX - 45) % 40 < 36) {
          static const char* const row = "zxcvbnm";
          char character[] = {row[keyIndex], '\0'};
          if (notesUppercase) character[0] -= ('a' - 'A');
          appendNoteText(character);
        }
      }
      return;
    }
    if (touchY >= 274 && touchY <= 310) {
      if (touchX >= 20 && touchX <= 170) {
        appendNoteText(" ");
      } else if (touchX >= 174 && touchX <= 216) {
        appendNoteText(".");
      } else if (touchX >= 220 && touchX <= 262) {
        appendNoteText(",");
      } else if (touchX >= 266 && touchX <= 308) {
        appendNoteText("?");
      } else if (touchX >= 312 && touchX <= 390) {
        notesUppercase = !notesUppercase;
        needsRedraw = true;
      }
      return;
    }
    if (touchY >= 314 && touchY <= 349 &&
        touchX >= 12 && touchX <= 399) {
      static const char* const accents[] = {
        "á", "é", "í", "ó", "ú", "ã", "õ", "ç"
      };
      int keyIndex = (touchX - 12) / 49;
      if (keyIndex < 8 && (touchX - 12) % 49 < 44) {
        appendNoteText(accents[keyIndex]);
      }
      return;
    }
    if (touchY >= 355 && touchY <= 403) {
      if (touchX >= 20 && touchX <= 136) {
        noteStatus = "";
        setScreen(STATE_VOICE_NOTES);
      } else if (touchX >= 143 && touchX <= 259) {
        if (userNotes[selectedNoteIndex].isEmpty()) {
          noteDraft = "";
          noteStatus = "Texto apagado";
          needsRedraw = true;
        } else {
          deleteNote(selectedNoteIndex);
          setScreen(STATE_VOICE_NOTES);
        }
      } else if (touchX >= 266 && touchX <= 390) {
        saveNoteDraft();
      }
    }
  }

  void drawCompass() {
    lcd.fillRect(100, 150, 210, 200, TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 50);
    lcd.println("Compasso (I2C IMU)");
    lcd.drawCircle(205, 250, 80, TFT_WHITE);
    lcd.setTextSize(3);
    lcd.setCursor(190, 235);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.println("N");
  }

  void drawCalculator() {
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(125, 30);
    lcd.println("Calculadora");
    lcd.drawRect(40, 70, 330, 60, TFT_WHITE);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(60, 90);
    lcd.println("0.00");
  }

  void drawSettings() {
    focusAdd(40, 70, 330, 26);    // brilho
    focusAdd(240, 130, 160, 20);  // idioma
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 30);
    lcd.println("Configuracoes");

    lcd.setTextSize(1);
    lcd.setCursor(40, 80);
    lcd.print("Brilho: ");
    lcd.print(screenBrightness);
    lcd.print(" / 255");
    lcd.setCursor(190, 80);
    lcd.print("Toque - / +");
    lcd.setCursor(40, 108);
    lcd.print("Som (I2S): ");
    lcd.print(bleepMuted ? "MUDO " : "");
    lcd.print(soundLevel);
    lcd.println("%");
    lcd.setCursor(40, 136);
    lcd.print("Modo Economia: ");
    lcd.println(powerSavingMode ? "ATIVADO" : "DESLIGADO");
    lcd.setCursor(250, 136);
    lcd.print(tr("Idioma"));
    lcd.print(": ");
    lcd.print(appLanguage == LANG_PT ? "PT" : appLanguage == LANG_EN ? "EN" : "ES");
    lcd.setCursor(40, 164);
    lcd.print("Timeout Tela: ");
    lcd.print(screenTimeoutSeconds);
    lcd.println(" seg");

    lcd.setCursor(40, 192);
    lcd.print("Nome: ");
    lcd.print(userName);
    lcd.print(" (toque para editar)");

    String fontLabel = "Fonte: ";
    fontLabel += FONT_OPTIONS[selectedFontIndex].name;
    fontLabel += "  < / >";
    drawTypography(1, appearanceAccentColor(), TFT_BLACK, 40, 222, fontLabel.c_str());
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(40, 242);
    lcd.print(fontStatus);

    lcd.drawRoundRect(40, 265, 330, 115, 18, 0x2104);
    lcd.fillRoundRect(42, 267, 326, 111, 16, 0x1082);
    lcd.setTextSize(1);
    lcd.setTextColor(appearanceAccentColor(), 0x1082);
    lcd.setCursor(60, 285);
    lcd.print("ATUALIZACAO DE FIRMWARE");
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(60, 310);
    lcd.print("Versao atual: ");
    lcd.print(FIRMWARE_VERSION);
    lcd.setCursor(60, 332);
    lcd.print(updateStatusMessage);
    lcd.setTextColor(updateAvailable ? TFT_GREEN : TFT_YELLOW, 0x1082);
    lcd.setCursor(60, 355);
    lcd.print(updateAvailable ? "TOQUE PARA ATUALIZAR" : "TOQUE PARA VERIFICAR");

    static const char* const quickLabels[] = {
      "ENERG", "SOM", "HORA", "ALERT", "VISUAL"
    };
    static const int quickIcons[] = {7, 18, 8, 17, 9};
    static const int quickX[] = {4, 85, 166, 247, 328};
    for (int i = 0; i < 5; ++i) {
      lcd.fillRoundRect(quickX[i], 397, 78, 48, 12, 0x1082);
      lcd.drawRoundRect(quickX[i], 397, 78, 48, 12, 0x7BEF);
      drawMenuIcon(quickIcons[i], quickX[i] + 13, 421, appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(quickX[i] + 26, 417);
      lcd.print(quickLabels[i]);
    }
  }

  void drawAppearanceSettings() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(128, 27);
    lcd.println("Aparencia");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(32, 73);
    lcd.print("Cor de destaque");
    for (int i = 0; i < APPEARANCE_COLOR_COUNT; ++i) {
      int centerX = 50 + i * 62;
      lcd.drawCircle(centerX, 119, 22,
                     i == appearanceColorIndex ? TFT_WHITE : TFT_DARKGREY);
      lcd.fillCircle(centerX, 119, 16, APPEARANCE_ACCENT_COLORS[i]);
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(175, 151);
    lcd.print(APPEARANCE_COLOR_NAMES[appearanceColorIndex]);

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(32, 184);
    lcd.print("Mostrador");
    lcd.fillRoundRect(32, 201, 72, 58, 12, 0x1082);
    lcd.drawRoundRect(32, 201, 72, 58, 12, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(62, 221);
    lcd.print("<");
    lcd.fillRoundRect(112, 201, 186, 58, 12, 0x1082);
    lcd.drawRoundRect(112, 201, 186, 58, 12, 0x7BEF);
    lcd.setTextColor(appearanceAccentColor(), 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(132, 226);
    lcd.print(WATCH_FACE_STYLE_NAMES[watchFaceStyle]);
    lcd.fillRoundRect(306, 201, 72, 58, 12, 0x1082);
    lcd.drawRoundRect(306, 201, 72, 58, 12, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(336, 221);
    lcd.print(">");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(45, 277);
    lcd.print("O estilo escolhido aparece no mostrador principal.");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(32, 319);
    lcd.print("Fonte");
    lcd.fillRoundRect(32, 336, 72, 58, 12, 0x1082);
    lcd.drawRoundRect(32, 336, 72, 58, 12, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(62, 356);
    lcd.print("<");
    lcd.fillRoundRect(112, 336, 186, 58, 12, 0x1082);
    lcd.drawRoundRect(112, 336, 186, 58, 12, 0x7BEF);
    lcd.setTextColor(appearanceAccentColor(), 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(132, 361);
    lcd.print(FONT_OPTIONS[selectedFontIndex].name);
    lcd.fillRoundRect(306, 336, 72, 58, 12, 0x1082);
    lcd.drawRoundRect(306, 336, 72, 58, 12, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(336, 356);
    lcd.print(">");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(35, 463);
    lcd.print("Toque abaixo para voltar");
  }

  void drawGallery() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 40);
    lcd.println("Galeria (LittleFS)");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    if (!littleFsReady) {
      lcd.setCursor(40, 130);
      lcd.println("LittleFS indisponivel (nao montado).");
      return;
    }

    File root = LittleFS.open("/");
    if (!root || !root.isDirectory()) {
      lcd.setCursor(40, 130);
      lcd.println("Falha ao abrir diretorio LittleFS.");
      return;
    }

    int yPos = 110;
    int count = 0;
    File file = root.openNextFile();
    while (file && count < 8) {
      if (!file.isDirectory()) {
        lcd.setCursor(30, yPos);
        lcd.print(file.name());
        lcd.print(" (");
        lcd.print((unsigned long)file.size());
        lcd.println(" B)");
        yPos += 28;
        count++;
      }
      file = root.openNextFile();
    }

    if (count == 0) {
      lcd.setCursor(40, 130);
      lcd.println("Nenhum arquivo encontrado no LittleFS.");
    }
  }

  void drawAbout() {
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(130, 40);
    lcd.println("Sobre");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 130);
    lcd.println("Dispositivo: Waveshare ESP32-S3");
    lcd.setCursor(40, 170);
    lcd.println("Tela: AMOLED 2.06 (SKU: 31957)");
    lcd.setCursor(40, 210);
    lcd.println("Display: CO5300 QSPI | Touch: FT3168");
    lcd.setCursor(40, 250);
    lcd.print("Firmware instalado: v");
    lcd.println(FIRMWARE_VERSION);
    lcd.setCursor(40, 285);
    lcd.print("Estado OTA: ");
    lcd.println(updateStatusMessage);
  }

  void drawConnectivity() {
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Conectividade");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 130);
    lcd.print("WiFi Status: ");
    lcd.println(WiFi.status() == WL_CONNECTED ? "Conectado" : "Desconectado");
    lcd.setCursor(40, 170);
    lcd.print("IP Local: ");
    lcd.println(WiFi.localIP().toString());
    lcd.setCursor(40, 210);
    lcd.print("Bluetooth BLE: ");
    lcd.println("Ativo");
  }

  void drawPowerSaving() {
    drawBrightnessCtrl();
  }

  void drawBrightnessCtrl() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(92, 28);
    lcd.println("Energia e Tela");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(54, 72);
    lcd.print("Brilho");
    lcd.setTextSize(2);
    lcd.setCursor(146, 66);
    lcd.print(screenBrightness);
    lcd.print(" / 255");

    lcd.drawRoundRect(55, 103, 302, 16, 8, TFT_DARKGREY);
    int brightnessWidth = screenBrightness * 300 / 255;
    if (brightnessWidth > 0) {
      lcd.fillRoundRect(56, 104, brightnessWidth, 14, 7, appearanceAccentColor());
    }

    lcd.fillRoundRect(35, 137, 92, 54, 12, 0x1082);
    lcd.drawRoundRect(35, 137, 92, 54, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(2);
    lcd.setCursor(72, 155);
    lcd.print("-");

    lcd.fillRoundRect(160, 137, 92, 54, 12, 0x1082);
    lcd.drawRoundRect(160, 137, 92, 54, 12, TFT_YELLOW);
    lcd.setTextSize(1);
    lcd.setCursor(174, 160);
    lcd.print("PADRAO");

    lcd.fillRoundRect(285, 137, 92, 54, 12, 0x1082);
    lcd.drawRoundRect(285, 137, 92, 54, 12, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(322, 155);
    lcd.print("+");

    lcd.fillRoundRect(30, 207, 170, 58, 12, 0x1082);
    lcd.drawRoundRect(30, 207, 170, 58, 12,
                      powerSavingMode ? TFT_GREEN : TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(49, 222);
    lcd.print("Economia: ");
    lcd.println(powerSavingMode ? "ATIVA" : "INATIVA");
    lcd.setCursor(49, 242);
    lcd.print(powerSavingMode ? "Brilho limitado a 60" : "Brilho normal");

    lcd.fillRoundRect(210, 207, 170, 58, 12, 0x1082);
    lcd.drawRoundRect(210, 207, 170, 58, 12,
                      aodEnabled ? appearanceAccentColor() : TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(232, 222);
    lcd.print("AOD: ");
    lcd.println(aodEnabled ? "ATIVADO" : "DESATIVADO");
    lcd.setCursor(232, 242);
    lcd.print(aodEnabled ? "Relogio ao apagar" : "Tela apaga total");

    lcd.fillRoundRect(30, 282, 65, 48, 10, 0x1082);
    lcd.drawRoundRect(30, 282, 65, 48, 10, appearanceAccentColor());
    lcd.setTextSize(2);
    lcd.setCursor(57, 295);
    lcd.print("-");
    lcd.fillRoundRect(315, 282, 65, 48, 10, 0x1082);
    lcd.drawRoundRect(315, 282, 65, 48, 10, appearanceAccentColor());
    lcd.setCursor(342, 295);
    lcd.print("+");
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(120, 292);
    lcd.print("Timeout da tela");
    lcd.setTextSize(2);
    lcd.setCursor(165, 310);
    lcd.print(screenTimeoutSeconds);
    lcd.print(" s");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(35, 355);
    lcd.println("Brilho ajustavel em passos de 15");
    lcd.setCursor(35, 376);
    lcd.println("ECO reduz brilho para economizar energia");
    lcd.setCursor(35, 397);
    lcd.println("AOD mostra o relogio com tela apagada");
    lcd.setCursor(35, 463);
    lcd.print("Toque na borda inferior para voltar");
  }

  void initializeDateTimeDraft() {
    if (getLocalTime(&dateTimeDraft, 100)) {
      dateTimeStatus = "Relogio atual carregado";
      return;
    }

    char monthName[4] = {0};
    int day = 1;
    int year = 2026;
    int hour = 12;
    int minute = 0;
    int second = 0;
    sscanf(__DATE__, "%3s %d %d", monthName, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);

    static const char* const monthNames[12] = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    int month = 0;
    for (int i = 0; i < 12; ++i) {
      if (strcmp(monthName, monthNames[i]) == 0) {
        month = i;
        break;
      }
    }
    dateTimeDraft = {};
    dateTimeDraft.tm_year = year - 1900;
    dateTimeDraft.tm_mon = month;
    dateTimeDraft.tm_mday = day;
    dateTimeDraft.tm_hour = hour;
    dateTimeDraft.tm_min = minute;
    dateTimeDraft.tm_sec = second;
    dateTimeDraft.tm_isdst = -1;
    dateTimeStatus = "Hora aproximada; confira e salve";
  }

  void adjustDateTimeField(int field, int direction) {
    if (field == 5) {
      timezoneOffsetSeconds = constrain(
        timezoneOffsetSeconds + direction * 30 * 60,
        -12 * 3600, 14 * 3600);
      configTime(timezoneOffsetSeconds, 0,
                 "pool.ntp.org", "time.nist.gov");
      saveSettings();
      dateTimeStatus = "Fuso horario salvo";
      return;
    }

    switch (field) {
      case 0:
        dateTimeDraft.tm_year = constrain(
          dateTimeDraft.tm_year + direction, 100, 199);
        break;
      case 1:
        dateTimeDraft.tm_mon =
          (dateTimeDraft.tm_mon + direction + 12) % 12;
        break;
      case 2: {
        int month = dateTimeDraft.tm_mon;
        int year = dateTimeDraft.tm_year + 1900;
        int daysInMonth = (month == 1)
          ? (((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)
              ? 29 : 28)
          : ((month == 3 || month == 5 || month == 8 || month == 10)
              ? 30 : 31);
        dateTimeDraft.tm_mday += direction;
        if (dateTimeDraft.tm_mday > daysInMonth) dateTimeDraft.tm_mday = 1;
        if (dateTimeDraft.tm_mday < 1) dateTimeDraft.tm_mday = daysInMonth;
        break;
      }
      case 3:
        dateTimeDraft.tm_hour =
          (dateTimeDraft.tm_hour + direction + 24) % 24;
        break;
      case 4:
        dateTimeDraft.tm_min =
          (dateTimeDraft.tm_min + direction + 60) % 60;
        break;
    }

    if (field == 0 || field == 1) {
      int month = dateTimeDraft.tm_mon;
      int year = dateTimeDraft.tm_year + 1900;
      int daysInMonth = (month == 1)
        ? (((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)
            ? 29 : 28)
        : ((month == 3 || month == 5 || month == 8 || month == 10)
            ? 30 : 31);
      if (dateTimeDraft.tm_mday > daysInMonth) {
        dateTimeDraft.tm_mday = daysInMonth;
      }
    }
    dateTimeStatus = "Alteracoes pendentes";
  }

  void saveDateTimeDraft() {
    struct tm adjustedTime = dateTimeDraft;
    adjustedTime.tm_sec = 0;
    adjustedTime.tm_isdst = -1;
    time_t epoch = mktime(&adjustedTime);
    if (epoch < 946684800) {
      dateTimeStatus = "Data invalida; ajuste o ano";
      Serial.println("Relogio: data rejeitada (anterior a 2000).");
      needsRedraw = true;
      return;
    }

    struct timeval newTime;
    newTime.tv_sec = epoch;
    newTime.tv_usec = 0;
    if (settimeofday(&newTime, nullptr) != 0) {
      dateTimeStatus = "Falha ao ajustar relogio";
      Serial.println("Relogio: settimeofday falhou.");
      needsRedraw = true;
      return;
    }
    dateTimeDraft = adjustedTime;
    saveSettings();
    dateTimeStatus = "Data e hora aplicadas";
    Serial.println("Relogio: data e hora ajustadas manualmente.");
    needsRedraw = true;
  }

  void requestNtpSync() {
    if (WiFi.status() != WL_CONNECTED) {
      dateTimeStatus = "Wi-Fi desconectado; use ajuste manual";
      needsRedraw = true;
      return;
    }
    configTime(timezoneOffsetSeconds, 0,
               "pool.ntp.org", "time.nist.gov");
    dateTimeStatus = "Sincronizacao NTP solicitada";
    needsRedraw = true;
  }

  void drawDateTimeSettings() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(94, 24);
    lcd.println("Data e Hora");
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(32, 54);
    lcd.print(dateTimeStatus);

    int timezoneMinutes = timezoneOffsetSeconds / 60;
    int absoluteTimezone = abs(timezoneMinutes);
    char timezoneLabel[16];
    snprintf(timezoneLabel, sizeof(timezoneLabel), "UTC%c%02d:%02d",
             timezoneMinutes < 0 ? '-' : '+',
             absoluteTimezone / 60, absoluteTimezone % 60);
    char values[6][16];
    snprintf(values[0], sizeof(values[0]), "%04d",
             dateTimeDraft.tm_year + 1900);
    snprintf(values[1], sizeof(values[1]), "%02d",
             dateTimeDraft.tm_mon + 1);
    snprintf(values[2], sizeof(values[2]), "%02d",
             dateTimeDraft.tm_mday);
    snprintf(values[3], sizeof(values[3]), "%02d",
             dateTimeDraft.tm_hour);
    snprintf(values[4], sizeof(values[4]), "%02d",
             dateTimeDraft.tm_min);
    snprintf(values[5], sizeof(values[5]), "%s", timezoneLabel);

    static const char* const labels[6] = {
      "Ano", "Mes", "Dia", "Hora", "Minuto", "Fuso"
    };
    for (int i = 0; i < 6; ++i) {
      int y = 78 + i * 49;
      lcd.fillRoundRect(25, y, 360, 43, 10, 0x1082);
      lcd.drawRoundRect(25, y, 360, 43, 10, 0x7BEF);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(42, y + 16);
      lcd.print(labels[i]);
      lcd.setTextColor(appearanceAccentColor(), 0x1082);
      lcd.setCursor(142, y + 16);
      lcd.print(values[i]);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(246, y + 16);
      lcd.print("-");
      lcd.setCursor(320, y + 16);
      lcd.print("+");
    }

    lcd.fillRoundRect(25, 383, 175, 47, 10, 0x1082);
    lcd.drawRoundRect(25, 383, 175, 47, 10, TFT_GREEN);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(83, 401);
    lcd.print("SALVAR");

    lcd.fillRoundRect(210, 383, 175, 47, 10, 0x1082);
    lcd.drawRoundRect(210, 383, 175, 47, 10, appearanceAccentColor());
    lcd.setCursor(265, 401);
    lcd.print("SINCRONIZAR NTP");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(105, 463);
    lcd.print("Toque abaixo para voltar");
  }

  void drawSoundCtrl() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(125, 38);
    lcd.println("Som e Alertas");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(3);
    lcd.setCursor(175, 115);
    lcd.print(soundLevel);
    lcd.println("%");

    lcd.drawRoundRect(55, 190, 302, 18, 8, TFT_DARKGREY);
    int volumeWidth = soundLevel * 3;
    if (volumeWidth > 0) {
      lcd.fillRoundRect(56, 191, volumeWidth, 16, 7, appearanceAccentColor());
    }

    lcd.fillRoundRect(35, 235, 92, 65, 12, 0x1082);
    lcd.drawRoundRect(35, 235, 92, 65, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(2);
    lcd.setCursor(72, 258);
    lcd.print("-");

    lcd.fillRoundRect(160, 235, 92, 65, 12, bleepMuted ? TFT_RED : 0x1082);
    lcd.drawRoundRect(160, 235, 92, 65, 12, bleepMuted ? TFT_RED : TFT_GREEN);
    lcd.setTextColor(TFT_WHITE, bleepMuted ? TFT_RED : 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(178, 262);
    lcd.print(bleepMuted ? "MUDO" : "SOM ON");

    lcd.fillRoundRect(285, 235, 92, 65, 12, 0x1082);
    lcd.drawRoundRect(285, 235, 92, 65, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(2);
    lcd.setCursor(322, 258);
    lcd.print("+");

    lcd.fillRoundRect(85, 335, 242, 58, 14, 0x2104);
    lcd.drawRoundRect(85, 335, 242, 58, 14, TFT_MAGENTA);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setCursor(164, 361);
    lcd.print("TESTAR SOM");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(42, 418);
    lcd.print(bleepStatus);
    lcd.setCursor(42, 447);
    lcd.print("Toque na borda inferior para voltar");
  }

  void drawNotificationSettings() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(67, 38);
    lcd.println("Notificacoes");

    lcd.fillRoundRect(30, 105, 350, 78, 14, 0x1082);
    lcd.drawRoundRect(30, 105, 350, 78, 14,
                      notificationsEnabled ? TFT_GREEN : TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setTextSize(1);
    lcd.setCursor(52, 127);
    lcd.println("Notificacoes no relogio");
    lcd.setTextColor(notificationsEnabled ? TFT_GREEN : TFT_ORANGE, 0x1082);
    lcd.setCursor(52, 151);
    lcd.println(notificationsEnabled ? "ATIVADAS" : "DESATIVADAS");

    lcd.fillRoundRect(30, 200, 350, 78, 14, 0x1082);
    lcd.drawRoundRect(30, 200, 350, 78, 14,
                      notificationSoundsEnabled ? TFT_GREEN : TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(52, 222);
    lcd.println("Som para alertas");
    lcd.setTextColor(notificationSoundsEnabled ? TFT_GREEN : TFT_ORANGE, 0x1082);
    lcd.setCursor(52, 246);
    lcd.println(notificationSoundsEnabled ? "ATIVADO" : "DESATIVADO");

    lcd.fillRoundRect(85, 315, 242, 58, 14, 0x2104);
    lcd.drawRoundRect(85, 315, 242, 58, 14, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x2104);
    lcd.setCursor(156, 341);
    lcd.println("TESTAR ALERTA");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(38, 397);
    lcd.println("Recebimento do celular via BLE");
    lcd.setCursor(38, 417);
    lcd.println("ainda nao esta implementado.");
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(38, 443);
    lcd.print(notificationSettingsStatus);
  }

  void drawWeather() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 38);
    lcd.println("Clima Atual");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(52, 94);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.print(weatherFromGps ? "Local: coordenadas do GPS"
                             : "Local: Sao Paulo (fallback)");
    if (weatherHasData) {
      lcd.setTextSize(4);
      lcd.setTextColor(TFT_WHITE, TFT_BLACK);
      lcd.setCursor(112, 145);
      lcd.print(weatherTemperature, 1);
      lcd.print(" C");
      lcd.setTextSize(1);
      lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
      lcd.setCursor(74, 225);
      lcd.print(weatherDescription(weatherCode));
      lcd.setTextColor(TFT_WHITE, TFT_BLACK);
      lcd.setCursor(55, 267);
      lcd.print("Sensacao: ");
      lcd.print(weatherFeelsLike, 1);
      lcd.print(" C | Umidade: ");
      lcd.print(weatherHumidity);
      lcd.print("%");
      lcd.setCursor(55, 295);
      lcd.print("Vento: ");
      lcd.print(weatherWindSpeed, 1);
      lcd.print(" km/h");
      if (weatherLastUpdateEpoch > 0) {
        time_t updated = static_cast<time_t>(weatherLastUpdateEpoch);
        struct tm* updatedTime = localtime(&updated);
        if (updatedTime) {
          char timeLabel[20];
          strftime(timeLabel, sizeof(timeLabel), "%d/%m %H:%M", updatedTime);
          lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
          lcd.setCursor(55, 327);
          lcd.print("Atualizado: ");
          lcd.print(timeLabel);
        }
      }
    } else {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(70, 200);
      lcd.print("Sem dados meteorologicos salvos.");
    }
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(52, 390);
    lcd.print(weatherStatus);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(45, 425);
    lcd.print("Toque para atualizar | Open-Meteo");
    lcd.setCursor(158, 480);
    lcd.print("Toque abaixo para voltar");
  }

  void drawFlashlight() {
    lcd.fillScreen(TFT_WHITE);
  }

  void drawHttpClient() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Cliente HTTP / REST");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 130);
    lcd.println("Endpoint: api.ipify.org?format=json");
    lcd.setCursor(40, 170);
    lcd.println("Status Conexao: OK (200)");
    lcd.setCursor(40, 210);
    lcd.println("IP Externo: 177.185.xxx.xxx");
    lcd.setCursor(40, 250);
    lcd.println("Latencia: 38ms");
  }

  void drawHapticCtrl() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 40);
    lcd.println("Feedback Haptico");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(60, 150);
    lcd.println("Motor PWM/I2C ativado.");
    lcd.setCursor(60, 190);
    lcd.println("Padrao: Pulso Duplo (Notificacao)");
    lcd.setCursor(60, 230);
    lcd.println("Intensidade: Forte (85%)");
  }

  void drawPomodoro() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 40);
    lcd.println("Pomodoro Focus");

    lcd.setTextSize(3);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(130, 180);
    lcd.println("24:59");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(120, 250);
    lcd.println("Ciclo de Trabalho 1/4");
  }

  void drawRealCompass() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 40);
    lcd.println("Bussola Real IMU");

    lcd.drawCircle(205, 250, 90, TFT_WHITE);
    lcd.setTextSize(3);
    lcd.setCursor(190, 235);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.println("N");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(140, 360);
    lcd.println("Azimute: 45 NNE");
  }

  void drawBleMediaCtrl() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 30);
    lcd.println("Controle Celular");

    lcd.setTextSize(1);
    lcd.setTextColor(phoneCompanionConnected ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(48, 65);
    lcd.println(phoneCompanionConnected ?
      "App do celular conectado" : "Abra o app Android Companion");

    lcd.fillRoundRect(30, 94, 165, 58, 12, 0x1082);
    lcd.drawRoundRect(30, 94, 165, 58, 12, TFT_LIGHTGREY);
    lcd.fillRoundRect(215, 94, 165, 58, 12, 0x1082);
    lcd.drawRoundRect(215, 94, 165, 58, 12, TFT_LIGHTGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(88, 119);
    lcd.print("VOLUME -");
    lcd.setCursor(270, 119);
    lcd.print("VOLUME +");

    lcd.fillRoundRect(22, 174, 112, 62, 12, 0x1082);
    lcd.fillRoundRect(149, 174, 112, 62, 12, 0x1082);
    lcd.fillRoundRect(276, 174, 112, 62, 12, 0x1082);
    lcd.drawRoundRect(22, 174, 112, 62, 12, TFT_CYAN);
    lcd.drawRoundRect(149, 174, 112, 62, 12, TFT_GREEN);
    lcd.drawRoundRect(276, 174, 112, 62, 12, TFT_CYAN);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(56, 200);
    lcd.print("ANTERIOR");
    lcd.setCursor(181, 200);
    lcd.print("PLAY/PAUSA");
    lcd.setCursor(310, 200);
    lcd.print("PROXIMA");

    lcd.fillRoundRect(30, 258, 350, 60, 12, 0x1082);
    lcd.drawRoundRect(30, 258, 350, 60, 12, TFT_YELLOW);
    lcd.setCursor(145, 284);
    lcd.print("FOTO / OBTURADOR");

    lcd.fillRoundRect(30, 338, 350, 60, 12, 0x1082);
    lcd.drawRoundRect(30, 338, 350, 60, 12, TFT_ORANGE);
    lcd.setCursor(151, 364);
    lcd.print("LOCALIZAR TELEFONE");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(30, 418);
    lcd.println("Foto: celular pareado como HID; app Camera aberto.");
    lcd.setCursor(30, 438);
    lcd.println("Agenda e notificacoes sincronizam no app Android.");
    lcd.setCursor(163, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawPhoneCalendar() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(145, 28);
    lcd.println("Agenda");
    lcd.setTextSize(1);
    lcd.setTextColor(phoneCompanionConnected ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(38, 63);
    lcd.println(phoneCompanionConnected ?
      "Sincronizada pelo Android Companion" :
      "Conecte o Android Companion para sincronizar");

    if (!phoneCalendarSynced) {
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setCursor(75, 235);
      lcd.println("A agenda ainda nao foi sincronizada.");
      lcd.setCursor(78, 258);
      lcd.println("Abra o app Android e toque em Sincronizar.");
    } else if (phoneCalendarEventCount == 0) {
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setCursor(112, 240);
      lcd.println("Nenhum evento proximo.");
    } else {
      for (size_t i = 0; i < phoneCalendarEventCount; ++i) {
        int y = 91 + static_cast<int>(i) * 70;
        lcd.fillRoundRect(24, y, 362, 60, 10, 0x1082);
        lcd.drawRoundRect(24, y, 362, 60, 10, 0x39E7);
        struct tm* eventTime = localtime(&phoneCalendarEvents[i].startsAt);
        char timeLabel[24] = "Data indisponivel";
        if (eventTime) {
          strftime(timeLabel, sizeof(timeLabel), "%d/%m %H:%M", eventTime);
        }
        lcd.setTextColor(appearanceAccentColor(), 0x1082);
        lcd.setCursor(38, y + 10);
        lcd.print(timeLabel);
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setCursor(38, y + 33);
        lcd.print(phoneCalendarEvents[i].title);
      }
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(163, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawPhoneNotifications() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(99, 28);
    lcd.println("Notificacoes");
    lcd.setTextSize(1);
    lcd.setTextColor(phoneCompanionConnected ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(38, 63);
    lcd.println(phoneCompanionConnected ?
      "Recebidas do Android Companion" :
      "Conecte e autorize o acesso a notificacoes");

    if (phoneNotificationCount == 0) {
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setCursor(93, 235);
      lcd.println("Nenhuma notificacao recebida.");
    } else {
      for (size_t i = 0; i < phoneNotificationCount; ++i) {
        int y = 82 + static_cast<int>(i) * 88;
        lcd.fillRoundRect(22, y, 366, 78, 10, 0x1082);
        lcd.drawRoundRect(22, y, 366, 78, 10, 0x39E7);
        lcd.setTextColor(appearanceAccentColor(), 0x1082);
        lcd.setCursor(34, y + 9);
        lcd.print(phoneNotifications[i].app);
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setCursor(34, y + 27);
        lcd.print(phoneNotifications[i].title);
        lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
        lcd.setCursor(34, y + 47);
        lcd.print(phoneNotifications[i].body);
      }
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(163, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawHeartRateSpO2() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 40);
    lcd.println("Cardio & SpO2");

    lcd.setTextSize(3);
    lcd.setTextColor(max30102FingerPresent && measuredHeartRate > 0
                       ? TFT_WHITE : TFT_DARKGREY, TFT_BLACK);
    lcd.setCursor(78, 130);
    lcd.print("BPM: ");
    if (max30102FingerPresent && measuredHeartRate > 0) {
      lcd.print(measuredHeartRate);
    } else {
      lcd.print("--");
    }
    lcd.setCursor(78, 190);
    lcd.print("SpO2: ");
    if (max30102FingerPresent && estimatedSpO2 > 0) {
      lcd.print(estimatedSpO2);
      lcd.print("%");
    } else {
      lcd.print("--");
    }
    lcd.setTextSize(1);
    lcd.setTextColor(max30102Ready ? TFT_YELLOW : TFT_ORANGE, TFT_BLACK);
    lcd.setCursor(80, 260);
    lcd.println(max30102Status);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(43, 293);
    lcd.println("Leitura experimental; nao e dispositivo medico.");
    lcd.setCursor(55, 320);
    lcd.println("Requer MAX30102 externo em I2C 0x57.");
    lcd.setCursor(158, 480);
    lcd.print("Toque abaixo para voltar");
  }

  void drawGpsTracker() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(64, 24);
    lcd.println("Rastreador de Satelites");

    bool satelliteDataFresh = gpsLastSatelliteUpdate != 0 &&
      millis() - gpsLastSatelliteUpdate <= 10000UL;
    size_t satelliteCount = satelliteDataFresh ? gpsSatelliteCount : 0;
    size_t pageCount = (satelliteCount + 11) / 12;
    if (pageCount == 0) pageCount = 1;
    if (gpsSatellitePage >= pageCount) gpsSatellitePage = pageCount - 1;

    lcd.setTextSize(1);
    lcd.setTextColor(gpsFix ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
    lcd.setCursor(24, 65);
    lcd.print(gpsFix ? "FIX valido" : "Sem fix GPS");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(220, 65);
    lcd.print("Visiveis: ");
    lcd.print(satelliteCount);
    lcd.print("  Em uso: ");
    lcd.print(gpsSatellites);

    if (satelliteCount == 0) {
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(85, 220);
      lcd.println("Aguardando sentencas NMEA GSV...");
      lcd.setCursor(75, 246);
      lcd.println("Verifique antena, TX e GPIO44.");
    } else {
      const size_t firstSatellite = gpsSatellitePage * 12;
      const size_t endSatellite =
        min(satelliteCount, firstSatellite + static_cast<size_t>(12));
      for (size_t index = firstSatellite; index < endSatellite; ++index) {
        size_t localIndex = index - firstSatellite;
        int x = 18 + static_cast<int>(localIndex % 2) * 194;
        int y = 96 + static_cast<int>(localIndex / 2) * 52;
        lcd.fillRoundRect(x, y, 184, 46, 7, 0x1082);
        lcd.drawRoundRect(x, y, 184, 46, 7, 0x39E7);
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setCursor(x + 8, y + 8);
        lcd.print(gpsSatelliteSystems[index]);
        lcd.print(gpsSatelliteIds[index]);
        lcd.setCursor(x + 62, y + 8);
        lcd.print("EL ");
        lcd.print(gpsSatelliteElevations[index]);
        lcd.print(" AZ ");
        lcd.print(gpsSatelliteAzimuths[index]);

        lcd.setCursor(x + 8, y + 29);
        lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
        lcd.print("SNR");
        int signal = gpsSatelliteSnr[index];
        uint16_t signalColor = signal >= 30 ? TFT_GREEN :
          (signal >= 15 ? TFT_YELLOW : TFT_RED);
        lcd.drawRoundRect(x + 38, y + 27, 105, 12, 4, 0x7BEF);
        int barWidth = min(50, signal) * 2;
        if (barWidth > 0) {
          lcd.fillRoundRect(x + 40, y + 29, barWidth, 8, 3, signalColor);
        }
        lcd.setTextColor(TFT_WHITE, 0x1082);
        lcd.setCursor(x + 148, y + 29);
        if (signal > 0) {
          lcd.print(signal);
        } else {
          lcd.print("--");
        }
      }
    }

    if (pageCount > 1) {
      lcd.drawRoundRect(22, 420, 78, 40, 8, TFT_DARKGREY);
      lcd.setTextColor(gpsSatellitePage > 0 ? TFT_WHITE : TFT_DARKGREY,
                       TFT_BLACK);
      lcd.setCursor(55, 436);
      lcd.print("<");
      lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      lcd.setCursor(160, 436);
      lcd.print(gpsSatellitePage + 1);
      lcd.print("/");
      lcd.print(pageCount);
      lcd.drawRoundRect(310, 420, 78, 40, 8, TFT_DARKGREY);
      lcd.setTextColor(gpsSatellitePage + 1 < pageCount ?
                         TFT_WHITE : TFT_DARKGREY, TFT_BLACK);
      lcd.setCursor(344, 436);
      lcd.print(">");
    }
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(45, 480);
    lcd.println("GPS NMEA 9600 baud | toque abaixo para voltar");
  }

  bool initializeAirMouseSensor() {
    if (!airMouseImu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
      Serial.println("Air Mouse: QMI8658 nao encontrado no endereco 0x6B.");
      return false;
    }
    accelerometerReady =
      airMouseImu.configAccelerometer(
        SensorQMI8658::ACC_RANGE_4G,
        SensorQMI8658::ACC_ODR_125Hz,
        SensorQMI8658::LPF_MODE_0) &&
      airMouseImu.enableAccelerometer();
    bool gyroscopeReady = airMouseImu.configGyroscope(
          SensorQMI8658::GYR_RANGE_256DPS,
          SensorQMI8658::GYR_ODR_224_2Hz,
          SensorQMI8658::LPF_MODE_0) != 0
      ? false
      : airMouseImu.enableGyroscope();
    if (!accelerometerReady) {
      Serial.println("Fitness: falha ao configurar o acelerometro QMI8658.");
    }
    if (!gyroscopeReady) {
      Serial.println("Air Mouse: falha ao configurar o giroscopio QMI8658.");
    } else {
      Serial.println("Air Mouse: giroscopio QMI8658 pronto.");
    }
    return gyroscopeReady;
  }

  void sendAirMouseReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
    if (!airMouseClientConnected || !bleHidDevice) return;
    AirMouseReport report = {buttons, x, y, wheel};
    airMouseInputReport.setValue(
      reinterpret_cast<uint8_t*>(&report), sizeof(report));
    airMouseInputReport.notify();
  }

  void sendConsumerControl(uint16_t usage) {
    if (!airMouseClientConnected || !mediaInputReport) return;
    mediaInputReport.setValue(
      reinterpret_cast<const uint8_t*>(&usage), sizeof(usage));
    mediaInputReport.notify();
    activeConsumerUsage = usage;
    consumerUsageReleaseAt = usage == 0 ? 0 : millis() + 55UL;
  }

  void sendPhoneCompanionCommand(const char* command) {
    if (!phoneCompanionConnected || !phoneBleTxCharacteristic) return;
    String message = "CMD|";
    message += command;
    message += '\n';
    phoneBleTxCharacteristic.setValue(message);
    phoneBleTxCharacteristic.notify();
  }

  String decodePhoneField(const String& encoded) {
    String decoded;
    decoded.reserve(encoded.length());
    for (size_t i = 0; i < encoded.length(); ++i) {
      if (encoded[i] == '+') {
        decoded += ' ';
      } else if (encoded[i] == '%' && i + 2 < encoded.length()) {
        char hex[3] = {encoded[i + 1], encoded[i + 2], '\0'};
        char* end = nullptr;
        long value = strtol(hex, &end, 16);
        if (end && *end == '\0') {
          decoded += static_cast<char>(value);
          i += 2;
          continue;
        }
      }
      decoded += encoded[i];
    }
    return decoded;
  }

  void processPhoneBleInput() {
    if (!phoneBleInputQueue) return;
    PhoneBleLine message = {};
    while (xQueueReceive(phoneBleInputQueue, &message, 0) == pdTRUE) {
      String line(message.data);
      if (line == "APP|HELLO") {
        phoneCompanionConnected = true;
        needsRedraw = true;
      } else if (line == "APP|BYE") {
        phoneCompanionConnected = false;
        needsRedraw = true;
      } else if (line.startsWith("WIFI|")) {
        int passwordSeparator = line.indexOf('|', 5);
        if (passwordSeparator > 5) {
          String ssid = decodePhoneField(line.substring(5, passwordSeparator));
          String password = decodePhoneField(line.substring(passwordSeparator + 1));
          if (!ssid.isEmpty() && ssid.length() <= 32 &&
              password.length() <= 63) {
            preferences.putString("wifi_ssid", ssid);
            preferences.putString("wifi_password", password);
            WiFi.mode(WIFI_STA);
            WiFi.disconnect();
            WiFi.begin(ssid.c_str(), password.c_str());
            appStoreStatus = "Conectando ao Wi-Fi...";
            needsRedraw = true;
            Serial.printf("Wi-Fi: credenciais recebidas para %s.\n",
                          ssid.c_str());
          }
        }
      } else if (line == "CAL|CLEAR") {
        phoneCalendarEventCount = 0;
        phoneCalendarSynced = false;
      } else if (line == "CAL|DONE") {
        phoneCalendarSynced = true;
        needsRedraw = true;
      } else if (line.startsWith("CAL|")) {
        int separator = line.indexOf('|', 4);
        if (separator <= 4 || phoneCalendarEventCount >= PHONE_EVENT_COUNT) {
          continue;
        }
        String epochText = line.substring(4, separator);
        time_t startsAt = static_cast<time_t>(strtoll(
          epochText.c_str(), nullptr, 10));
        if (startsAt <= 0) continue;
        phoneCalendarEvents[phoneCalendarEventCount].startsAt = startsAt;
        phoneCalendarEvents[phoneCalendarEventCount].title =
          decodePhoneField(line.substring(separator + 1));
        ++phoneCalendarEventCount;
      } else if (line.startsWith("VOICE|OPEN|")) {
        String target = line.substring(11);
        if (target == "WEATHER") setScreen(STATE_WEATHER);
        else if (target == "STEPS") setScreen(STATE_STEP_COUNTER);
        else if (target == "HEALTH") setScreen(STATE_HEARTRATE_SPO2);
        else if (target == "SLEEP") setScreen(STATE_SLEEP_MONITOR);
        else if (target == "TUNER") setScreen(STATE_INSTRUMENT_TUNER);
        else continue;
        voiceAssistantStatus = "Comando recebido do celular.";
        needsRedraw = true;
      } else if (line == "TUNE|STOP") {
        tunerFrequencyHz = 0;
        tunerNote = "--";
        tunerStatus = "Afinador parado";
        needsRedraw = true;
      } else if (line.startsWith("TUNE|")) {
        int frequencyEnd = line.indexOf('|', 5);
        int noteEnd = frequencyEnd < 0 ? -1
                                       : line.indexOf('|', frequencyEnd + 1);
        if (frequencyEnd <= 5 || noteEnd <= frequencyEnd + 1) continue;
        int frequency = line.substring(5, frequencyEnd).toInt();
        int cents = line.substring(noteEnd + 1).toInt();
        String note = line.substring(frequencyEnd + 1, noteEnd);
        if (frequency < 50 || frequency > 1200 ||
            note.length() > 3 || cents < -100 || cents > 100) {
          continue;
        }
        tunerFrequencyHz = frequency;
        tunerNote = note;
        tunerCents = cents;
        tunerStatus = "Microfone do celular";
        needsRedraw = true;
      } else if (line.startsWith("NOTIF|")) {
        int appEnd = line.indexOf('|', 6);
        int titleEnd = appEnd < 0 ? -1 : line.indexOf('|', appEnd + 1);
        if (appEnd < 0 || titleEnd < 0) continue;
        size_t count = min(phoneNotificationCount,
                           PHONE_NOTIFICATION_COUNT - 1);
        for (size_t i = count; i > 0; --i) {
          phoneNotifications[i] = phoneNotifications[i - 1];
        }
        phoneNotifications[0].app =
          decodePhoneField(line.substring(6, appEnd));
        phoneNotifications[0].title =
          decodePhoneField(line.substring(appEnd + 1, titleEnd));
        phoneNotifications[0].body =
          decodePhoneField(line.substring(titleEnd + 1));
        if (phoneNotificationCount < PHONE_NOTIFICATION_COUNT) {
          ++phoneNotificationCount;
        }
        needsRedraw = true;
      }
    }
  }

  void updateAirMouse(unsigned long now) {
    if (airMouseClickReleaseAt != 0 &&
        static_cast<int32_t>(now - airMouseClickReleaseAt) >= 0) {
      airMouseButtons = 0;
      airMouseClickReleaseAt = 0;
      sendAirMouseReport(0, 0, 0, 0);
    }
    if (consumerUsageReleaseAt != 0 &&
        static_cast<int32_t>(now - consumerUsageReleaseAt) >= 0) {
      sendConsumerControl(0);
    }
    if (!airMouseEnabled || currentScreen != STATE_AIR_MOUSE ||
        !airMouseSensorReady || !airMouseClientConnected ||
        now - airMouseLastSampleMillis < 20UL) {
      return;
    }

    float gyroX;
    float gyroY;
    float gyroZ;
    if (!airMouseImu.getGyroscope(gyroX, gyroY, gyroZ)) return;
    if (airMouseLastSampleMillis == 0) {
      airMouseLastSampleMillis = now;
      return;
    }

    float elapsedSeconds =
      static_cast<float>(now - airMouseLastSampleMillis) / 1000.0f;
    airMouseLastSampleMillis = now;
    if (elapsedSeconds > 0.1f) return;

    airMouseLastSampleX = gyroZ;
    airMouseLastSampleY = gyroX;
    if (fabsf(gyroZ) < 2.0f) gyroZ = 0.0f;
    if (fabsf(gyroX) < 2.0f) gyroX = 0.0f;

    airMouseRemainderX += gyroZ * elapsedSeconds * airMouseSensitivity;
    airMouseRemainderY -= gyroX * elapsedSeconds * airMouseSensitivity;
    int movementX = static_cast<int>(airMouseRemainderX);
    int movementY = static_cast<int>(airMouseRemainderY);
    int8_t reportX = constrain(movementX, -127, 127);
    int8_t reportY = constrain(movementY, -127, 127);
    airMouseRemainderX -= reportX;
    airMouseRemainderY -= reportY;
    if (reportX != 0 || reportY != 0) {
      sendAirMouseReport(airMouseButtons, reportX, reportY, 0);
    }
  }

  void drawAirMouse() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(145, 28);
    lcd.println("Air Mouse");

    lcd.setTextSize(1);
    lcd.setTextColor(airMouseClientConnected ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(34, 72);
    lcd.print("Bluetooth: ");
    lcd.println(airMouseClientConnected ? "conectado" : "aguardando pareamento");
    lcd.setTextColor(airMouseSensorReady ? TFT_GREEN : TFT_RED, TFT_BLACK);
    lcd.setCursor(34, 95);
    lcd.print("Sensor QMI8658: ");
    lcd.println(airMouseSensorReady ? "pronto" : "indisponivel");

    uint16_t toggleColor = airMouseEnabled ? TFT_GREEN : 0x7BEF;
    lcd.fillRoundRect(95, 122, 220, 68, 20, 0x1082);
    lcd.drawRoundRect(95, 122, 220, 68, 20, toggleColor);
    lcd.setTextColor(toggleColor, 0x1082);
    lcd.setTextSize(2);
    lcd.setCursor(139, 148);
    lcd.println(airMouseEnabled ? "PAUSAR" : "INICIAR");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(42, 218);
    lcd.print("Sensibilidade: ");
    lcd.print(airMouseSensitivity, 1);
    lcd.drawRoundRect(37, 235, 82, 42, 10, TFT_LIGHTGREY);
    lcd.setCursor(73, 251);
    lcd.print("-");
    lcd.drawRoundRect(291, 235, 82, 42, 10, TFT_LIGHTGREY);
    lcd.setCursor(327, 251);
    lcd.print("+");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(42, 296);
    lcd.print("Movimento gZ/gX: ");
    lcd.print(airMouseLastSampleX, 1);
    lcd.print(" / ");
    lcd.println(airMouseLastSampleY, 1);

    lcd.fillRoundRect(22, 333, 176, 58, 12, 0x1082);
    lcd.drawRoundRect(22, 333, 176, 58, 12, TFT_GREEN);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(74, 357);
    lcd.print("CLIQUE ESQ.");
    lcd.fillRoundRect(212, 333, 176, 58, 12, 0x1082);
    lcd.drawRoundRect(212, 333, 176, 58, 12, TFT_ORANGE);
    lcd.setCursor(263, 357);
    lcd.print("CLIQUE DIR.");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(32, 419);
    lcd.println("Pareie \"Smartwatch_OS_V4\" nas configuracoes Bluetooth.");
    lcd.setCursor(45, 445);
    lcd.println("Ative o mouse e mova o pulso para controlar o cursor.");
    lcd.setCursor(166, 480);
    lcd.println("Toque para voltar");
  }

  bool writeBleepCodecRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(0x18);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }

  bool initializeBleepAudio() {
    if (bleepAudioReady) {
      return true;
    }

    pinMode(46, OUTPUT);
    digitalWrite(46, HIGH);
    if (!bleepI2SStarted) {
      bleepI2S.setPins(41, 45, 40, 42, 16);
      if (!bleepI2S.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT,
                          I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) {
        bleepStatus = "Falha ao iniciar I2S";
        Serial.println("Bleep Mixer: falha ao iniciar o barramento I2S.");
        return false;
      }
      bleepI2SStarted = true;
    }

    static const uint8_t codecSetup[][2] = {
      {0x00, 0x1F}, {0x00, 0x00}, {0x00, 0x80},
      {0x01, 0x3F}, {0x02, 0x00}, {0x03, 0x10},
      {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03},
      {0x07, 0x00}, {0x08, 0xFF}, {0x09, 0x0C},
      {0x0A, 0x0C}, {0x0D, 0x01}, {0x0E, 0x02},
      {0x12, 0x00}, {0x13, 0x10}, {0x14, 0x1A},
      {0x1C, 0x6A}, {0x37, 0x08}
    };

    for (size_t i = 0; i < sizeof(codecSetup) / sizeof(codecSetup[0]); ++i) {
      if (!writeBleepCodecRegister(codecSetup[i][0], codecSetup[i][1])) {
        bleepStatus = "Codec ES8311 indisponivel";
        Serial.println("Bleep Mixer: nao foi possivel configurar o codec ES8311.");
        return false;
      }
    }

    uint8_t codecVolume = soundLevel == 0
      ? 0
      : static_cast<uint8_t>((soundLevel * 256 / 100) - 1);
    if (!writeBleepCodecRegister(0x32, codecVolume)) {
      bleepStatus = "Falha ao ajustar volume";
      Serial.println("Bleep Mixer: falha ao ajustar o volume do ES8311.");
      return false;
    }

    bleepAudioReady = true;
    bleepStatus = "Audio ES8311 pronto";
    return true;
  }

  void playBleepTone(uint16_t frequency) {
    if (bleepMuted || soundLevel == 0) {
      bleepStatus = "Audio silenciado";
      needsRedraw = true;
      return;
    }
    if (!initializeBleepAudio()) {
      needsRedraw = true;
      return;
    }
    uint8_t codecVolume = static_cast<uint8_t>((soundLevel * 256 / 100) - 1);
    if (!writeBleepCodecRegister(0x32, codecVolume)) {
      bleepStatus = "Falha ao ajustar volume";
      Serial.println("Bleep Mixer: falha ao ajustar o volume do ES8311.");
      needsRedraw = true;
      return;
    }

    uint32_t totalFrames = 16000UL * 140UL / 1000UL;
    uint32_t frame = 0;
    int16_t samples[256 * 2];
    float phase = 0.0f;
    float phaseStep = 2.0f * PI * frequency / 16000.0f;
    int amplitude = 8000 * soundLevel / 100;
    while (frame < totalFrames) {
      size_t frames = min(static_cast<uint32_t>(256), totalFrames - frame);
      for (size_t i = 0; i < frames; ++i) {
        int16_t sample = static_cast<int16_t>(sin(phase) * amplitude);
        samples[i * 2] = sample;
        samples[i * 2 + 1] = sample;
        phase += phaseStep;
        if (phase >= 2.0f * PI) {
          phase -= 2.0f * PI;
        }
      }

      size_t byteCount = frames * 2 * sizeof(int16_t);
      const uint8_t* chunk = reinterpret_cast<const uint8_t*>(samples);
      size_t sent = 0;
      int idleRounds = 0;
      // write() pode aceitar so parte do bloco quando o DMA esta cheio: reenvia o resto.
      while (sent < byteCount && idleRounds < 50) {
        size_t written = bleepI2S.write(chunk + sent, byteCount - sent);
        if (written == 0) {
          ++idleRounds;
          delay(2);
        } else {
          sent += written;
          idleRounds = 0;
        }
      }
      if (sent != byteCount) {
        bleepStatus = "Falha ao enviar audio";
        Serial.printf("Bleep Mixer: envio de audio incompleto (%u de %u bytes).\n",
                      static_cast<unsigned>(sent), static_cast<unsigned>(byteCount));
        needsRedraw = true;
        return;
      }
      frame += frames;
    }

    bleepStatus = String("Tom ") + frequency + " Hz";
    needsRedraw = true;
  }

  void scanI2CDevices() {
    i2cAddressCount = 0;
    i2cScanOverflow = false;
    for (uint8_t address = 0x08; address <= 0x77; ++address) {
      Wire.beginTransmission(address);
      if (Wire.endTransmission() == 0) {
        if (i2cAddressCount < sizeof(i2cAddresses)) {
          i2cAddresses[i2cAddressCount++] = address;
        } else {
          i2cScanOverflow = true;
        }
      }
    }
    Serial.printf("Scanner I2C: %u endereco(s) detectado(s)%s.\n",
                  static_cast<unsigned int>(i2cAddressCount),
                  i2cScanOverflow ? " (lista cheia)" : "");
  }

  bool isValidAppId(const String& appId) {
    if (appId.isEmpty() || appId.length() > 24) {
      return false;
    }
    for (size_t i = 0; i < appId.length(); ++i) {
      char character = appId[i];
      if (!((character >= 'a' && character <= 'z') ||
            (character >= '0' && character <= '9') ||
            character == '-')) {
        return false;
      }
    }
    return true;
  }

  bool validateAppManifest(JsonDocument& manifest, const String& expectedId) {
    String manifestId = manifest["id"] | "";
    String name = manifest["name"] | "";
    String version = manifest["version"] | "";
    String description = manifest["description"] | "";
    String kind = manifest["kind"] | "";
    if ((manifest["api"] | 0) != 1 ||
        !isValidAppId(manifestId) ||
        manifestId != expectedId ||
        name.isEmpty() || name.length() > 32 ||
        version.isEmpty() || version.length() > 16 ||
        description.length() > 64) {
      return false;
    }
    if (kind == "card" || kind == "miniapp") {
      if (!manifest["title"].is<const char*>() ||
          !manifest["lines"].is<JsonArray>()) {
        return false;
      }
      String title = manifest["title"] | "";
      JsonArray lines = manifest["lines"].as<JsonArray>();
      if (title.isEmpty() || title.length() > 32 || lines.size() > 6) {
        return false;
      }
      for (JsonVariant line : lines) {
        if (!line.is<const char*>() ||
            String(line.as<const char*>()).length() > 48) {
          return false;
        }
      }
      if (kind == "miniapp") {
        String target = manifest["target"] | "";
        return target == "weather" || target == "steps" ||
               target == "health" || target == "sleep" ||
               target == "workout" || target == "voice" ||
               target == "tuner";
      }
      return true;
    }
    if (kind == "builtin") {
      String target = manifest["target"] | "";
      return target == "bleep" || target == "gps" || target == "i2c";
    }
    if (kind == "theme") {
      int accent = manifest["accent"] | -1;
      int wallpaper = manifest["wallpaper"] | -1;
      return accent >= 0 && accent < APPEARANCE_COLOR_COUNT &&
             wallpaper >= 0 && wallpaper < WALLPAPER_COUNT;
    }
    if (kind == "font") {
      String asset = manifest["asset"] | "";
      String digest = manifest["sha256"] | "";
      if (digest.length() != 64) return false;
      for (size_t i = 0; i < digest.length(); ++i) {
        char character = digest[i];
        if (!((character >= '0' && character <= '9') ||
              (character >= 'a' && character <= 'f') ||
              (character >= 'A' && character <= 'F'))) {
          return false;
        }
      }
      return asset.length() > 0 && asset.length() <= 48 &&
             asset.endsWith(".ttf") && asset.indexOf('/') < 0;
    }
    return false;
  }

  void refreshAppCatalogFromNetwork() {
    if (WiFi.status() != WL_CONNECTED) {
      appStoreStatus = "Wi-Fi desconectado";
      return;
    }
    if (!ensureTlsTime()) {
      appStoreStatus = "Falha na hora do sistema";
      return;
    }
    appStoreStatus = "Baixando catalogo...";
    needsRedraw = true;

    String catalogUrl = "https://raw.githubusercontent.com/";
    catalogUrl += GITHUB_OWNER;
    catalogUrl += "/";
    catalogUrl += GITHUB_REPOSITORY;
    catalogUrl += "/";
    catalogUrl += APP_CATALOG_BRANCH;
    catalogUrl += APP_CATALOG_PATH;
    catalogUrl += "index.json";

    WiFiClientSecure secureClient;
    configureTrustedTls(secureClient);
    secureClient.setTimeout(10000);
    HTTPClient http;
    http.setTimeout(10000);
    http.begin(secureClient, catalogUrl);
    http.addHeader("User-Agent", "Smartwatch-OS");

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
      appStoreStatus = "Catalogo remoto indisponivel";
      http.end();
      return;
    }
    if (http.getSize() <= 0 || http.getSize() > 4096) {
      appStoreStatus = "Indice remoto muito grande";
      http.end();
      return;
    }

    JsonDocument index;
    DeserializationError error = deserializeJson(index, http.getStream());
    http.end();
    if (error || (index["api"] | 0) != 1 ||
        !index["packages"].is<JsonArray>()) {
      appStoreStatus = "Indice remoto invalido";
      return;
    }

    JsonArray packageFiles = index["packages"].as<JsonArray>();
    size_t downloaded = 0;
    size_t processed = 0;
    size_t failures = 0;
    for (JsonVariant packageValue : packageFiles) {
      if (processed >= APP_PACKAGE_LIMIT) {
        break;
      }
      if (!packageValue.is<const char*>()) continue;
      String packageFileName = packageValue.as<const char*>();
      if (packageFileName.isEmpty() ||
          packageFileName.length() > 48 ||
          packageFileName.indexOf('/') >= 0 ||
          !packageFileName.endsWith(".json")) {
        continue;
      }
      ++processed;

      String manifestUrl = "https://raw.githubusercontent.com/";
      manifestUrl += GITHUB_OWNER;
      manifestUrl += "/";
      manifestUrl += GITHUB_REPOSITORY;
      manifestUrl += "/";
      manifestUrl += APP_CATALOG_BRANCH;
      manifestUrl += APP_CATALOG_PATH;
      manifestUrl += packageFileName;

      WiFiClientSecure manifestClient;
      configureTrustedTls(manifestClient);
      manifestClient.setTimeout(10000);
      HTTPClient manifestHttp;
      manifestHttp.setTimeout(10000);
      manifestHttp.begin(manifestClient, manifestUrl);
      manifestHttp.addHeader("User-Agent", "Smartwatch-OS");

      int manifestCode = manifestHttp.GET();
      if (manifestCode != HTTP_CODE_OK ||
          manifestHttp.getSize() <= 0 ||
          manifestHttp.getSize() > 2048) {
        manifestHttp.end();
        ++failures;
        continue;
      }

      size_t contentLength = static_cast<size_t>(manifestHttp.getSize());
      String temporaryPath = "/apps/catalog/" + packageFileName + ".tmp";
      File destination = LittleFS.open(temporaryPath, "w");
      if (!destination) {
        manifestHttp.end();
        appStoreStatus = "Sem espaco para catalogo";
        ++failures;
        continue;
      }
      WiFiClient* stream = manifestHttp.getStreamPtr();
      uint8_t buffer[256];
      bool copied = true;
      size_t written = 0;
      while (written < contentLength) {
        size_t chunkSize = min(sizeof(buffer), contentLength - written);
        size_t bytesRead = stream->readBytes(buffer, chunkSize);
        if (bytesRead == 0) {
          copied = false;
          break;
        }
        written += bytesRead;
        if (destination.write(buffer, bytesRead) != bytesRead) {
          copied = false;
          break;
        }
        reportAppDownloadProgress("Catalogo", written, contentLength);
      }
      destination.close();
      manifestHttp.end();
      if (!copied || written != contentLength) {
        LittleFS.remove(temporaryPath);
        ++failures;
        continue;
      }

      File manifestFile = LittleFS.open(temporaryPath, "r");
      JsonDocument manifest;
      bool manifestValid = false;
      if (manifestFile) {
        manifestValid = !deserializeJson(manifest, manifestFile);
      }
      if (manifestFile) manifestFile.close();
      String appId = manifest["id"] | "";
      if (!manifestValid || !validateAppManifest(manifest, appId)) {
        LittleFS.remove(temporaryPath);
        ++failures;
        continue;
      }

      String destinationPath = "/apps/catalog/" + appId + ".json";
      if (commitLittleFsFile(temporaryPath, destinationPath)) {
        ++downloaded;
      } else {
        appStoreStatus = "Falha ao salvar catalogo";
        ++failures;
      }
    }

    if (failures > 0) {
      appStoreStatus = "Falha em " + String(failures) + " pacote(s)";
    } else {
      appStoreStatus = downloaded > 0
        ? "Catalogo atualizado"
        : "Catalogo sem alteracoes";
    }
    finishAppDownload();
  }

  void loadAppCatalog() {
    appPackageCount = 0;
    appStoreEnteredAt = millis();
    appStorePulseRow = -1;
    appStoreAnimationUntil = millis() + 300;
    appStoreStatus = "Atualizando catalogo...";
    refreshAppCatalogFromNetwork();
    String catalogStatus = appStoreStatus;
    File catalogDirectory = LittleFS.open("/apps/catalog");
    if (!catalogDirectory || !catalogDirectory.isDirectory()) {
      appStoreStatus = "Catalogo nao encontrado";
      Serial.println("App Store: diretorio /apps/catalog indisponivel.");
      return;
    }

    File packageFile = catalogDirectory.openNextFile();
    while (packageFile && appPackageCount < APP_PACKAGE_LIMIT) {
      if (!packageFile.isDirectory()) {
        String catalogPath = packageFile.name();
        if (!catalogPath.startsWith("/")) {
          catalogPath = "/apps/catalog/" + catalogPath;
        }

        if (packageFile.size() <= 2048) {
          JsonDocument manifest;
          DeserializationError error = deserializeJson(manifest, packageFile);
          if (!error) {
            String appId = manifest["id"] | "";
            if (validateAppManifest(manifest, appId)) {
              AppPackageEntry& entry = appPackages[appPackageCount++];
              entry.id = appId;
              entry.name = manifest["name"] | appId;
              entry.version = manifest["version"] | "0";
              entry.description = manifest["description"] | "";
              entry.kind = manifest["kind"] | "";
              entry.catalogPath = catalogPath;
              entry.installed = LittleFS.exists(
                (String("/apps/installed/") + appId + ".json").c_str());
            }
          } else {
            Serial.printf("App Store: manifesto invalido (%s).\n",
                          catalogPath.c_str());
          }
        } else {
          Serial.printf("App Store: manifesto excede o limite (%s).\n",
                        catalogPath.c_str());
        }
      }
      packageFile.close();
      packageFile = catalogDirectory.openNextFile();
    }
    catalogDirectory.close();
    size_t storePageCount = (appPackageCount + 2) / 3;
    if (storePageCount == 0) appStorePage = 0;
    else if (appStorePage >= storePageCount) appStorePage = storePageCount - 1;
    size_t installedCount = 0;
    for (size_t i = 0; i < appPackageCount; ++i) {
      if (appPackages[i].installed) ++installedCount;
    }
    size_t installedPageCount = (installedCount + 2) / 3;
    if (installedPageCount == 0) installedAppsPage = 0;
    else if (installedAppsPage >= installedPageCount) {
      installedAppsPage = installedPageCount - 1;
    }
    appStoreStatus = catalogStatus;
    if (appPackageCount > 0) {
      appStoreStatus += " | " + String(appPackageCount) + " itens";
    }
  }

  void openAppCatalogScreen(AppState screen) {
    if (screen != STATE_APP_STORE && screen != STATE_INSTALLED_APPS) return;
    if (!littleFsReady) {
      appPackageCount = 0;
      appStoreStatus = "LittleFS indisponivel";
      setScreen(screen);
      needsRedraw = true;
      return;
    }
    appPackageCount = 0;
    appStoreStatus = WiFi.status() == WL_CONNECTED
      ? "Conectando ao catalogo..."
      : "Wi-Fi desconectado; usando catalogo salvo";
    appStoreDownloadActive = false;
    appStoreEnteredAt = millis();
    setScreen(screen);
    renderCurrentScreen();
    loadAppCatalog();
    needsRedraw = true;
  }

  void installAppPackage(size_t packageIndex) {
    if (packageIndex >= appPackageCount) {
      appStoreStatus = "Pacote invalido";
      needsRedraw = true;
      return;
    }
    AppPackageEntry& entry = appPackages[packageIndex];
    File source = LittleFS.open(entry.catalogPath, "r");
    if (!source || source.size() > 2048) {
      if (source) source.close();
      appStoreStatus = "Falha ao abrir pacote";
      needsRedraw = true;
      return;
    }

    JsonDocument manifest;
    DeserializationError error = deserializeJson(manifest, source);
    source.close();
    if (error || !validateAppManifest(manifest, entry.id)) {
      appStoreStatus = "Pacote invalido ou API incompativel";
      Serial.printf("App Store: pacote %s rejeitado.\n", entry.id.c_str());
      needsRedraw = true;
      return;
    }

    String kind = manifest["kind"] | "";
    if (kind == "font") {
      if (WiFi.status() != WL_CONNECTED) {
        appStoreStatus = "Wi-Fi desconectado";
        needsRedraw = true;
        return;
      }
      if (!ensureTlsTime()) {
        appStoreStatus = "Falha na hora do sistema";
        needsRedraw = true;
        return;
      }
      String asset = manifest["asset"] | "";
      String expectedDigest = manifest["sha256"] | "";
      expectedDigest.toLowerCase();
      String fontUrl = "https://raw.githubusercontent.com/";
      fontUrl += GITHUB_OWNER;
      fontUrl += "/";
      fontUrl += GITHUB_REPOSITORY;
      fontUrl += "/";
      fontUrl += APP_CATALOG_BRANCH;
      fontUrl += "/data/fonts/";
      fontUrl += asset;

      WiFiClientSecure fontClient;
      configureTrustedTls(fontClient);
      fontClient.setTimeout(15000);
      HTTPClient fontHttp;
      fontHttp.setTimeout(15000);
      fontHttp.begin(fontClient, fontUrl);
      fontHttp.addHeader("User-Agent", "Smartwatch-OS");
      int fontCode = fontHttp.GET();
      if (fontCode != HTTP_CODE_OK ||
          fontHttp.getSize() <= 0 ||
          fontHttp.getSize() > 2097152) {
        fontHttp.end();
        appStoreStatus = "Fonte remota indisponivel";
        needsRedraw = true;
        return;
      }

      String fontTemporary = "/fonts/downloaded-font.ttf.tmp";
      File fontDestination = LittleFS.open(fontTemporary, "w");
      if (!fontDestination) {
        fontHttp.end();
        appStoreStatus = "Sem espaco para a fonte";
        needsRedraw = true;
        return;
      }
      WiFiClient* fontStream = fontHttp.getStreamPtr();
      uint8_t fontBuffer[256];
      size_t contentLength = static_cast<size_t>(fontHttp.getSize());
      size_t fontWritten = 0;
      bool fontCopied = true;
      SHA256Builder sha256;
      sha256.begin();
      while (fontWritten < contentLength) {
        size_t chunkSize = min(sizeof(fontBuffer), contentLength - fontWritten);
        size_t bytesRead = fontStream->readBytes(fontBuffer, chunkSize);
        if (bytesRead == 0) {
          fontCopied = false;
          break;
        }
        fontWritten += bytesRead;
        sha256.add(fontBuffer, bytesRead);
        if (fontDestination.write(fontBuffer, bytesRead) != bytesRead) {
          fontCopied = false;
          break;
        }
        reportAppDownloadProgress("Baixando fonte", fontWritten,
                                  contentLength);
      }
      fontDestination.close();
      fontHttp.end();
      sha256.calculate();
      String actualDigestHex = sha256.toString();
      actualDigestHex.toLowerCase();
      if (!fontCopied || fontWritten != contentLength ||
          actualDigestHex != expectedDigest) {
        LittleFS.remove(fontTemporary);
        appStoreStatus = fontWritten == contentLength
          ? "Hash da fonte invalido" : "Download incompleto";
        finishAppDownload();
        needsRedraw = true;
        return;
      }

      File downloadedFont = LittleFS.open(fontTemporary, "r");
      uint8_t fontSignature[4] = {};
      bool validFont = downloadedFont &&
                       downloadedFont.read(fontSignature, sizeof(fontSignature))
                         == sizeof(fontSignature);
      if (downloadedFont) downloadedFont.close();
      validFont = validFont &&
        ((fontSignature[0] == 0x00 && fontSignature[1] == 0x01 &&
          fontSignature[2] == 0x00 && fontSignature[3] == 0x00) ||
         (fontSignature[0] == 'O' && fontSignature[1] == 'T' &&
          fontSignature[2] == 'T' && fontSignature[3] == 'O') ||
         (fontSignature[0] == 't' && fontSignature[1] == 'r' &&
          fontSignature[2] == 'u' && fontSignature[3] == 'e'));
      if (!validFont) {
        LittleFS.remove(fontTemporary);
        appStoreStatus = "Arquivo TTF invalido";
        finishAppDownload();
        return;
      }

      if (!commitLittleFsFile(fontTemporary,
                              "/fonts/downloaded-font.ttf")) {
        LittleFS.remove(fontTemporary);
        appStoreStatus = "Falha ao salvar fonte";
        finishAppDownload();
        needsRedraw = true;
        return;
      }
      finishAppDownload();
    }

    String installedPath = String("/apps/installed/") + entry.id + ".json";
    String temporaryPath = installedPath + ".tmp";
    source = LittleFS.open(entry.catalogPath, "r");
    File destination = LittleFS.open(temporaryPath, "w");
    if (!source || source.size() > 2048 || !destination) {
      if (source) source.close();
      if (destination) destination.close();
      LittleFS.remove(temporaryPath);
      appStoreStatus = "Sem espaco para instalar";
      needsRedraw = true;
      return;
    }

    uint8_t buffer[256];
    bool copied = true;
    while (source.available()) {
      size_t bytesRead = source.read(buffer, sizeof(buffer));
      if (bytesRead == 0 || destination.write(buffer, bytesRead) != bytesRead) {
        copied = false;
        break;
      }
    }
    source.close();
    destination.close();
    if (!copied) {
      LittleFS.remove(temporaryPath);
      appStoreStatus = "Falha ao gravar pacote";
      needsRedraw = true;
      return;
    }

    LittleFS.remove(installedPath);
    if (!LittleFS.rename(temporaryPath, installedPath)) {
      LittleFS.remove(temporaryPath);
      appStoreStatus = "Falha ao finalizar instalacao";
      needsRedraw = true;
      return;
    }
    entry.installed = true;
    appStoreStatus = entry.name + " instalado";
    appStorePulseRow = static_cast<int>(packageIndex);
    appStoreAnimationUntil = millis() + 900;
    Serial.printf("App Store: %s instalado.\n", entry.id.c_str());
    needsRedraw = true;
  }

  void uninstallAppPackage(size_t packageIndex) {
    if (packageIndex >= appPackageCount) {
      appStoreStatus = "Pacote invalido";
      needsRedraw = true;
      return;
    }
    AppPackageEntry& entry = appPackages[packageIndex];
    String installedPath = String("/apps/installed/") + entry.id + ".json";
    File installedPackage = LittleFS.open(installedPath, "r");
    if (installedPackage) {
      JsonDocument installedManifest;
      if (!deserializeJson(installedManifest, installedPackage)) {
        String kind = installedManifest["kind"] | "";
        if (kind == "font") {
          LittleFS.remove("/fonts/downloaded-font.ttf");
          if (selectedFontIndex == FONT_OPTION_COUNT - 1) {
            selectedFontIndex = 0;
            preferences.putInt("font", 0);
            loadSelectedFont();
          }
        }
      }
      installedPackage.close();
    }
    if (!LittleFS.exists(installedPath) || !LittleFS.remove(installedPath)) {
      appStoreStatus = "Falha ao remover pacote";
      Serial.printf("App Store: falha ao remover %s.\n", entry.id.c_str());
      needsRedraw = true;
      return;
    }
    entry.installed = false;
    appStorePulseRow = static_cast<int>(packageIndex);
    appStoreAnimationUntil = millis() + 900;
    size_t installedCount = 0;
    for (size_t i = 0; i < appPackageCount; ++i) {
      if (appPackages[i].installed) ++installedCount;
    }
    size_t pageCount = (installedCount + 2) / 3;
    if (pageCount == 0) installedAppsPage = 0;
    else if (installedAppsPage >= pageCount) installedAppsPage = pageCount - 1;
    appStoreStatus = entry.name + " removido";
    Serial.printf("App Store: %s removido.\n", entry.id.c_str());
    needsRedraw = true;
  }

  void launchInstalledPackage(const String& appId) {
    if (!isValidAppId(appId)) {
      appStoreStatus = "Identificador invalido";
      return;
    }
    if (!littleFsReady) {
      appStoreStatus = "LittleFS indisponivel";
      needsRedraw = true;
      return;
    }
    String path = String("/apps/installed/") + appId + ".json";
    File packageFile = LittleFS.open(path, "r");
    if (!packageFile) {
      appStoreStatus = "Pacote ausente; atualizando loja";
      openAppCatalogScreen(STATE_APP_STORE);
      return;
    }
    if (packageFile.size() > 2048) {
      packageFile.close();
      appStoreStatus = "Pacote instalado excede o limite";
      needsRedraw = true;
      return;
    }
    JsonDocument manifest;
    DeserializationError error = deserializeJson(manifest, packageFile);
    packageFile.close();
    if (error || !validateAppManifest(manifest, appId)) {
      appStoreStatus = "Pacote instalado invalido";
      Serial.printf("App Store: manifesto instalado invalido (%s).\n",
                    appId.c_str());
      needsRedraw = true;
      return;
    }

    String kind = manifest["kind"] | "";
    if (kind == "builtin") {
      String target = manifest["target"] | "";
      if (target == "bleep") setScreen(STATE_BLEEP_MIXER);
      else if (target == "gps") setScreen(STATE_GPS_VIEWER);
      else if (target == "i2c") {
        setScreen(STATE_I2C_SCANNER);
        scanI2CDevices();
      }
      return;
    }
    if (kind == "theme") {
      appearanceColorIndex = manifest["accent"] | 0;
      wallpaperIndex = manifest["wallpaper"] | 0;
      saveSettings();
      appStoreStatus = manifest["name"] | "Tema aplicado";
      needsRedraw = true;
      setScreen(STATE_APPEARANCE_SETTINGS);
      return;
    }
    if (kind == "font") {
      if (!LittleFS.exists("/fonts/downloaded-font.ttf")) {
        appStoreStatus = "Fonte baixada nao encontrada";
        needsRedraw = true;
        return;
      }
      selectedFontIndex = FONT_OPTION_COUNT - 1;
      preferences.putInt("font", selectedFontIndex);
      loadSelectedFont();
      appStoreStatus = manifest["name"] | "Fonte aplicada";
      needsRedraw = true;
      setScreen(STATE_APPEARANCE_SETTINGS);
      return;
    }

    selectedPackageId = appId;
    setScreen(STATE_INSTALLED_PACKAGE);
  }

  void launchMiniAppTarget(const String& target) {
    if (target == "weather") {
      setScreen(STATE_WEATHER);
    } else if (target == "steps") {
      setScreen(STATE_STEP_COUNTER);
    } else if (target == "health") {
      setScreen(STATE_HEARTRATE_SPO2);
    } else if (target == "sleep") {
      setScreen(STATE_SLEEP_MONITOR);
    } else if (target == "workout") {
      workoutStartedAt = millis();
      workoutStartSteps = dailyStepCount;
      workoutElapsedSeconds = 0;
      workoutActive = true;
      setScreen(STATE_WORKOUT);
    } else if (target == "voice") {
      setScreen(STATE_VOICE_ASSISTANT);
    } else if (target == "tuner") {
      setScreen(STATE_INSTRUMENT_TUNER);
    }
  }

  void updateGpsReceiver() {
    while (gpsSerial.available() > 0) {
      char value = static_cast<char>(gpsSerial.read());
      if (value == '\n') {
        String fields[24];
        size_t fieldCount = 0;
        size_t start = 0;
        for (size_t i = 0; i <= gpsLine.length() && fieldCount < 24; ++i) {
          if (i == gpsLine.length() || gpsLine[i] == ',') {
            fields[fieldCount++] = gpsLine.substring(start, i);
            start = i + 1;
          }
        }

        if (fieldCount >= 8 &&
            (fields[0] == "$GPRMC" || fields[0] == "$GNRMC")) {
          gpsFix = fields[2] == "A";
          if (gpsFix) {
            double latitudeRaw = fields[3].toDouble();
            double longitudeRaw = fields[5].toDouble();
            double latitude = floor(latitudeRaw / 100.0) +
              fmod(latitudeRaw, 100.0) / 60.0;
            double longitude = floor(longitudeRaw / 100.0) +
              fmod(longitudeRaw, 100.0) / 60.0;
            if (fields[4] == "S") latitude = -latitude;
            if (fields[6] == "W") longitude = -longitude;
            gpsLatitude = String(latitude, 6);
            gpsLongitude = String(longitude, 6);
            gpsSpeed = String(fields[7].toFloat() * 1.852f, 1);
            gpsLastFixMillis = millis();
          }
        } else if (fieldCount >= 8 &&
                   (fields[0] == "$GPGGA" || fields[0] == "$GNGGA")) {
          gpsSatellites = fields[7];
          if (fields[6] == "0") {
            gpsFix = false;
          }
        } else if (fieldCount >= 4 &&
                   fields[0].endsWith("GSV") &&
                   fields[0].length() >= 6) {
          unsigned long now = millis();
          if (gpsLastSatelliteUpdate == 0 ||
              now - gpsLastSatelliteUpdate > 10000UL) {
            gpsSatelliteCount = 0;
          }
          for (size_t i = 0; i < gpsSatelliteCount;) {
            if (now - gpsSatelliteLastSeen[i] > 10000UL) {
              --gpsSatelliteCount;
              if (i < gpsSatelliteCount) {
                gpsSatelliteIds[i] = gpsSatelliteIds[gpsSatelliteCount];
                gpsSatelliteElevations[i] =
                  gpsSatelliteElevations[gpsSatelliteCount];
                gpsSatelliteAzimuths[i] =
                  gpsSatelliteAzimuths[gpsSatelliteCount];
                gpsSatelliteSnr[i] = gpsSatelliteSnr[gpsSatelliteCount];
                gpsSatelliteLastSeen[i] =
                  gpsSatelliteLastSeen[gpsSatelliteCount];
                gpsSatelliteSystems[i][0] =
                  gpsSatelliteSystems[gpsSatelliteCount][0];
                gpsSatelliteSystems[i][1] =
                  gpsSatelliteSystems[gpsSatelliteCount][1];
                gpsSatelliteSystems[i][2] =
                  gpsSatelliteSystems[gpsSatelliteCount][2];
              }
            } else {
              ++i;
            }
          }
          char system[3] = {
            fields[0][1], fields[0][2], '\0'
          };
          for (size_t field = 4; field + 3 < fieldCount; field += 4) {
            int satelliteId = fields[field].toInt();
            if (satelliteId <= 0) continue;

            size_t satelliteIndex = gpsSatelliteCount;
            for (size_t i = 0; i < gpsSatelliteCount; ++i) {
              if (gpsSatelliteIds[i] == satelliteId &&
                  gpsSatelliteSystems[i][0] == system[0] &&
                  gpsSatelliteSystems[i][1] == system[1]) {
                satelliteIndex = i;
                break;
              }
            }
            if (satelliteIndex == gpsSatelliteCount) {
              if (gpsSatelliteCount >= GPS_SATELLITE_LIMIT) continue;
              ++gpsSatelliteCount;
              gpsSatelliteSystems[satelliteIndex][0] = system[0];
              gpsSatelliteSystems[satelliteIndex][1] = system[1];
              gpsSatelliteSystems[satelliteIndex][2] = '\0';
              gpsSatelliteIds[satelliteIndex] = satelliteId;
            }
            gpsSatelliteElevations[satelliteIndex] =
              constrain(fields[field + 1].toInt(), 0, 90);
            gpsSatelliteAzimuths[satelliteIndex] =
              constrain(fields[field + 2].toInt(), 0, 359);
            gpsSatelliteSnr[satelliteIndex] =
              constrain(fields[field + 3].toInt(), 0, 99);
            gpsSatelliteLastSeen[satelliteIndex] = now;
          }
          gpsLastSatelliteUpdate = now;
        }
        gpsLine = "";
      } else if (value != '\r') {
        if (gpsLine.length() < 120) {
          gpsLine += value;
        } else {
          gpsLine = "";
        }
      }
    }

    if (gpsLastFixMillis != 0 && millis() - gpsLastFixMillis > 5000UL) {
      gpsFix = false;
    }
  }

  void drawBleepMixer() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 35);
    lcd.println("Bleep Mixer");

    static const char* const padLabels[4] = {
      "C4  262 Hz", "E4  330 Hz", "G4  392 Hz", "C5  523 Hz"
    };
    static const uint16_t padColors[4] = {
      0x015F, 0x07E0, 0xF81F, 0xFD20
    };
    for (int pad = 0; pad < 4; ++pad) {
      int x = 25 + (pad % 2) * 185;
      int y = 110 + (pad / 2) * 135;
      lcd.fillRoundRect(x, y, 170, 105, 18, 0x1082);
      lcd.drawRoundRect(x, y, 170, 105, 18, padColors[pad]);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setTextSize(1);
      lcd.setCursor(x + 42, y + 47);
      lcd.print(padLabels[pad]);
    }

    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setCursor(55, 390);
    lcd.print("Volume  -");
    lcd.print(soundLevel);
    lcd.print("%  +");
    lcd.setTextColor(bleepMuted ? TFT_RED : TFT_GREEN, TFT_BLACK);
    lcd.setCursor(174, 425);
    lcd.print(bleepMuted ? "SOM DESLIGADO" : "TOQUE AQUI PARA MUTE");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(48, 465);
    lcd.print(bleepStatus);
  }

  void drawGpsViewer() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(105, 35);
    lcd.println("GPS Viewer");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(48, 120);
    lcd.print("Status: ");
    lcd.setTextColor(gpsFix ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
    lcd.println(gpsFix ? "FIX valido" : "Aguardando sinal GPS");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(48, 165);
    lcd.print("Latitude:  ");
    lcd.println(gpsLatitude);
    lcd.setCursor(48, 205);
    lcd.print("Longitude: ");
    lcd.println(gpsLongitude);
    lcd.setCursor(48, 245);
    lcd.print("Velocidade: ");
    lcd.print(gpsSpeed);
    lcd.println(" km/h");
    lcd.setCursor(48, 285);
    lcd.print("Satelites: ");
    lcd.println(gpsSatellites);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(48, 365);
    lcd.println("GPS externo NMEA 9600 baud");
    lcd.setCursor(48, 390);
    lcd.println("TX do GPS -> GPIO44 / GND comum");
    lcd.setCursor(48, 415);
    lcd.println("Alimente o modulo conforme datasheet");
  }

  void drawI2CScanner() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(93, 35);
    lcd.println("Scanner I2C");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(35, 83);
    lcd.print(i2cAddressCount);
    lcd.println(" dispositivo(s) em 0x08-0x77");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    for (size_t i = 0; i < i2cAddressCount; ++i) {
      int x = 43 + (i % 4) * 84;
      int y = 125 + (i / 4) * 34;
      lcd.setCursor(x, y);
      lcd.print("0x");
      if (i2cAddresses[i] < 0x10) lcd.print("0");
      lcd.println(i2cAddresses[i], HEX);
    }
    if (i2cAddressCount == 0) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(50, 180);
      lcd.println("Nenhum dispositivo encontrado");
    }
    if (i2cScanOverflow) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(50, 390);
      lcd.println("Lista limitada a 32 dispositivos");
    }
    lcd.fillRoundRect(95, 405, 220, 48, 12, 0x1082);
    lcd.drawRoundRect(95, 405, 220, 48, 12, appearanceAccentColor());
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(155, 425);
    lcd.print("REESCANEAR");
  }

  int appIconIndexForPackage(const String& appId) {
    if (appId == "bleep-mixer") return 18;
    if (appId == "gps-viewer") return 19;
    if (appId == "i2c-scanner") return 20;
    return 27;
  }

  void drawAppStore() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(112, 32);
    lcd.println("Loja de Apps");
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(45, 70);
    lcd.println("Temas e fontes baixaveis | apps nativos");

    unsigned long entranceElapsed =
      millis() - appStoreEnteredAt;
    int entranceOffset = entranceElapsed < 300UL
      ? static_cast<int>((300UL - entranceElapsed) * 30UL / 300UL)
      : 0;

    size_t firstPackage = appStorePage * 3;
    size_t visibleCount = firstPackage < appPackageCount
      ? min(appPackageCount - firstPackage, static_cast<size_t>(3))
      : 0;
    for (size_t row = 0; row < visibleCount; ++row) {
      size_t i = firstPackage + row;
      int y = 100 + static_cast<int>(row) * 92 + entranceOffset +
               static_cast<int>(row) * 10;
      const AppPackageEntry& entry = appPackages[i];
      lcd.fillRoundRect(25, y, 360, 78, 14, 0x1082);
      bool pulse = static_cast<int>(i) == appStorePulseRow &&
                   millis() < appStoreAnimationUntil &&
                   ((millis() / 120) % 2 == 0);
      lcd.drawRoundRect(25, y, 360, 78, 14,
                        pulse ? appearanceAccentColor()
                              : (entry.installed ? TFT_GREEN : TFT_DARKGREY));
      lcd.fillCircle(56, y + 39, 19, 0x2104);
      drawMenuIcon(appIconIndexForPackage(entry.id), 56, y + 39, appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(84, y + 15);
      lcd.print(entry.name);
      lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
      lcd.setCursor(84, y + 42);
      if (entry.kind == "theme") lcd.print("TEMA | ");
      else if (entry.kind == "font") lcd.print("FONTE | ");
      else if (entry.kind == "builtin") lcd.print("APP NATIVO | ");
      else if (entry.kind == "miniapp") lcd.print("MINI APP | ");
      else lcd.print("CARTAO | ");
      lcd.print(entry.description);
      lcd.setTextColor(entry.installed ? TFT_GREEN : appearanceAccentColor(), 0x1082);
      lcd.setCursor(280, y + 31);
      lcd.print(entry.installed ? "REMOVER" : "INSTALAR");
    }

    if (appPackageCount == 0) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(55, 180);
      lcd.println(appStoreStatus);
    }
    size_t pageCount = (appPackageCount + 2) / 3;
    lcd.fillRoundRect(32, 390, 346, 48, 12, 0x1082);
    lcd.drawRoundRect(32, 390, 346, 48, 12, TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(50, 410);
    lcd.print("<");
    lcd.setCursor(145, 410);
    lcd.print("Abrir / Instalar / Remover");
    lcd.setCursor(350, 410);
    lcd.print(">");
    lcd.setCursor(38, 465);
    String visibleStatus = appStoreStatus;
    if (visibleStatus.length() > 38) visibleStatus = visibleStatus.substring(0, 38);
    lcd.print(visibleStatus);
    if (appStoreDownloadActive) {
      lcd.fillRoundRect(40, 448, 320, 8, 4, 0x2104);
      int progressWidth = appStoreDownloadPercent * 316 / 100;
      if (progressWidth > 0) {
        lcd.fillRoundRect(42, 450, progressWidth, 4, 2,
                          appearanceAccentColor());
      }
    } else if (millis() < appStoreAnimationUntil &&
               appStoreStatus.indexOf("Conectando") >= 0) {
      size_t dotCount = ((millis() / 180) % 4);
      lcd.setCursor(365, 465);
      for (size_t dot = 0; dot < dotCount; ++dot) lcd.print(".");
    }
    if (pageCount > 1) {
      lcd.setCursor(330, 465);
      lcd.print(appStorePage + 1);
      lcd.print("/");
      lcd.print(pageCount);
    }
  }

  void drawInstalledApps() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 32);
    lcd.println("Apps Instalados");

    unsigned long entranceElapsed =
      millis() - appStoreEnteredAt;
    int entranceOffset = entranceElapsed < 300UL
      ? static_cast<int>((300UL - entranceElapsed) * 30UL / 300UL)
      : 0;
    size_t firstInstalled = installedAppsPage * 3;
    size_t installedIndex = 0;
    size_t row = 0;
    for (size_t i = 0; i < appPackageCount && row < 3; ++i) {
      if (!appPackages[i].installed) {
        continue;
      }
      if (installedIndex++ < firstInstalled) {
        continue;
      }
      int y = 100 + static_cast<int>(row) * 92 + entranceOffset +
               static_cast<int>(row) * 10;
      lcd.fillRoundRect(30, y, 350, 78, 14, 0x1082);
      bool pulse = static_cast<int>(row) == appStorePulseRow &&
                   millis() < appStoreAnimationUntil &&
                   ((millis() / 120) % 2 == 0);
      lcd.drawRoundRect(30, y, 350, 78, 14,
                        pulse ? appearanceAccentColor() : TFT_GREEN);
      lcd.fillCircle(57, y + 39, 19, 0x2104);
      drawMenuIcon(appIconIndexForPackage(appPackages[i].id),
                   57, y + 39, TFT_GREEN);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(84, y + 18);
      lcd.print(appPackages[i].name);
      lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
      lcd.setCursor(84, y + 45);
      if (appPackages[i].kind == "theme") lcd.print("TEMA | ");
      else if (appPackages[i].kind == "font") lcd.print("FONTE | ");
      else if (appPackages[i].kind == "builtin") lcd.print("APP NATIVO | ");
      else if (appPackages[i].kind == "miniapp") lcd.print("MINI APP | ");
      else lcd.print("CARTAO | ");
      lcd.print("v");
      lcd.print(appPackages[i].version);
      row++;
    }

    if (row == 0) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setTextSize(1);
      lcd.setCursor(65, 185);
      lcd.println("Nenhum app instalado. Visite a Loja.");
    }
    size_t installedCount = 0;
    for (size_t i = 0; i < appPackageCount; ++i) {
      if (appPackages[i].installed) ++installedCount;
    }
    size_t pageCount = (installedCount + 2) / 3;
    lcd.fillRoundRect(32, 390, 346, 48, 12, 0x1082);
    lcd.drawRoundRect(32, 390, 346, 48, 12, TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(50, 410);
    lcd.print("<");
    lcd.setCursor(145, 410);
    lcd.print("Toque no app para abrir");
    lcd.setCursor(350, 410);
    lcd.print(">");
    if (pageCount > 1) {
      lcd.setCursor(330, 465);
      lcd.print(installedAppsPage + 1);
      lcd.print("/");
      lcd.print(pageCount);
    }
  }

  void drawInstalledPackage() {
    lcd.fillScreen(TFT_BLACK);
    String path = String("/apps/installed/") + selectedPackageId + ".json";
    File packageFile = LittleFS.open(path, "r");
    if (!packageFile || packageFile.size() > 2048) {
      if (packageFile) packageFile.close();
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(45, 180);
      lcd.println("Pacote instalado nao encontrado");
      return;
    }
    JsonDocument manifest;
    DeserializationError error = deserializeJson(manifest, packageFile);
    packageFile.close();
    String kind = manifest["kind"] | "";
    if (error || !validateAppManifest(manifest, selectedPackageId) ||
        (kind != "card" && kind != "miniapp")) {
      lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
      lcd.setCursor(45, 180);
      lcd.println("Este pacote nao e um app de conteudo");
      return;
    }

    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(45, 42);
    lcd.println(manifest["title"].as<const char*>());
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    JsonArray lines = manifest["lines"].as<JsonArray>();
    int y = 125;
    for (JsonVariant line : lines) {
      if (y > 385) break;
      lcd.setCursor(42, y);
      lcd.println(line.as<const char*>());
      y += 42;
    }
    if (kind == "miniapp") {
      lcd.fillRoundRect(42, 405, 326, 50, 12, 0x1082);
      lcd.drawRoundRect(42, 405, 326, 50, 12, appearanceAccentColor());
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(145, 426);
      lcd.print("ABRIR RECURSO");
    }
  }

  void drawBleNotifications() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Notificacoes BLE");

    lcd.setTextSize(1);
    lcd.setTextColor(notificationsEnabled ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(40, 120);
    lcd.print("Notificacoes no relogio: ");
    lcd.println(notificationsEnabled ? "ATIVADAS" : "DESATIVADAS");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 170);
    lcd.println(phoneCompanionConnected ?
      "App Android conectado." :
      "Conecte o app Android Companion.");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(40, 215);
    lcd.println("Abra Celular > Notificacoes para ler.");
    lcd.setCursor(40, 238);
    lcd.println("O acesso deve ser autorizado no telefone.");
  }

  void drawUnitConverter() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Conv. Unidades");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 130);
    lcd.println("Temperatura: 25 C = 77 F");
    lcd.setCursor(50, 170);
    lcd.println("Distancia: 5 km = 3.1 milhas");
    lcd.setCursor(50, 210);
    lcd.println("Peso: 70 kg = 154 lbs");
    lcd.setCursor(50, 250);
    lcd.println("Moeda: 1 USD = 5.80 BRL");
  }

size_t noteCharacterCount(const String& text) {
  size_t count = 0;
  for (size_t i = 0; i < text.length(); ++i) {
    if ((static_cast<uint8_t>(text[i]) & 0xC0) != 0x80) ++count;
  }
  return count;
}

String noteTextSlice(const String& text, size_t start, size_t count) {
  size_t characterIndex = 0;
  size_t byteStart = text.length();
  for (size_t byteIndex = 0; byteIndex < text.length(); ++byteIndex) {
    if ((static_cast<uint8_t>(text[byteIndex]) & 0xC0) == 0x80) continue;
    if (characterIndex == start) byteStart = byteIndex;
    if (characterIndex == start + count) {
      return text.substring(byteStart, byteIndex);
    }
    ++characterIndex;
  }
  if (byteStart == text.length()) return "";
  return text.substring(byteStart);
}

void loadNotes() {
  for (int i = 0; i < NOTE_COUNT; ++i) {
    char key[8];
    snprintf(key, sizeof(key), "note%d", i);
    userNotes[i] = preferences.getString(key, "");
  }
}

void openNoteEditor(int noteIndex) {
  selectedNoteIndex = noteIndex;
  noteDraft = userNotes[noteIndex];
  notesUppercase = false;
  noteStatus = "";
  setScreen(STATE_NOTE_EDITOR);
}

void saveNoteDraft() {
  if (selectedNoteIndex < 0 || selectedNoteIndex >= NOTE_COUNT) return;
  if (noteDraft.isEmpty()) {
    noteStatus = "Nota vazia; use Excluir para remover";
    needsRedraw = true;
    return;
  }
  String previousNote = userNotes[selectedNoteIndex];
  userNotes[selectedNoteIndex] = noteDraft;
  char key[8];
  snprintf(key, sizeof(key), "note%d", selectedNoteIndex);
  size_t bytesWritten = preferences.putString(
    key, userNotes[selectedNoteIndex]);
  if (bytesWritten == 0) {
    userNotes[selectedNoteIndex] = previousNote;
    noteStatus = "Falha ao salvar nota";
    needsRedraw = true;
    return;
  }
  noteStatus = "Nota salva";
  setScreen(STATE_VOICE_NOTES);
}

void deleteNote(int noteIndex) {
  if (noteIndex < 0 || noteIndex >= NOTE_COUNT) return;
  String previousNote = userNotes[noteIndex];
  userNotes[noteIndex] = "";
  char key[8];
  snprintf(key, sizeof(key), "note%d", noteIndex);
  if (!preferences.remove(key)) {
    userNotes[noteIndex] = previousNote;
    noteStatus = "Falha ao excluir nota";
    needsRedraw = true;
    return;
  }
  noteStatus = "Nota excluida";
  needsRedraw = true;
}

void appendNoteText(const char* text) {
  if (noteCharacterCount(noteDraft) >= NOTE_MAX_CHARACTERS) {
    noteStatus = "Limite de 120 caracteres";
    needsRedraw = true;
    return;
  }
  noteDraft += text;
  noteStatus = "";
  needsRedraw = true;
}

void removeLastNoteCharacter() {
  if (noteDraft.isEmpty()) return;
  int byteIndex = static_cast<int>(noteDraft.length()) - 1;
  while (byteIndex > 0 &&
         (static_cast<uint8_t>(noteDraft[byteIndex]) & 0xC0) == 0x80) {
    --byteIndex;
  }
  noteDraft.remove(byteIndex);
  noteStatus = "";
  needsRedraw = true;
}

void drawNoteKey(int x, int y, int width, int height, const char* label) {
  lcd.fillRoundRect(x, y, width, height, 5, 0x1082);
  lcd.drawRoundRect(x, y, width, height, 5, appearanceAccentColor());
  lcd.setTextColor(TFT_WHITE, 0x1082);
  lcd.setTextSize(1);
  int labelWidth = static_cast<int>(strlen(label)) * 6;
  lcd.setCursor(x + (width - labelWidth) / 2, y + (height - 8) / 2);
  lcd.print(label);
}

void drawVoiceNotes() {
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
  lcd.setTextSize(2);
  lcd.setCursor(145, 25);
  lcd.print("Notas");
  drawNoteKey(314, 30, 78, 40, "+ NOVA");

  for (int i = 0; i < NOTE_COUNT; ++i) {
    int y = 80 + i * 43;
    lcd.fillRoundRect(20, y, 370, 38, 8, 0x1082);
    lcd.drawRoundRect(20, y, 370, 38, 8, 0x7BEF);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, 0x1082);
    lcd.setCursor(30, y + 15);
    if (i < 9) lcd.print("0");
    lcd.print(i + 1);
    if (userNotes[i].isEmpty()) {
      lcd.setTextColor(0x7BEF, 0x1082);
      lcd.setCursor(58, y + 15);
      lcd.print("+ Toque para escrever");
    } else {
      String preview = noteTextSlice(userNotes[i], 0, 34);
      lcd.setTextColor(TFT_WHITE, 0x1082);
      lcd.setCursor(58, y + 15);
      lcd.print(preview);
      if (noteCharacterCount(userNotes[i]) > 34) {
        lcd.print("...");
      }
      drawNoteKey(346, y + 3, 37, 32, "X");
    }
  }
  lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  lcd.setCursor(28, 430);
  lcd.print("Ate 8 notas salvas no relogio");
  lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
  lcd.setCursor(28, 447);
  lcd.print(noteStatus);
  lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  lcd.setCursor(134, 474);
  lcd.print("Toque abaixo para voltar");
}

void drawNotesEditor() {
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
  lcd.setTextSize(2);
  lcd.setCursor(112, 22);
  lcd.print(userNotes[selectedNoteIndex].isEmpty() ? "Nova nota" : "Editar nota");

  lcd.fillRoundRect(20, 52, 370, 88, 10, 0x1082);
  lcd.drawRoundRect(20, 52, 370, 88, 10, appearanceAccentColor());
  lcd.setTextColor(TFT_WHITE, 0x1082);
  lcd.setTextSize(1);
  for (size_t line = 0; line < 3; ++line) {
    String visibleLine = noteTextSlice(noteDraft, line * 48, 48);
    lcd.setCursor(30, 67 + line * 21);
    lcd.print(visibleLine);
  }
  lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  lcd.setCursor(306, 145);
  lcd.print(noteCharacterCount(noteDraft));
  lcd.print("/");
  lcd.print(NOTE_MAX_CHARACTERS);

  static const char* const firstRow = "qwertyuiop";
  static const char* const secondRow = "asdfghjkl";
  static const char* const thirdRow = "zxcvbnm";
  char keyLabel[2] = {0, 0};
  for (int i = 0; i < 10; ++i) {
    keyLabel[0] = notesUppercase ? firstRow[i] - ('a' - 'A') : firstRow[i];
    drawNoteKey(12 + i * 39, 160, 36, 34, keyLabel);
  }
  for (int i = 0; i < 9; ++i) {
    keyLabel[0] = notesUppercase ? secondRow[i] - ('a' - 'A') : secondRow[i];
    drawNoteKey(24 + i * 40, 198, 36, 34, keyLabel);
  }
  for (int i = 0; i < 7; ++i) {
    keyLabel[0] = notesUppercase ? thirdRow[i] - ('a' - 'A') : thirdRow[i];
    drawNoteKey(45 + i * 40, 236, 36, 34, keyLabel);
  }
  drawNoteKey(370, 236, 30, 34, "<-");

  drawNoteKey(20, 274, 150, 36, "ESPACO");
  drawNoteKey(174, 274, 42, 36, ".");
  drawNoteKey(220, 274, 42, 36, ",");
  drawNoteKey(266, 274, 42, 36, "?");
  drawNoteKey(312, 274, 78, 36, notesUppercase ? "abc" : "ABC");

  static const char* const accents[] = {
    "á", "é", "í", "ó", "ú", "ã", "õ", "ç"
  };
  for (int i = 0; i < 8; ++i) {
    drawNoteKey(12 + i * 49, 314, 44, 34, accents[i]);
  }

  drawNoteKey(20, 355, 116, 48, "VOLTAR");
  drawNoteKey(143, 355, 116, 48,
              userNotes[selectedNoteIndex].isEmpty() ? "LIMPAR" : "EXCLUIR");
  drawNoteKey(266, 355, 124, 48, "SALVAR");

  lcd.setTextColor(noteStatus.isEmpty() ? TFT_LIGHTGREY : TFT_YELLOW,
                   TFT_BLACK);
  lcd.setCursor(28, 423);
  lcd.print(noteStatus.isEmpty() ? "Acentos e espaco estao disponiveis." :
                                  noteStatus);
  lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  lcd.setCursor(134, 474);
  lcd.print("Toque abaixo para voltar");
}

  void drawSosFlashlight() {
    lcd.fillScreen(TFT_RED);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(3);
    lcd.setCursor(150, 220);
    lcd.println("S O S");
  }

  void drawBtScanner() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Scanner Bluetooth");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 130);
    lcd.println("1. Smartwatch_BLE (RSSI: -52dBm)");
    lcd.setCursor(40, 170);
    lcd.println("2. Fone Bluetooth TWS (RSSI: -68dBm)");
    lcd.setCursor(40, 210);
    lcd.println("3. Xiaomi Mi Band (RSSI: -75dBm)");
    lcd.setCursor(40, 250);
    lcd.println("Status: 3 dispositivos encontrados");
  }

  void drawRpmTachometer() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 40);
    lcd.println("Tacometro RPM");

    lcd.setTextSize(4);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(130, 170);
    lcd.println("1,850");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(160, 260);
    lcd.println("RPM (Vibração IMU)");
  }

  void drawTodoList() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 40);
    lcd.println("Lista de Tarefas");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 130);
    lcd.println("[X] Atualizar Firmware OS");
    lcd.setCursor(40, 170);
    lcd.println("[ ] Comprar Sensor IMU QMI8658");
    lcd.setCursor(40, 210);
    lcd.println("[ ] Testar Conexao LittleFS");
    lcd.setCursor(40, 250);
    lcd.println("Persistencia: Salvo no LittleFS");
  }

  void drawEnvMonitor() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Monitor Ambiental");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 130);
    lcd.println("Temperatura: 24.8 C");
    lcd.setCursor(50, 170);
    lcd.println("Umidade Relativa: 62%");
    lcd.setCursor(50, 210);
    lcd.println("Pressao Atmosferica: 1013 hPa");
    lcd.setCursor(50, 250);
    lcd.println("Sensor: I2C BMP280 / DHT12");
  }

  void drawEmfMeter() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Detector EMF");

    lcd.setTextSize(4);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(130, 170);
    lcd.println("14.5 mG");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(110, 260);
    lcd.println("Campo Eletromagnetico Baixo");
  }

  void drawWifiSniffer() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_ORANGE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 30);
    lcd.println("Radar WiFi Sniffer");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(20, 90);
    lcd.println("1. AP_Casa_5G (-45 dBm) [Ch 6]");
    lcd.setCursor(20, 130);
    lcd.println("2. Office_Guest (-62 dBm) [Ch 1]");
    lcd.setCursor(20, 170);
    lcd.println("3. IoT_SmartDevice (-78 dBm) [Ch 11]");
    lcd.setCursor(20, 210);
    lcd.println("4. Vizinho_WiFi (-84 dBm) [Ch 11]");

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(40, 270);
    lcd.println("Varredura ativa: 4 redes detectadas");
  }

  void drawAstroCompass() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(70, 30);
    lcd.println("Bússola Astronômica");

    // Desenhar circulo celestial
    lcd.drawCircle(205, 200, 80, TFT_DARKGREY);
    lcd.drawFastHLine(125, 200, 160, TFT_DARKGREY);
    lcd.drawFastVLine(205, 120, 160, TFT_DARKGREY);

    // Sol (Leste/Oeste simulado)
    lcd.fillCircle(240, 160, 8, TFT_YELLOW);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(255, 155);
    lcd.println("SOL");

    // Lua
    lcd.fillCircle(170, 240, 6, TFT_LIGHTGREY);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(120, 235);
    lcd.println("LUA");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(80, 310);
    lcd.println("Azimute Solar: 112 E  Zenite: 42");
  }


  // -----------------------------------------------------------------
  // NOVAS TELAS: RECURSOS INTELIGENTES E SAÚDE / ATIVIDADE FÍSICA
  // -----------------------------------------------------------------

  void drawNotifications() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(70, 30);
    lcd.println("Central Notificacoes");

    lcd.setTextSize(1);
    lcd.setTextColor(notificationsEnabled ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(40, 120);
    lcd.print("Notificacoes: ");
    lcd.println(notificationsEnabled ? "ATIVADAS" : "DESATIVADAS");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 170);
    lcd.println("Nenhuma notificacao recebida.");
    lcd.setCursor(40, 215);
    lcd.println("Leia notificacoes via app Companion.");
  }

  void drawVoiceAssistant() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 46);
    lcd.println("Comando de Voz");
    lcd.fillRoundRect(40, 130, 330, 84, 16, 0x1082);
    lcd.drawRoundRect(40, 130, 330, 84, 16, TFT_MAGENTA);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(96, 165);
    lcd.println("SOLICITAR AO CELULAR");
    lcd.setTextSize(1);
    lcd.setTextColor(phoneCompanionConnected ? TFT_GREEN : TFT_ORANGE,
                     TFT_BLACK);
    lcd.setCursor(48, 250);
    lcd.println(phoneCompanionConnected ? voiceAssistantStatus
                                         : "Conecte o Companion Android.");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(55, 286);
    lcd.println("Comandos: clima, passos, saude, sono, afinador.");
    lcd.setCursor(158, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawWeatherRealtime() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 30);
    lcd.println("Clima Tempo");

    lcd.setTextSize(4);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(140, 100);
    lcd.println("27 C");

    lcd.setTextSize(1);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setCursor(120, 170);
    lcd.println("Sensacao Termica: 29 C");
    lcd.setCursor(130, 200);
    lcd.println("Umidade: 65%");
    lcd.setCursor(110, 230);
    lcd.println("Previsao: Parcialmente Nublado");
  }

  void drawFindPhone() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 50);
    lcd.println("Encontrar Celular");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(70, 150);
    lcd.println("Toque para disparar alarme remoto");

    // Botao visual
    lcd.fillRect(105, 220, 200, 50, TFT_BLUE);
    lcd.setTextColor(TFT_WHITE, TFT_BLUE);
    lcd.setTextSize(2);
    lcd.setCursor(145, 235);
    lcd.println("DISPARAR");
  }

  void drawHeartRateMonitor() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Monitor Cardiaco");

    lcd.setTextSize(5);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setCursor(140, 150);
    lcd.println("78");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(170, 220);
    lcd.println("BPM (Normal)");
    lcd.setCursor(90, 270);
    lcd.println("Sensor optico PPG ativo na traseira");
  }

  void drawSleepMonitor() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_BLUE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(105, 40);
    lcd.println("Repouso / Sono");
    uint32_t totalMinutes = sleepTrackingActive
      ? static_cast<uint32_t>((millis() - sleepTrackingStartedAt) / 60000UL)
      : lastSleepDurationMinutes;
    uint32_t restingMinutes = sleepTrackingActive
      ? sleepRestMinutes : lastSleepRestMinutes;
    lcd.setTextSize(1);
    lcd.setTextColor(accelerometerReady ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
    lcd.setCursor(45, 93);
    lcd.println(accelerometerReady
      ? "IMU ativo; estimativa baseada em movimento."
      : "Acelerometro indisponivel; sem estimativa real.");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(55, 145);
    lcd.print("Sessao: ");
    lcd.print(totalMinutes / 60);
    lcd.print("h ");
    lcd.print(totalMinutes % 60);
    lcd.println("m");
    lcd.setCursor(55, 190);
    lcd.print("Minutos de baixo movimento: ");
    lcd.print(restingMinutes);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(48, 250);
    lcd.println("Nao distingue fases REM ou sono profundo.");
    lcd.println("Use apenas como indicador aproximado.");
    lcd.fillRoundRect(42, 330, 326, 64, 14, 0x1082);
    lcd.drawRoundRect(42, 330, 326, 64, 14,
                      sleepTrackingActive ? TFT_RED : TFT_BLUE);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(118, 357);
    lcd.print(sleepTrackingActive ? "ENCERRAR SESSAO"
                                  : "INICIAR ACOMPANHAMENTO");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(158, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawWorkout() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(125, 40);
    lcd.println("Treino");
    uint32_t elapsed = workoutActive
      ? static_cast<uint32_t>((millis() - workoutStartedAt) / 1000UL)
      : workoutElapsedSeconds;
    uint32_t steps = workoutActive
      ? dailyStepCount - workoutStartSteps : lastWorkoutSteps;
    lcd.setTextSize(1);
    lcd.setTextColor(accelerometerReady ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
    lcd.setCursor(48, 92);
    lcd.println(accelerometerReady
      ? "Contagem via acelerometro QMI8658"
      : "IMU indisponivel; treino sem contagem real");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(65, 145);
    lcd.print("Duracao: ");
    lcd.print(elapsed / 60);
    lcd.print(":");
    if (elapsed % 60 < 10) lcd.print("0");
    lcd.print(elapsed % 60);
    lcd.setCursor(65, 190);
    lcd.print("Passos: ");
    lcd.print(steps);
    lcd.setCursor(65, 235);
    lcd.print("Distancia estimada: ");
    lcd.print(steps * 0.72f / 1000.0f, 2);
    lcd.print(" km");
    lcd.fillRoundRect(42, 320, 326, 64, 14, 0x1082);
    lcd.drawRoundRect(42, 320, 326, 64, 14,
                      workoutActive ? TFT_RED : TFT_GREEN);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(112, 347);
    lcd.print(workoutActive ? "ENCERRAR TREINO"
                            : "INICIAR CAMINHADA");
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(158, 480);
    lcd.println("Toque abaixo para voltar");
  }

  void drawSportMode() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(120, 30);
    lcd.println("Modo Esportivo");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(40, 100);
    lcd.println("> Corrida ao Ar Livre");
    lcd.setCursor(40, 140);
    lcd.println("  Caminhada Diaria");
    lcd.setCursor(40, 180);
    lcd.println("  Ciclismo Urbano");
    lcd.setCursor(40, 220);
    lcd.println("  Treino Funcional / Academia");

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(70, 290);
    lcd.println("Selecione para iniciar sessao");
  }
  void drawScreenTimeout() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(55, 70);
    lcd.println("Tempo de Tela");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 180);
    lcd.print(screenTimeoutSeconds);
    lcd.println(" segundos");
    lcd.setTextSize(1);
    lcd.setCursor(55, 260);
    lcd.println("Use + ou - pela Serial para ajustar");
  }

  void drawInstrumentTuner() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 42);
    lcd.println("Afinador Musical");
    lcd.fillRoundRect(42, 120, 326, 68, 14, 0x1082);
    lcd.drawRoundRect(42, 120, 326, 68, 14,
                      phoneCompanionConnected ? TFT_GREEN : TFT_ORANGE);
    lcd.setTextColor(TFT_WHITE, 0x1082);
    lcd.setCursor(109, 148);
    lcd.println("ABRIR NO CELULAR");
    lcd.setTextSize(3);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(128, 230);
    lcd.print(tunerNote);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setCursor(85, 290);
    if (tunerFrequencyHz > 0) {
      lcd.print(tunerFrequencyHz);
      lcd.print(" Hz | ");
      lcd.print(tunerCents > 0 ? "+" : "");
      lcd.print(tunerCents);
      lcd.print(" cents");
    } else {
      lcd.print("Toque no celular e toque uma nota.");
    }
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(55, 360);
    lcd.println(tunerStatus);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(158, 480);
    lcd.print("Toque abaixo para voltar");
  }

  // Driver do Touch Capacitivo CST816T / FT3168 via I2C (SDA=15, SCL=14) com suporte a Gestos/Toque nas Bolinhas
  // Despacha um evento de toque ja interpretado (toque simples ou gesto).
  // gesture: 0x00 = toque, 0x01 = deslizar p/ baixo, 0x02 = deslizar p/ direita,
  //          0x03 = deslizar p/ esquerda, 0x04 = deslizar p/ cima.
  void dispatchTouchEvent(uint16_t touchX, uint16_t touchY, uint8_t gesture) {
    {
      {
        lastActivityTime = millis();  // Acorda a tela e renova timeout

        // Gestos: nao devem acionar botoes sob o ponto onde o dedo iniciou.
        // 2048: deslizar move as pecas. 0x03 esquerda, 0x02 direita, 0x04 cima, 0x01 baixo.
        if (gesture != 0x00 && !screenIsOff && currentScreen == STATE_GAME_2048) {
          int direction = gesture == 0x03 ? 0 : gesture == 0x02 ? 1 : gesture == 0x04 ? 2 : 3;
          move2048Game(direction);
          needsRedraw = true;
          return;
        }
        if (gesture != 0x00 && !screenIsOff) {
          if (currentScreen == STATE_WELCOME || currentScreen == STATE_NOTE_EDITOR) {
            return;  // teclado: deslizes sao ignorados
          }
          if (currentScreen == STATE_WATCH_FACE) {
            // Mostrador: deslizar p/ baixo = Central de Controle; demais deslizes = Menu.
            setScreen(gesture == 0x01 ? STATE_CONTROL_CENTER : STATE_MENU);
            return;
          }
          if (currentScreen == STATE_MENU && (gesture == 0x02 || gesture == 0x03)) {
            // Menu: deslizar p/ esquerda = proxima pagina, p/ direita = anterior.
            if (gesture == 0x03) {
              menuPage = menuPage < MENU_PAGE_COUNT - 1 ? menuPage + 1 : 0;
              menuPageAnimationDirection = -1;
            } else {
              menuPage = menuPage > 0 ? menuPage - 1 : MENU_PAGE_COUNT - 1;
              menuPageAnimationDirection = 1;
            }
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            lastTouchDebounce = millis();
            return;
          }
          if (gesture == 0x03 || gesture == 0x04) return;  // sem uso nas demais telas
          // 0x02 (direita) = voltar, 0x01 (baixo) = Central de Controle:
          // usa coordenadas neutras que ja significam isso em todas as telas.
          if (gesture == 0x02) { touchX = LCD_WIDTH / 2; touchY = 485; }
          else { touchX = LCD_WIDTH / 2; touchY = 10; }
        }

        if (screenIsOff) {
          wakeFromSleep();
          return;
        }

        if (currentScreen == STATE_WELCOME) {
          handleWelcomeTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_WALLPAPERS &&
            touchY >= 88 && touchY <= 412) {
          int col = (touchX - 25) / 130;
          int row = (touchY - 88) / 108;
          if (col >= 0 && col < 3 && row >= 0 && row < 3) {
            int index = row * 3 + col;
            if (index >= 0 && index < WALLPAPER_COUNT) {
              wallpaperIndex = index;
              saveSettings();
              needsRedraw = true;
              return;
            }
          }
        }
        if (currentScreen == STATE_WIFI_ANALYZER) {
          handleWifiAnalyzerTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_WIFI_PASSWORD) {
          handleWifiPasswordTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_SNAKE) {
          handleSnakeTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_GAME_2048) {
          handle2048Touch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_TAMAGOTCHI) {
          handleTamagotchiTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_DICE) {
          handleDiceTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_BREAKOUT) {
          handleBreakoutTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_PASSWORD_GENERATOR) {
          handlePasswordTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_TASK_MANAGER) {
          handleTaskManagerTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_BOARD_VIEWER) {
          handleBoardViewerTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_GPIO_MANAGER ||
            currentScreen == STATE_SERVICE_MANAGER) {
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_MENU);
          }
          return;
        }
        if (currentScreen == STATE_VOICE_NOTES) {
          handleNotesListTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_NOTE_EDITOR) {
          handleNotesEditorTouch(touchX, touchY);
          return;
        }
        if (currentScreen == STATE_GPS_TRACKER) {
          if (gesture == 0x02 || touchY > 470) {
            setScreen(STATE_MENU);
            return;
          }
          if (touchY >= 420 && touchY <= 460) {
            bool satelliteDataFresh = gpsLastSatelliteUpdate != 0 &&
              millis() - gpsLastSatelliteUpdate <= 10000UL;
            size_t satelliteCount =
              satelliteDataFresh ? gpsSatelliteCount : 0;
            size_t pageCount = (satelliteCount + 11) / 12;
            if (pageCount > 1 && touchX < 110 && gpsSatellitePage > 0) {
              --gpsSatellitePage;
              needsRedraw = true;
            } else if (pageCount > 1 && touchX > 300 &&
                       gpsSatellitePage + 1 < pageCount) {
              ++gpsSatellitePage;
              needsRedraw = true;
            }
            return;
          }
          if (touchY > 450) {
            setScreen(STATE_MENU);
          }
          return;
        }
        if (currentScreen == STATE_BLE_MEDIA_CTRL) {
          if (gesture == 0x02 || touchY > 460) {
            setScreen(STATE_MENU);
            return;
          }
          if (touchY >= 94 && touchY <= 152) {
            sendConsumerControl(touchX < LCD_WIDTH / 2 ? 0x00EA : 0x00E9);
          } else if (touchY >= 174 && touchY <= 236) {
            if (touchX < 140) {
              sendConsumerControl(0x00B6);
            } else if (touchX < 270) {
              sendConsumerControl(0x00CD);
            } else {
              sendConsumerControl(0x00B5);
            }
          } else if (touchY >= 258 && touchY <= 318) {
            sendConsumerControl(0x00E9);
          } else if (touchY >= 338 && touchY <= 398) {
            sendPhoneCompanionCommand("FIND");
          }
          return;
        }
        if (currentScreen == STATE_PHONE_CALENDAR ||
            currentScreen == STATE_PHONE_NOTIFICATIONS) {
          if (gesture == 0x02 || touchY > 460) {
            setScreen(STATE_MENU);
          }
          return;
        }
        if (currentScreen == STATE_AIR_MOUSE) {
          if (gesture == 0x02 || touchY > 460) {
            airMouseEnabled = false;
            airMouseButtons = 0;
            airMouseClickReleaseAt = 0;
            sendAirMouseReport(0, 0, 0, 0);
            setScreen(STATE_MENU);
            return;
          }
          if (touchY >= 122 && touchY <= 190 &&
              touchX >= 95 && touchX <= 315 &&
              airMouseSensorReady && bleHidDevice) {
            airMouseEnabled = !airMouseEnabled;
            airMouseLastSampleMillis = 0;
            airMouseRemainderX = 0.0f;
            airMouseRemainderY = 0.0f;
            if (!airMouseEnabled) {
              airMouseButtons = 0;
              airMouseClickReleaseAt = 0;
              sendAirMouseReport(0, 0, 0, 0);
            }
            needsRedraw = true;
            return;
          }
          if (touchY >= 235 && touchY <= 277) {
            if (touchX < 140) {
              airMouseSensitivity = max(1.0f, airMouseSensitivity - 0.5f);
            } else if (touchX > 270) {
              airMouseSensitivity = min(10.0f, airMouseSensitivity + 0.5f);
            } else {
              return;
            }
            needsRedraw = true;
            return;
          }
          if (airMouseEnabled && airMouseClientConnected &&
              touchY >= 333 && touchY <= 391) {
            airMouseButtons = touchX < LCD_WIDTH / 2 ? 0x01 : 0x02;
            sendAirMouseReport(airMouseButtons, 0, 0, 0);
            airMouseClickReleaseAt = millis() + 80UL;
            return;
          }
          return;
        }

        if (currentScreen == STATE_STEP_COUNTER) {
          if (gesture == 0x02 || touchY > 450) {
            setScreen(STATE_MENU);
          } else if (touchY >= 300 && touchY <= 358) {
            workoutStartedAt = millis();
            workoutStartSteps = dailyStepCount;
            workoutElapsedSeconds = 0;
            workoutActive = true;
            setScreen(STATE_WORKOUT);
          } else if (touchY >= 373 && touchY <= 431) {
            setScreen(STATE_SLEEP_MONITOR);
          }
          return;
        }
        if (currentScreen == STATE_SLEEP_MONITOR) {
          if (gesture == 0x02 || touchY > 450) {
            setScreen(STATE_MENU);
          } else if (touchY >= 330 && touchY <= 394) {
            toggleSleepTracking();
          }
          return;
        }
        if (currentScreen == STATE_WORKOUT) {
          if (gesture == 0x02 || touchY > 450) {
            if (workoutActive) finishWorkout();
            setScreen(STATE_MENU);
          } else if (touchY >= 320 && touchY <= 384) {
            if (workoutActive) {
              finishWorkout();
            } else {
              workoutStartedAt = millis();
              workoutStartSteps = dailyStepCount;
              workoutElapsedSeconds = 0;
              workoutActive = true;
            }
            needsRedraw = true;
          }
          return;
        }
        if (currentScreen == STATE_VOICE_ASSISTANT) {
          if (gesture == 0x02 || touchY > 450) {
            setScreen(STATE_MENU);
          } else if (touchY >= 130 && touchY <= 214) {
            if (phoneCompanionConnected) {
              sendPhoneCompanionCommand("VOICE");
              voiceAssistantStatus = "Abra o aviso no celular para falar.";
            } else {
              voiceAssistantStatus = "Companion desconectado.";
            }
            needsRedraw = true;
          }
          return;
        }
        if (currentScreen == STATE_INSTRUMENT_TUNER) {
          if (gesture == 0x02 || touchY > 450) {
            sendPhoneCompanionCommand("TUNER_STOP");
            setScreen(STATE_MENU);
          } else if (touchY >= 120 && touchY <= 188) {
            if (phoneCompanionConnected) {
              tunerStatus = "Toque no aviso do celular para iniciar.";
              sendPhoneCompanionCommand("TUNER");
            } else {
              tunerStatus = "Companion desconectado.";
            }
            needsRedraw = true;
          }
          return;
        }
        if (currentScreen == STATE_WEATHER &&
            touchY >= 390 && touchY <= 445) {
          updateGpsReceiver();
          lastWeatherAttemptAt = millis();
          refreshWeather();
          needsRedraw = true;
          return;
        }
        if (currentScreen == STATE_INSTALLED_PACKAGE) {
          if (gesture == 0x02 || touchY > 460) {
            setScreen(STATE_INSTALLED_APPS);
            return;
          }
          if (touchY >= 405 && touchY <= 455) {
            String path = String("/apps/installed/") +
                          selectedPackageId + ".json";
            File packageFile = LittleFS.open(path, "r");
            if (packageFile && packageFile.size() <= 2048) {
              JsonDocument manifest;
              DeserializationError error =
                deserializeJson(manifest, packageFile);
              packageFile.close();
              if (!error &&
                  validateAppManifest(manifest, selectedPackageId) &&
                  String(manifest["kind"] | "") == "miniapp") {
                launchMiniAppTarget(manifest["target"] | "");
              }
            } else if (packageFile) {
              packageFile.close();
            }
            return;
          }
        }

        if (currentScreen == STATE_APP_STORE &&
            touchY >= 100 && touchY <= 362) {
          size_t row = appStorePage * 3 + (touchY - 100) / 92;
          if (row < appPackageCount &&
              (touchY - 100) % 92 < 78) {
            if (touchX < 270) {
              if (appPackages[row].installed) {
                launchInstalledPackage(appPackages[row].id);
              } else {
                appStoreStatus = "Instale o app para abri-lo";
                needsRedraw = true;
              }
            } else if (appPackages[row].installed) {
              uninstallAppPackage(row);
            } else {
              installAppPackage(row);
            }
            return;
          }
        }
        if (currentScreen == STATE_APP_STORE &&
            touchY >= 390 && touchY <= 445) {
          size_t pageCount = (appPackageCount + 2) / 3;
          if (touchX < LCD_WIDTH / 2 && appStorePage > 0) {
            --appStorePage;
            needsRedraw = true;
          } else if (touchX >= LCD_WIDTH / 2 &&
                     appStorePage + 1 < pageCount) {
            ++appStorePage;
            needsRedraw = true;
          }
          return;
        }

        if (currentScreen == STATE_INSTALLED_APPS &&
            touchY >= 100 && touchY <= 362) {
          size_t visibleRow = (touchY - 100) / 92;
          size_t targetRow = installedAppsPage * 3 + visibleRow;
          size_t row = 0;
          for (size_t i = 0; i < appPackageCount; ++i) {
            if (!appPackages[i].installed) continue;
            if (row == targetRow && (touchY - 100) % 92 < 78) {
              launchInstalledPackage(appPackages[i].id);
              return;
            }
            ++row;
          }
        }
        if (currentScreen == STATE_INSTALLED_APPS &&
            touchY >= 390 && touchY <= 445) {
          size_t installedCount = 0;
          for (size_t i = 0; i < appPackageCount; ++i) {
            if (appPackages[i].installed) ++installedCount;
          }
          size_t pageCount = (installedCount + 2) / 3;
          if (touchX < LCD_WIDTH / 2 && installedAppsPage > 0) {
            --installedAppsPage;
            needsRedraw = true;
          } else if (touchX >= LCD_WIDTH / 2 &&
                     installedAppsPage + 1 < pageCount) {
            ++installedAppsPage;
            needsRedraw = true;
          }
          return;
        }

        if (currentScreen == STATE_BLEEP_MIXER) {
          if (touchX >= 25 && touchX <= 385 &&
              ((touchY >= 110 && touchY <= 215) ||
               (touchY >= 245 && touchY <= 350))) {
            uint16_t noteFrequencies[4] = {262, 330, 392, 523};
            int column = touchX < LCD_WIDTH / 2 ? 0 : 1;
            int row = touchY < 240 ? 0 : 1;
            playBleepTone(noteFrequencies[row * 2 + column]);
            return;
          } else if (touchY >= 395 && touchY <= 445) {
            if (touchX < 140) {
              soundLevel = max(0, soundLevel - 10);
            } else if (touchX > 270) {
              soundLevel = min(100, soundLevel + 10);
            } else {
              bleepMuted = !bleepMuted;
            }
            saveSettings();
            needsRedraw = true;
            return;
          }
        }

        if (currentScreen == STATE_I2C_SCANNER) {
          if (touchY >= 395 && touchY <= 445) {
            scanI2CDevices();
            needsRedraw = true;
            return;
          }
        }

        if (currentScreen == STATE_CONTROL_CENTER) {
          if (touchX >= 50 && touchX <= 180 && touchY >= 90 && touchY <= 170) {
            screenBrightness = screenBrightness >= 230 ? 60 : min(255, screenBrightness + 30);
            applyScreenBrightness();
          } else if (touchX >= 230 && touchX <= 360 && touchY >= 90 && touchY <= 170) {
            theaterMode = !theaterMode;
            applyScreenBrightness();
          } else if (touchX >= 50 && touchX <= 180 && touchY >= 190 && touchY <= 270) {
            bluetoothEnabled = !bluetoothEnabled;
          } else if (touchX >= 230 && touchX <= 360 && touchY >= 190 && touchY <= 270) {
            setScreen(STATE_FLASHLIGHT);
            return;
          } else if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_WATCH_FACE);
            return;
          }

          saveSettings();
          needsRedraw = true;
          return;
        }

        if (currentScreen == STATE_BRIGHTNESS_CTRL ||
            currentScreen == STATE_POWER_SAVING) {
          if (touchY >= 137 && touchY <= 191) {
            if (touchX >= 35 && touchX <= 127) {
              screenBrightness = constrain(screenBrightness - 15, 0, 255);
            } else if (touchX >= 285 && touchX <= 377) {
              screenBrightness = constrain(screenBrightness + 15, 0, 255);
            } else if (touchX >= 160 && touchX <= 252) {
              screenBrightness = 180;
            } else {
              return;
            }
            applyScreenBrightness();
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchY >= 207 && touchY <= 265) {
            if (touchX >= 30 && touchX <= 200) {
              powerSavingMode = !powerSavingMode;
              applyScreenBrightness();
            } else if (touchX >= 210 && touchX <= 380) {
              aodEnabled = !aodEnabled;
            } else {
              return;
            }
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchY >= 282 && touchY <= 330) {
            if (touchX >= 30 && touchX <= 95) {
              screenTimeoutSeconds = max(5, screenTimeoutSeconds - 5);
            } else if (touchX >= 315 && touchX <= 380) {
              screenTimeoutSeconds = min(60, screenTimeoutSeconds + 5);
            } else {
              return;
            }
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_SETTINGS);
            return;
          }
        }

        if (currentScreen == STATE_DATE_TIME_SETTINGS) {
          if (touchY >= 78 && touchY <= 365) {
            int field = (touchY - 78) / 49;
            if (field >= 0 && field < 6) {
              if (touchX >= 230 && touchX <= 282) {
                adjustDateTimeField(field, -1);
                needsRedraw = true;
              } else if (touchX >= 305 && touchX <= 357) {
                adjustDateTimeField(field, 1);
                needsRedraw = true;
              }
            }
            return;
          }
          if (touchY >= 383 && touchY <= 430) {
            if (touchX >= 25 && touchX <= 200) {
              saveDateTimeDraft();
            } else if (touchX >= 210 && touchX <= 385) {
              requestNtpSync();
            }
            return;
          }
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_SETTINGS);
            return;
          }
        }

        if (currentScreen == STATE_SOUND_CTRL) {
          if (touchY >= 235 && touchY <= 300) {
            if (touchX >= 35 && touchX <= 127) {
              soundLevel = max(0, soundLevel - 5);
            } else if (touchX >= 285 && touchX <= 377) {
              soundLevel = min(100, soundLevel + 5);
            } else if (touchX >= 160 && touchX <= 252) {
              bleepMuted = !bleepMuted;
            } else {
              return;
            }
            saveSettings();
            if (bleepAudioReady) {
              uint8_t codecVolume = soundLevel == 0
                ? 0
                : static_cast<uint8_t>((soundLevel * 256 / 100) - 1);
              if (!writeBleepCodecRegister(0x32, codecVolume)) {
                bleepStatus = "Falha ao ajustar volume";
                Serial.println("Som: falha ao ajustar o volume do ES8311.");
              }
            }
            needsRedraw = true;
            return;
          }
          if (touchY >= 335 && touchY <= 400) {
            playBleepTone(523);
            return;
          }
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_SETTINGS);
            return;
          }
        }

        if (currentScreen == STATE_NOTIFICATION_SETTINGS) {
          if (touchX >= 30 && touchX <= 380 &&
              touchY >= 105 && touchY <= 183) {
            notificationsEnabled = !notificationsEnabled;
            notificationSettingsStatus = "Preferencias salvas";
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchX >= 30 && touchX <= 380 &&
              touchY >= 200 && touchY <= 278) {
            notificationSoundsEnabled = !notificationSoundsEnabled;
            notificationSettingsStatus = "Preferencias salvas";
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchX >= 85 && touchX <= 327 &&
              touchY >= 315 && touchY <= 375) {
            if (!notificationsEnabled) {
              notificationSettingsStatus = "Ative notificacoes primeiro";
            } else if (!notificationSoundsEnabled) {
              notificationSettingsStatus = "Som de alerta desativado";
            } else if (bleepMuted || soundLevel == 0) {
              notificationSettingsStatus = "Som geral esta silenciado";
            } else {
              notificationSettingsStatus = "Reproduzindo teste de alerta";
              playBleepTone(880);
            }
            needsRedraw = true;
            return;
          }
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_SETTINGS);
            return;
          }
        }

        if (currentScreen == STATE_SETTINGS &&
            touchX >= 240 && touchX <= 400 &&
            touchY >= 130 && touchY <= 150) {
          appLanguage = (appLanguage + 1) % LANG_COUNT;
          saveSettings();
          needsRedraw = true;
          return;
        }
        if (currentScreen == STATE_SETTINGS &&
            touchX >= 40 && touchX <= 370 &&
            touchY >= 70 && touchY <= 96) {
          if (touchX < LCD_WIDTH / 2) {
            screenBrightness = constrain(screenBrightness - 15, 0, 255);
          } else {
            screenBrightness = constrain(screenBrightness + 15, 0, 255);
          }
          applyScreenBrightness();
          saveSettings();
          needsRedraw = true;
          return;
        }

        if (currentScreen == STATE_SETTINGS &&
            touchY >= 397 && touchY <= 445) {
          if (touchX >= 4 && touchX <= 82) {
            setScreen(STATE_BRIGHTNESS_CTRL);
          } else if (touchX >= 85 && touchX <= 163) {
            setScreen(STATE_SOUND_CTRL);
          } else if (touchX >= 166 && touchX <= 244) {
            initializeDateTimeDraft();
            setScreen(STATE_DATE_TIME_SETTINGS);
          } else if (touchX >= 247 && touchX <= 325) {
            setScreen(STATE_NOTIFICATION_SETTINGS);
          } else if (touchX >= 328 && touchX <= 406) {
            setScreen(STATE_APPEARANCE_SETTINGS);
          }
          return;
        }

        if (currentScreen == STATE_SETTINGS &&
            touchX >= 40 && touchX <= 370 &&
            touchY >= 185 && touchY <= 214) {
          editingUserName = true;
          nameEditReturnScreen = STATE_SETTINGS;
          nameInput = userName;
          nameStatus = "";
          setScreen(STATE_WELCOME);
          return;
        }

        if (currentScreen == STATE_SETTINGS &&
            touchX >= 40 && touchX <= 370 &&
            touchY >= 215 && touchY <= 260) {
          selectFont(touchX < LCD_WIDTH / 2 ? -1 : 1);
          return;
        }

        if (currentScreen == STATE_SETTINGS &&
            touchX >= 40 && touchX <= 370 &&
            touchY >= 265 && touchY <= 380) {
          if (updateAvailable) {
            installFirmwareUpdate();
          } else {
            updateStatusMessage = "Verificando...";
            needsRedraw = true;
            checkForFirmwareUpdate();
          }
          return;
        }

        if (currentScreen == STATE_APPEARANCE_SETTINGS) {
          if (touchY >= 96 && touchY <= 142) {
            for (int i = 0; i < APPEARANCE_COLOR_COUNT; ++i) {
              int centerX = 50 + i * 62;
              if (abs(static_cast<int>(touchX) - centerX) <= 23) {
                appearanceColorIndex = i;
                saveSettings();
                needsRedraw = true;
                return;
              }
            }
          }
          if (touchY >= 201 && touchY <= 259) {
            if (touchX >= 32 && touchX <= 104) {
              watchFaceStyle =
                (watchFaceStyle - 1 + WATCH_FACE_STYLE_COUNT) %
                WATCH_FACE_STYLE_COUNT;
            } else if (touchX >= 306 && touchX <= 378) {
              watchFaceStyle =
                (watchFaceStyle + 1) % WATCH_FACE_STYLE_COUNT;
            } else {
              return;
            }
            saveSettings();
            needsRedraw = true;
            return;
          }
          if (touchY >= 336 && touchY <= 394) {
            if (touchX >= 32 && touchX <= 104) {
              selectFont(-1);
            } else if (touchX >= 306 && touchX <= 378) {
              selectFont(1);
            }
            return;
          }
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_SETTINGS);
            return;
          }
          return;
        }

        // Toque simples no mostrador abre o Menu (antes nao havia rota de entrada).
        if (currentScreen == STATE_WATCH_FACE && gesture == 0x00) {
          if (touchY < 50) setScreen(STATE_CONTROL_CENTER);
          else setScreen(STATE_MENU);
          return;
        }

        // Se houver gesto de deslizar para baixo (Swipe Down - Gesto 0x01 ou 0x10 dependendo do firmware do chip) ou toque superior, abre Central de Controle
        if (gesture == 0x01 || touchY < 50) {
          setScreen(STATE_CONTROL_CENTER);
          return;
        }

        // Navegacao principal pelas paginas do menu
        if (currentScreen == STATE_MENU) {
          if (touchY >= 451 && touchY <= 490 && touchX < 100) {
            menuPage = menuPage > 0 ? menuPage - 1 : 0;
            menuPageAnimationDirection = 1;
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            return;
          }
          if (touchY >= 451 && touchY <= 490 && touchX >= 382) {
            menuPage = menuPage < MENU_PAGE_COUNT - 1
              ? menuPage + 1 : MENU_PAGE_COUNT - 1;
            menuPageAnimationDirection = -1;
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            return;
          }
          if (touchY >= 451 && touchY <= 490 &&
              touchX >= 130 && touchX <= 375) {
            int targetPage = (touchX - 130) / 24;
            if (targetPage >= 0 && targetPage < MENU_PAGE_COUNT &&
                targetPage != menuPage) {
              menuPageAnimationDirection =
                targetPage > menuPage ? -1 : 1;
              menuPage = targetPage;
              menuPageAnimationUntil = millis() + 240;
              needsRedraw = true;
            }
            return;
          }

          int col = -1;
          if (menuPage == 8) {
            if (touchX >= 82 && touchX <= 194) col = 0;
            else if (touchX >= 216 && touchX <= 328) col = 1;
          } else {
            if (touchX >= 20 && touchX <= 132) col = 0;
            else if (touchX >= 148 && touchX <= 260) col = 1;
            else if (touchX >= 276 && touchX <= 388) col = 2;
          }

          int row = -1;
          if (touchY >= 100 && touchY <= 196) row = 0;
          else if (touchY >= 212 && touchY <= 308) row = 1;
          else if (touchY >= 324 && touchY <= 420) row = 2;

          if (col >= 0 && row >= 0) {
            if (menuPage >= 4 && menuPage < 8 && row != 1) return;
            if (menuPage == 8 && row > 1) return;
            int tile = menuPage == 8 ? row * 2 + col :
                       menuPage >= 4 ? col : row * 3 + col;
            menuSelectedTile = tile;
            menuSelectionUntil = millis() + 180;

            if (menuPage == 0) {
              if (tile == 0) setScreen(STATE_MEDIA_PLAYER);
              else if (tile == 1) setScreen(STATE_GALLERY);
              else if (tile == 2) setScreen(STATE_WEATHER);
              else if (tile == 3) setScreen(STATE_HEARTRATE_SPO2);
              else if (tile == 4) setScreen(STATE_STEP_COUNTER);
              else if (tile == 5) setScreen(STATE_ALARM);
              else if (tile == 6) setScreen(STATE_TIMER);
              else if (tile == 7) setScreen(STATE_SETTINGS);
              else if (tile == 8) setScreen(STATE_ABOUT);
            } else if (menuPage == 1) {
              if (tile == 0) setScreen(STATE_STOPWATCH);
              else if (tile == 1) setScreen(STATE_POMODORO);
              else if (tile == 2) setScreen(STATE_CALCULATOR);
              else if (tile == 3) setScreen(STATE_VOICE_RECORDER);
              else if (tile == 4) setScreen(STATE_REAL_COMPASS);
              else if (tile == 5) setScreen(STATE_FLASHLIGHT);
              else if (tile == 6) setScreen(STATE_CONNECTIVITY);
              else if (tile == 7) setScreen(STATE_WIFI_ANALYZER);
              else if (tile == 8) setScreen(STATE_TODO_LIST);
            } else if (menuPage == 2) {
              if (tile == 0) openPreferBuiltin("bleep-mixer", STATE_BLEEP_MIXER);
              else if (tile == 1) openPreferBuiltin("gps-viewer", STATE_GPS_VIEWER);
              else if (tile == 2) {
                launchInstalledPackage("i2c-scanner");
              } else if (tile == 3) setScreen(STATE_INSTRUMENT_TUNER);
              else if (tile == 4) setScreen(STATE_BT_SCANNER);
              else if (tile == 5) setScreen(STATE_RPM_TACHOMETER);
              else if (tile == 6) setScreen(STATE_ENV_MONITOR);
              else if (tile == 7) setScreen(STATE_WIFI_SNIFFER);
              else if (tile == 8) setScreen(STATE_ASTRO_COMPASS);
            } else if (menuPage == 3) {
              if (tile == 0) {
                openAppCatalogScreen(STATE_APP_STORE);
              } else if (tile == 1) {
                openAppCatalogScreen(STATE_INSTALLED_APPS);
              } else if (tile == 2) setScreen(STATE_GPS_TRACKER);
              else if (tile == 3) setScreen(STATE_VOICE_NOTES);
              else if (tile == 4) setScreen(STATE_UNIT_CONVERTER);
              else if (tile == 5) setScreen(STATE_SOS_FLASHLIGHT);
              else if (tile == 6) setScreen(STATE_BLE_MEDIA_CTRL);
              else if (tile == 7) setScreen(STATE_EMF_METER);
              else if (tile == 8) setScreen(STATE_GPS_VIEWER);
            } else if (menuPage == 4) {
              if (tile == 0) {
                resetSnakeGame();
                setScreen(STATE_SNAKE);
              } else if (tile == 1) {
                reset2048Game();
                setScreen(STATE_GAME_2048);
              } else if (tile == 2) {
                setScreen(STATE_TAMAGOTCHI);
              }
            } else if (menuPage == 5 && tile == 1) {
              airMouseEnabled = false;
              airMouseRemainderX = 0.0f;
              airMouseRemainderY = 0.0f;
              setScreen(STATE_AIR_MOUSE);
            } else if (menuPage == 6 && tile == 0) {
              setScreen(STATE_PHONE_CALENDAR);
            } else if (menuPage == 6 && tile == 1) {
              setScreen(STATE_PHONE_NOTIFICATIONS);
            } else if (menuPage == 7 && tile == 0) {
              setScreen(STATE_DICE);
            } else if (menuPage == 7 && tile == 1) {
              resetBreakout();
              setScreen(STATE_BREAKOUT);
            } else if (menuPage == 7 && tile == 2) {
              generatedPassword = "";
              passwordStatus = "";
              setScreen(STATE_PASSWORD_GENERATOR);
            } else if (menuPage == 8 && tile == 0) {
              setScreen(STATE_GPIO_MANAGER);
            } else if (menuPage == 8 && tile == 1) {
              taskSnapshotPage = 0;
              refreshTaskSnapshot();
              setScreen(STATE_TASK_MANAGER);
            } else if (menuPage == 8 && tile == 2) {
              setScreen(STATE_SERVICE_MANAGER);
            } else if (menuPage == 8 && tile == 3) {
              setScreen(STATE_BOARD_VIEWER);
            } else if (menuPage == 9 && tile == 0) {
              setScreen(STATE_SLEEP_MONITOR);
            } else if (menuPage == 9 && tile == 1) {
              workoutStartedAt = millis();
              workoutStartSteps = dailyStepCount;
              workoutElapsedSeconds = 0;
              workoutActive = true;
              setScreen(STATE_WORKOUT);
            } else if (menuPage == 9 && tile == 2) {
              setScreen(STATE_VOICE_ASSISTANT);
            }
          }
          needsRedraw = true;
          lastTouchDebounce = millis();
        } else {
          // Em qualquer submenu, toque na parte inferior da tela (< 450) ou swipe para a direita volta ao menu
          if (touchY > 450 || gesture == 0x02) {
            if (currentScreen == STATE_ABOUT &&
                previousScreen == STATE_SETTINGS) {
              setScreen(STATE_SETTINGS);
            } else {
              setScreen(STATE_MENU);
            }
          }
        }
      }
    }
  }

  // ---------------------------------------------------------------
  // Driver do touch FT3168 (Waveshare ESP32-S3-Touch-AMOLED-2.06)
  // I2C 0x38 (SDA=15, SCL=14), INT=GPIO38, RESET=GPIO9.
  // Registros: 0x02 = numero de toques, 0x03..0x06 = X/Y do ponto 1.
  // O chip nao entrega gestos confiaveis, entao o swipe e detectado por software.
  // ---------------------------------------------------------------
  static constexpr uint8_t TOUCH_I2C_ADDR = 0x38;
  static constexpr int TOUCH_RESET_PIN = 9;
  static constexpr int SWIPE_MIN_DISTANCE = 70;
  static constexpr unsigned long TOUCH_POLL_MS = 10;
  static constexpr unsigned long TOUCH_HOLD_REPEAT_MS = 120;

  static bool touchPresent = false;
  static bool touchActive = false;
  static bool touchSwallow = false;  // toque que apenas acordou a tela
  static uint16_t touchStartX = 0, touchStartY = 0;
  static uint16_t touchLastX = 0, touchLastY = 0;
  static unsigned long touchLastPoll = 0;
  static unsigned long touchLastRepeat = 0;
  static uint8_t touchFailCount = 0;

  void initTouchFT3168() {
    pinMode(TOUCH_RESET_PIN, OUTPUT);
    digitalWrite(TOUCH_RESET_PIN, LOW);
    delay(10);
    digitalWrite(TOUCH_RESET_PIN, HIGH);
    delay(50);
    Wire.beginTransmission(TOUCH_I2C_ADDR);
    touchPresent = (Wire.endTransmission() == 0);
    Serial.println(touchPresent
      ? "[TOUCH] FT3168 detectado em 0x38."
      : "[TOUCH] FT3168 NAO respondeu em 0x38.");
  }

  // Le o toque atual. Retorna true se a leitura I2C funcionou.
  static bool readTouchFT3168(bool &pressed, uint16_t &x, uint16_t &y) {
    Wire.beginTransmission(TOUCH_I2C_ADDR);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<int>(TOUCH_I2C_ADDR), 5) < 5) return false;
    uint8_t points = Wire.read() & 0x0F;
    uint8_t xH = Wire.read();
    uint8_t xL = Wire.read();
    uint8_t yH = Wire.read();
    uint8_t yL = Wire.read();
    pressed = points > 0 && points < 6;
    if (pressed) {
      x = (static_cast<uint16_t>(xH & 0x0F) << 8) | xL;
      y = (static_cast<uint16_t>(yH & 0x0F) << 8) | yL;
      if (x >= LCD_WIDTH) x = LCD_WIDTH - 1;
      if (y >= LCD_HEIGHT) y = LCD_HEIGHT - 1;
    }
    return true;
  }

  void handleTouchCST816T() {
    if (!touchPresent) return;
    unsigned long now = millis();
    if (now - touchLastPoll < TOUCH_POLL_MS) return;
    touchLastPoll = now;

    bool pressed = false;
    uint16_t x = touchLastX, y = touchLastY;
    if (!readTouchFT3168(pressed, x, y)) {
      // Falhas I2C isoladas nao devem travar um toque em andamento.
      if (touchFailCount < 255) ++touchFailCount;
      if (touchFailCount > 25 && touchActive) touchActive = false;
      return;
    }
    touchFailCount = 0;

    if (pressed) {
      touchLastX = x;
      touchLastY = y;
      lastActivityTime = now;
      if (!touchActive) {
        touchActive = true;
        touchStartX = x;
        touchStartY = y;
        touchLastRepeat = now;
        if (screenIsOff) {
          // O primeiro toque so acorda a tela e nao aciona nada.
          wakeFromSleep();
          touchSwallow = true;
          return;
        }
        touchSwallow = false;
        // Jogos de acao respondem imediatamente ao toque inicial.
        if (currentScreen == STATE_BREAKOUT || currentScreen == STATE_SNAKE) {
          dispatchTouchEvent(x, y, 0x00);
        }
      } else if (!touchSwallow &&
                 (currentScreen == STATE_BREAKOUT || currentScreen == STATE_SNAKE) &&
                 now - touchLastRepeat >= TOUCH_HOLD_REPEAT_MS) {
        // Segurar o dedo repete o comando (raquete do Breakout).
        touchLastRepeat = now;
        dispatchTouchEvent(x, y, 0x00);
      }
      return;
    }

    if (!touchActive) return;
    touchActive = false;  // dedo levantado: interpreta toque ou gesto
    if (touchSwallow) {
      touchSwallow = false;
      return;
    }
    if (currentScreen == STATE_BREAKOUT || currentScreen == STATE_SNAKE) {
      // Sem swipe nos jogos de acao, exceto para sair com deslize p/ direita.
      if (touchLastX > touchStartX && touchLastX - touchStartX > 140) {
        dispatchTouchEvent(touchStartX, touchStartY, 0x02);
      }
      return;
    }

    int dx = static_cast<int>(touchLastX) - static_cast<int>(touchStartX);
    int dy = static_cast<int>(touchLastY) - static_cast<int>(touchStartY);
    uint8_t gesture = 0x00;
    if (abs(dx) >= SWIPE_MIN_DISTANCE || abs(dy) >= SWIPE_MIN_DISTANCE) {
      if (abs(dx) >= abs(dy)) gesture = dx > 0 ? 0x02 : 0x03;
      else gesture = dy > 0 ? 0x01 : 0x04;
    }
    dispatchTouchEvent(touchStartX, touchStartY, gesture);
  }

  void drawControlCenter() {
    lcd.fillScreen(TFT_BLACK);
    // Painel estilo vidro fumê / cinza escuro
    lcd.fillRect(20, 20, 370, 460, 0x18E3);  // cinza escuro elegante

    lcd.setTextColor(TFT_WHITE, 0x18E3);
    lcd.setTextSize(2);
    lcd.setCursor(120, 40);
    lcd.println("Central de Controle");

    // Atalhos rápidos (Brilho, Silencioso, Bateria, Configs)
    lcd.fillRoundRect(50, 90, 130, 80, 10, TFT_BLUE);
    lcd.setTextColor(TFT_WHITE, TFT_BLUE);
    lcd.setTextSize(1);
    lcd.setCursor(70, 120);
    lcd.print("Brilho: ");
    lcd.print((screenBrightness * 100) / 255);
    lcd.println("%");

    lcd.fillRoundRect(230, 90, 130, 80, 10, TFT_DARKGREY);
    lcd.setTextColor(TFT_WHITE, TFT_DARKGREY);
    lcd.setCursor(260, 120);
    lcd.println(theaterMode ? "Teatro ON" : "Modo Teatro");

    lcd.fillRoundRect(50, 190, 130, 80, 10, TFT_GREEN);
    lcd.setTextColor(TFT_WHITE, TFT_GREEN);
    lcd.setCursor(80, 220);
    lcd.println(bluetoothEnabled ? "Bluetooth ON" : "Bluetooth OFF");

    lcd.fillRoundRect(230, 190, 130, 80, 10, TFT_MAGENTA);
    lcd.setTextColor(TFT_WHITE, TFT_MAGENTA);
    lcd.setCursor(260, 220);
    lcd.println("Flashlight");

    // Bateria e Autonomia
    int batteryPercent = readBatteryPercent();
    lcd.drawRect(50, 310, 310, 50, TFT_WHITE);
    if (batteryPercent >= 0) {
      int fillWidth = (300 * batteryPercent) / 100;
      uint16_t batteryColor = batteryPercent <= 15 ? TFT_RED : TFT_GREEN;
      lcd.fillRect(55, 315, fillWidth, 40, batteryColor);
      lcd.setTextColor(TFT_WHITE, 0x18E3);
      lcd.setTextSize(1);
      lcd.setCursor(150, 330);
      lcd.print("Bateria: ");
      lcd.print(batteryPercent);
      lcd.println("%");
    } else {
      lcd.setTextColor(TFT_WHITE, 0x18E3);
      lcd.setTextSize(1);
      lcd.setCursor(130, 330);
      lcd.println("Bateria indisponivel");
    }

    lcd.setTextColor(TFT_LIGHTGREY, 0x18E3);
    lcd.setCursor(115, 400);
    lcd.println("Deslize para fechar");
  }

  void drawAppGridMenu() {
    lcd.fillScreen(TFT_BLACK);

    // Barra de status superior (Hora / Bateria)
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(30, 15);
    lcd.println("10:42");
    lcd.setCursor(330, 15);
    lcd.println("100% 🔋");

    // Título do Menu
    lcd.setTextColor(appearanceAccentColor(), TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 45);
    lcd.println("Menu Principal");

    // Grid estilo Windows/Apple (Bolinhas coloridas organizadas em grade 3x3)
    // Linha 1 (Y = 130)
    lcd.fillCircle(85, 130, 32, TFT_RED);     // Mídia / Player
    lcd.fillCircle(205, 130, 32, TFT_BLUE);   // Galeria
    lcd.fillCircle(325, 130, 32, TFT_GREEN);  // Clima / NTP

    // Linha 2 (Y = 240)
    lcd.fillCircle(85, 240, 32, TFT_YELLOW);    // Saúde / Batimentos
    lcd.fillCircle(205, 240, 32, TFT_MAGENTA);  // Esportes / Passos
    lcd.fillCircle(325, 240, 32, TFT_ORANGE);   // Ferramentas / Alarme

    // Linha 3 (Y = 350)
    lcd.fillCircle(85, 350, 32, appearanceAccentColor());  // Cronômetro / Timer
    lcd.fillCircle(205, 350, 32, 0x7BEF);   // Configurações
    lcd.fillCircle(325, 350, 32, 0xF81F);   // Sobre / Sistema

    // Rótulos explicativos sob as bolinhas principais
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(65, 430);
    lcd.println("Toque nas bolinhas para navegar");
  }

  // -----------------------------------------------------------------
  // MOTOR DE ANIMAÇÕES FLUIDAS (TRANSIÇÕES E ELEMENTOS DINÂMICOS)
  // -----------------------------------------------------------------

  void drawSmoothTransitionAnimation() {
    // Simula animação de expansão de círculo (zoom-in / fade in) ao abrir um app
    for (int r = 10; r < 300; r += 40) {
      lcd.drawCircle(205, 250, r, TFT_BLUE);
      delay(15);
    }
  }

  void drawAnimatedPulseHeart() {
    lcd.fillScreen(TFT_BLACK);

    // Animação de batimento cardíaco pulsante baseada no tempo
    int pulse = (millis() / 250) % 2;
    int radius = pulse == 0 ? 55 : 65;

    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 40);
    lcd.println("Batimento Animado");

    // Desenhar coração pulsante simulado com círculos e triângulo
    lcd.fillCircle(170, 220, radius / 2, TFT_RED);
    lcd.fillCircle(240, 220, radius / 2, TFT_RED);

    lcd.setTextSize(4);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(140, 320);
    lcd.println("78 bpm");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(120, 390);
    lcd.println("Pulsacao em tempo real");
  }

  void drawParticleWaveAnimation() {
    lcd.fillScreen(TFT_BLACK);

    // Animação de ondas de partículas / equalizador fluido
    unsigned long t = millis() / 50;

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(105, 30);
    lcd.println("Ondas Fluidas");

    for (int x = 40; x < 370; x += 15) {
      int h = 40 + 30 * sin((x + t) * 0.1);
      lcd.fillRect(x, 250 - h, 10, h * 2, appearanceAccentColor());
    }

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(110, 420);
    lcd.println("Efeitos visuais ativados");
  }
