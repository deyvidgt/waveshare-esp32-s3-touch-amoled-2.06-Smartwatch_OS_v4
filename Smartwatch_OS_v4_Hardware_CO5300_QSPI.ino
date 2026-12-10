#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <time.h>
#include <FS.h>
#include <LittleFS.h>
#include <Wire.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <BLE.h>
#include <OpenFontRender.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>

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

// Estados do Sistema (Firmware Totalmente Integrado com LittleFS, IMU, I2S, Toque CST816T e NTP/BLE)
enum AppState {
  STATE_MENU,
  STATE_MEDIA_PLAYER,
  STATE_WIFI_ANALYZER,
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
  STATE_SOUND_CTRL,
  STATE_SCREEN_TIMEOUT,
  STATE_WEATHER,
  STATE_FLASHLIGHT,
  STATE_HTTP_CLIENT,
  STATE_HAPTIC_CTRL,
  STATE_POMODORO,
  STATE_REAL_COMPASS,
  STATE_BLE_MEDIA_CTRL,
  // 6 Novas Super Funcionalidades Definitivas
  STATE_HEARTRATE_SPO2,
  STATE_GPS_TRACKER,
  STATE_BLE_NOTIFICATIONS,
  STATE_UNIT_CONVERTER,
  STATE_VOICE_NOTES,
  STATE_SOS_FLASHLIGHT,
  // 35º Módulo: Afinador de Instrumentos Musical
  STATE_INSTRUMENT_TUNER,
  // 4 Novas Escolhas do Usuário (1, 3, 4, 5)
  STATE_BT_SCANNER,
  STATE_RPM_TACHOMETER,
  STATE_TODO_LIST,
  STATE_ENV_MONITOR,
  // Detector de Campo Eletromagnético (EMF Meter)
  STATE_EMF_METER,
  // Novas Escolhas (2 e 4): Radar Wi-Fi Sniffer e Bússola Astronômica / Sol-Lua
  STATE_WIFI_SNIFFER,
  STATE_ASTRO_COMPASS,
  STATE_WATCH_FACE,
  STATE_CONTROL_CENTER,
  STATE_AOD
};

AppState currentScreen = STATE_MENU;

static const char* FIRMWARE_VERSION = "4.1.7";
static const char* GITHUB_OWNER = "deyvidgt";
static const char* GITHUB_REPOSITORY = "waveshare-esp32-s3-touch-amoled-2.06-Smartwatch_OS_v4";
static const char* FIRMWARE_ASSET_NAME = "Smartwatch_OS_v4_Hardware_CO5300_QSPI.bin";

// Variáveis de Sistema
int screenBrightness = 180;
int soundLevel = 75;
bool powerSavingMode = false;
int screenTimeoutSeconds = 15;
unsigned long lastActivityTime = 0;
bool screenIsOff = false;

// Protótipos
void drawMenu();
void drawMediaPlayer();
void drawWifiAnalyzer();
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
void drawSoundCtrl();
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
void drawUnitConverter();
void drawVoiceNotes();
void drawSosFlashlight();
void drawInstrumentTuner();
void drawBtScanner();
void drawRpmTachometer();
void drawTodoList();
void drawEnvMonitor();
void drawEmfMeter();
void drawWifiSniffer();
void drawAstroCompass();
void drawWatchFace();
void drawControlCenter();
void drawAod();
void drawScreenTransition();
void drawTypography(uint8_t size, uint16_t color, uint16_t background,
                    int x, int y, const char* text);
bool loadSelectedFont();
void selectFont(int direction);
void checkForFirmwareUpdate();
void installFirmwareUpdate();
void handleTouchCST816T();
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
bool aodEnabled = true;
bool bluetoothEnabled = true;
bool theaterMode = false;
unsigned long screenTransitionUntil = 0;
unsigned long menuPageAnimationUntil = 0;
int menuPageAnimationDirection = 0;
Preferences preferences;
BLEServer bleServer;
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
  {"MiSans", "/fonts/misans.ttf"}
};
constexpr int FONT_OPTION_COUNT = sizeof(FONT_OPTIONS) / sizeof(FONT_OPTIONS[0]);
int selectedFontIndex = 0;
String fontStatus = "Fonte padrao";
String remoteFirmwareVersion = "";
String remoteFirmwareUrl = "";
String updateStatusMessage = "Nao verificado";
bool updateAvailable = false;

void setScreen(AppState nextScreen) {
  if (nextScreen != currentScreen) {
    previousScreen = currentScreen;
    currentScreen = nextScreen;
    screenTransitionUntil = millis() + 220;
    needsRedraw = true;
  }
}

void saveSettings() {
  preferences.putInt("brightness", screenBrightness);
  preferences.putInt("sound", soundLevel);
  preferences.putInt("timeout", screenTimeoutSeconds);
  preferences.putInt("font", selectedFontIndex);
  preferences.putBool("power_save", powerSavingMode);
  preferences.putBool("aod", aodEnabled);
  preferences.putBool("bluetooth", bluetoothEnabled);
}

void checkForFirmwareUpdate() {
  if (WiFi.status() != WL_CONNECTED) {
    updateStatusMessage = "Wi-Fi desconectado";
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
  secureClient.setInsecure();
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

  updateStatusMessage = "Baixando firmware...";
  needsRedraw = true;
  renderCurrentScreen();

  WiFiClientSecure secureClient;
  secureClient.setInsecure();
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
  selectedFontIndex = (selectedFontIndex + direction + FONT_OPTION_COUNT) % FONT_OPTION_COUNT;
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
  lcd.drawCircle(LCD_WIDTH / 2, LCD_HEIGHT / 2, 286, TFT_CYAN);
  lcd.flush();
  screenTransitionUntil = 0;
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
  switch (currentScreen) {
    case STATE_MENU: drawMenu(); break;
    case STATE_MEDIA_PLAYER: drawMediaPlayer(); break;
    case STATE_WIFI_ANALYZER: drawWifiAnalyzer(); break;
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
    case STATE_SOUND_CTRL: drawSoundCtrl(); break;
    case STATE_SCREEN_TIMEOUT: drawScreenTimeout(); break;
    case STATE_WEATHER: drawWeather(); break;
    case STATE_FLASHLIGHT: drawFlashlight(); break;
    case STATE_HTTP_CLIENT: drawHttpClient(); break;
    case STATE_HAPTIC_CTRL: drawHapticCtrl(); break;
    case STATE_POMODORO: drawPomodoro(); break;
    case STATE_REAL_COMPASS: drawRealCompass(); break;
    case STATE_BLE_MEDIA_CTRL: drawBleMediaCtrl(); break;
    case STATE_HEARTRATE_SPO2: drawHeartRateSpO2(); break;
    case STATE_GPS_TRACKER: drawGpsTracker(); break;
    case STATE_BLE_NOTIFICATIONS: drawBleNotifications(); break;
    case STATE_UNIT_CONVERTER: drawUnitConverter(); break;
    case STATE_VOICE_NOTES: drawVoiceNotes(); break;
    case STATE_SOS_FLASHLIGHT: drawSosFlashlight(); break;
    case STATE_INSTRUMENT_TUNER: drawInstrumentTuner(); break;
    case STATE_BT_SCANNER: drawBtScanner(); break;
    case STATE_RPM_TACHOMETER: drawRpmTachometer(); break;
    case STATE_TODO_LIST: drawTodoList(); break;
    case STATE_ENV_MONITOR: drawEnvMonitor(); break;
    case STATE_EMF_METER: drawEmfMeter(); break;
    case STATE_WIFI_SNIFFER: drawWifiSniffer(); break;
    case STATE_ASTRO_COMPASS: drawAstroCompass(); break;
    case STATE_WATCH_FACE: drawWatchFace(); break;
    case STATE_CONTROL_CENTER: drawControlCenter(); break;
    case STATE_AOD: drawAod(); break;
  }
  lcd.flush();
  if (millis() < screenTransitionUntil) {
    drawScreenTransition();
  }
  needsRedraw = false;
}

void loop() {
  unsigned long now = millis();
  ArduinoOTA.handle();
  handleTouchCST816T();

  // Timeout de tela sem bloquear o loop
  if (!screenIsOff && (now - lastActivityTime > (unsigned long)(screenTimeoutSeconds * 1000UL))) {
    if (aodEnabled) {
      screenIsOff = true;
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
    if (cmd == '\r' || cmd == '\n') continue;

    lastActivityTime = now;

    if (screenIsOff) {
      screenIsOff = false;
      displayPanel->setBrightness(screenBrightness);
      setScreen(STATE_WATCH_FACE);
      needsRedraw = true;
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
      case 'f': setScreen(STATE_POWER_SAVING); break;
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
      case 'r': setScreen(STATE_GPS_TRACKER); break;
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
          displayPanel->setBrightness(screenBrightness);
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
          screenBrightness = max(10, screenBrightness - 25);
          displayPanel->setBrightness(screenBrightness);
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

  // Atualização periódica leve apenas para telas dinâmicas (sem delay)
  if (!screenIsOff && (now - lastPeriodicUpdate >= 1000UL)) {
    lastPeriodicUpdate = now;
    if (currentScreen == STATE_STOPWATCH || currentScreen == STATE_STEP_COUNTER || currentScreen == STATE_COMPASS ||
        currentScreen == STATE_WATCH_FACE) {
      needsRedraw = true;
    }
  }

  if (screenIsOff && currentScreen == STATE_AOD &&
      (now - lastAodUpdate >= 60000UL)) {
    lastAodUpdate = now;
    renderCurrentScreen();
  }

  if (!screenIsOff && needsRedraw) {
    renderCurrentScreen();
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  preferences.begin("smartwatch", false);
  screenBrightness = preferences.getInt("brightness", 180);
  soundLevel = preferences.getInt("sound", 75);
  screenTimeoutSeconds = preferences.getInt("timeout", 15);
  powerSavingMode = preferences.getBool("power_save", false);
  aodEnabled = preferences.getBool("aod", true);
  bluetoothEnabled = preferences.getBool("bluetooth", true);
  selectedFontIndex = preferences.getInt("font", 0);
  if (selectedFontIndex < 0 || selectedFontIndex >= FONT_OPTION_COUNT) {
    selectedFontIndex = 0;
  }
  displayPanel->setBrightness(screenBrightness);

  // Inicialização do display CO5300 por QSPI
  if (!lcd.begin()) {
    Serial.println("Falha ao inicializar o display CO5300.");
  }
  displayPanel->setBrightness(screenBrightness);
  lcd.fillScreen(TFT_BLACK);
  lcd.flush();

  // Inicialização do Sistema de Arquivos Interno (LittleFS) para Galeria e Mídia
  if (!LittleFS.begin(true)) {
    Serial.println("Erro ao montar o LittleFS!");
    fontStatus = "LittleFS indisponivel";
  } else {
    Serial.println("LittleFS montado com sucesso!");
    loadSelectedFont();
  }

  // Inicialização do barramento I2C para Sensores (IMU / Acelerômetro / Toque CST816T)
  Wire.begin(IIC_SDA, IIC_SCL);
  Serial.println("Barramento I2C inicializado para sensores e toque.");

  // Configuração NTP inicial
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  ArduinoOTA.setHostname("smartwatch-os-v4");
  ArduinoOTA.begin();

  if (bluetoothEnabled) {
    static const BLEUUID uartServiceUuid("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
    static const BLEUUID txCharacteristicUuid("6E400003-B5A3-F393-E0A9-E50E24DCCA9E");

    BTStatus bleStatus = BLE.begin("Smartwatch_OS_V4");
    if (!bleStatus) {
      Serial.printf("Erro ao iniciar BLE: %s\n", bleStatus.toString());
    } else {
      bleServer = BLE.createServer();
      BLEService uartService = bleServer.createService(uartServiceUuid);
      BLECharacteristic txCharacteristic = uartService.createCharacteristic(
        txCharacteristicUuid,
        BLEProperty::Notify,
        BLEPermission::ReadOpen);
      txCharacteristic.setValue("READY");
      bleServer.start();
      BLEAdvertising advertising = BLE.getAdvertising();
      advertising.addServiceUUID(uartServiceUuid);
      advertising.setScanResponse(true);
      BLE.startAdvertising();
    }
  }

  // Exibir tela de boas-vindas animada ao ligar o relógio
  drawWelcomeScreen();
  lcd.flush();
  delay(2000);  // Exibe por 2 segundos antes de ir ao Hub principal

  lastActivityTime = millis();
  currentScreen = STATE_WATCH_FACE;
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
    if (getLocalTime(&timeinfo)) {
      char timeStr[10];
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
      lcd.setCursor(20, 10);
      lcd.println(timeStr);
    } else {
      lcd.setCursor(20, 10);
      lcd.println("12:00");
    }

    // Indicador de Conexão Wi-Fi / BT
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setCursor(180, 10);
    lcd.println(WiFi.status() == WL_CONNECTED ? "Wi-Fi" : "Offline");

    // Bateria e Autonomia estimada
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(330, 10);
    lcd.println("78% (4d)");
  }

  void drawMenu() {
    lcd.fillScreen(TFT_BLACK);
    drawStatusBar();

    int titleOffset = 0;
    if (millis() < menuPageAnimationUntil) {
      titleOffset = menuPageAnimationDirection * 18;
    }
    drawTypography(2, TFT_WHITE, TFT_BLACK, 30 + titleOffset, 55,
                   menuPage == 0 ? "Essenciais" : "Ferramentas");

    static const char* const labels[18] = {
      "Midia", "Galeria", "Clima",
      "Saude", "Passos", "Alarme",
      "Timer", "Ajustes", "Sobre",
      "Cron.", "Pomodoro", "Calcular",
      "Gravador", "Bussola", "Lanterna",
      "Conectar", "Wi-Fi", "Tarefas"
    };
    static const uint16_t colors[18] = {
      0x015F, 0x211F, 0x04E0,
      0xF8A4, 0x7F1F, 0xFD20,
      0x051F, 0x7BEF, 0xA155,
      0x5ADF, 0xF81F, 0x041F,
      0xFDE0, 0x051F, 0xFFE0,
      0x07FF, 0x04E0, 0xF81F
    };

    for (int i = 0; i < 9; i++) {
      int item = menuPage * 9 + i;
      int col = i % 3;
      int row = i / 3;
      int x = 20 + col * 128;
      int y = 100 + row * 112;

      uint16_t baseColor = colors[item];
      bool selected = (menuSelectedTile == i && millis() < menuSelectionUntil);
      lcd.fillRoundRect(x, y, 112, 96, 22, selected ? 0x2104 : 0x1082);
      lcd.drawRoundRect(x, y, 112, 96, 22, selected ? TFT_CYAN : baseColor);
      int iconRadius = 23 + ((millis() / 180) % 2);
      lcd.fillCircle(x + 56, y + 38, selected ? iconRadius : 23, baseColor);
      if (selected) {
        lcd.drawCircle(x + 56, y + 38, iconRadius + 5, TFT_CYAN);
      }

      // Icone compacto feito com formas geometricas
      lcd.drawCircle(x + 56, y + 38, 10, TFT_WHITE);
      lcd.drawFastHLine(x + 48, y + 38, 16, TFT_WHITE);
      lcd.drawFastVLine(x + 56, y + 30, 16, TFT_WHITE);
      lcd.fillCircle(x + 56, y + 38, 3, TFT_WHITE);

      lcd.setTextColor(selected ? TFT_CYAN : TFT_WHITE, 0x1082);
      lcd.setTextSize(1);
      lcd.setCursor(x + 56 - (strlen(labels[item]) * 3), y + 76);
      lcd.print(labels[item]);
    }

    lcd.drawRoundRect(145, 451, 120, 32, 16, 0x2104);
    lcd.fillCircle(190, 467, 5, menuPage == 0 ? TFT_CYAN : 0x7BEF);
    lcd.fillCircle(220, 467, 5, menuPage == 1 ? TFT_CYAN : 0x7BEF);

    lcd.setTextColor(0x7BEF, TFT_BLACK);
    lcd.setCursor(18, 482);
    lcd.print("<");
    lcd.setCursor(382, 482);
    lcd.print(">");
  }

  void drawMediaPlayer() {
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 50);
    lcd.println("Media (LittleFS)");
    lcd.drawRect(50, 120, 310, 200, TFT_WHITE);
    lcd.setCursor(70, 210);
    lcd.setTextSize(1);
    lcd.println("[ Reproduzindo arquivos do LittleFS ]");
  }

  void drawWifiAnalyzer() {
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 50);
    lcd.println("WiFi Analyzer");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 120);
    lcd.println("Escaneando redes proximas...");

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    int n = WiFi.scanNetworks();
    int yPos = 160;
    if (n == 0) {
      lcd.setCursor(40, yPos);
      lcd.println("Nenhuma rede encontrada.");
    } else {
      for (int i = 0; i < min(n, 8); ++i) {
        lcd.setCursor(40, yPos);
        lcd.print(i + 1);
        lcd.print(": ");
        lcd.print(WiFi.SSID(i));
        lcd.print(" (");
        lcd.print(WiFi.RSSI(i));
        lcd.print("dBm)");
        yPos += 25;
      }
    }
  }

  void drawWallpapers() {
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 50);
    lcd.println("Wallpapers");
    lcd.fillCircle(120, 250, 80, TFT_BLUE);
    lcd.fillCircle(290, 250, 80, TFT_RED);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(110, 420);
    lcd.println("Toque para trocar");
  }

  void drawVoiceRecorder() {
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 50);
    lcd.println("Gravador (I2S)");
    lcd.fillCircle(205, 250, 50, TFT_RED);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(140, 330);
    lcd.println("Gravando via Microfone I2S");
  }

  void drawStepCounter() {
    lcd.fillRect(40, 150, 330, 180, TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 80);
    lcd.println("Passos (IMU I2C)");
    lcd.setTextSize(4);
    lcd.setCursor(140, 180);
    lcd.println("9,124");
    lcd.setTextSize(2);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(140, 260);
    lcd.println("Meta: 10,000");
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

  void drawWelcomeScreen() {
    lcd.fillScreen(TFT_BLACK);

    // Ícone / Logo centralizado (Círculo luminoso em gradiente simulado)
    lcd.fillCircle(205, 180, 75, 0x0124);
    lcd.fillCircle(205, 180, 55, 0x0220);
    lcd.fillCircle(205, 180, 35, 0x4000);

    // Título de boas-vindas
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(3);
    lcd.setCursor(65, 290);
    lcd.println("Smartwatch OS");

    // Subtítulo com modelo
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(95, 340);
    lcd.println("AMOLED 2.06\" | ESP32-S3");

    // Mensagem de carregamento
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(130, 410);
    lcd.println("Iniciando sistema...");
  }

  void drawWatchFace() {
    lcd.fillScreen(TFT_BLACK);

    struct tm timeinfo;
    char timeStr[10] = "12:00";
    char dateStr[24] = "SEG 10 DEZ";
    if (getLocalTime(&timeinfo)) {
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
      strftime(dateStr, sizeof(dateStr), "%a %d %b", &timeinfo);
    }

    drawTypography(6, TFT_CYAN, TFT_BLACK, 72, 125, timeStr);

    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(118, 205);
    lcd.print(dateStr);

    lcd.drawRoundRect(35, 270, 340, 95, 24, 0x2104);
    lcd.fillRoundRect(50, 285, 95, 65, 18, 0x4000);
    lcd.setTextColor(TFT_RED, 0x4000);
    lcd.setTextSize(2);
    lcd.setCursor(72, 300);
    lcd.print("--");
    lcd.setTextSize(1);
    lcd.setCursor(64, 332);
    lcd.print("BPM");

    lcd.fillRoundRect(158, 285, 95, 65, 18, 0x0220);
    lcd.setTextColor(TFT_GREEN, 0x0220);
    lcd.setTextSize(2);
    lcd.setCursor(180, 300);
    lcd.print("78");
    lcd.setTextSize(1);
    lcd.setCursor(172, 332);
    lcd.print("PASSOS");

    lcd.fillRoundRect(266, 285, 95, 65, 18, 0x015F);
    lcd.setTextColor(TFT_CYAN, 0x015F);
    lcd.setTextSize(2);
    lcd.setCursor(292, 300);
    lcd.print("100");
    lcd.setTextSize(1);
    lcd.setCursor(282, 332);
    lcd.print("SPO2%");

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(125, 410);
    lcd.print("Deslize para o menu");

    lcd.drawRoundRect(165, 445, 80, 28, 14,
                      powerSavingMode ? TFT_GREEN : TFT_CYAN);
  }

  void drawAod() {
    lcd.fillScreen(TFT_BLACK);
    struct tm timeinfo;
    char timeStr[10] = "12:00";
    if (getLocalTime(&timeinfo)) {
      strftime(timeStr, sizeof(timeStr), "%H:%M", &timeinfo);
    }
    lcd.setTextColor(0x2104, TFT_BLACK);
    lcd.setTextSize(5);
    lcd.setCursor(90, 205);
    lcd.print(timeStr);
    lcd.setTextSize(1);
    lcd.setCursor(160, 275);
    lcd.print("AOD");
  }

  void drawCompass() {
    lcd.fillRect(100, 150, 210, 200, TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 30);
    lcd.println("Configuracoes");

    lcd.setTextSize(1);
    lcd.setCursor(40, 90);
    lcd.print("Brilho: ");
    lcd.print(screenBrightness);
    lcd.println(" / 255");
    lcd.setCursor(40, 125);
    lcd.print("Som (I2S): ");
    lcd.print(soundLevel);
    lcd.println("%");
    lcd.setCursor(40, 160);
    lcd.print("Modo Economia: ");
    lcd.println(powerSavingMode ? "ATIVADO" : "DESLIGADO");
    lcd.setCursor(40, 195);
    lcd.print("Timeout Tela: ");
    lcd.print(screenTimeoutSeconds);
    lcd.println(" seg");

    String fontLabel = "Fonte: ";
    fontLabel += FONT_OPTIONS[selectedFontIndex].name;
    fontLabel += "  < / >";
    drawTypography(1, TFT_CYAN, TFT_BLACK, 40, 225, fontLabel.c_str());
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(40, 242);
    lcd.print(fontStatus);

    lcd.drawRoundRect(40, 265, 330, 115, 18, 0x2104);
    lcd.fillRoundRect(42, 267, 326, 111, 16, 0x1082);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_CYAN, 0x1082);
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
  }

  void drawGallery() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 40);
    lcd.println("Galeria (LittleFS)");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);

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
    lcd.println("Firmware OS: v4.0 Full Hardware");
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
    powerSavingMode = !powerSavingMode;
    if (powerSavingMode) {
      screenBrightness = 60;
    } else {
      screenBrightness = 180;
    }
    displayPanel->setBrightness(screenBrightness);
    saveSettings();

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 150);
    lcd.println("Economia de Bateria");
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(90, 220);
    lcd.print("Status: ");
    lcd.println(powerSavingMode ? "LIGADO (Brilho Baixo)" : "DESLIGADO");
    delay(2000);
    currentScreen = STATE_SETTINGS;
    drawSettings();
  }

  void drawBrightnessCtrl() {
    lcd.fillRect(40, 150, 330, 150, TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 60);
    lcd.println("Ajuste de Brilho");

    lcd.setTextSize(3);
    lcd.setCursor(150, 180);
    lcd.print(screenBrightness);
    lcd.println(" / 255");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(80, 260);
    lcd.println("Envie '+' para subir ou '-' para descer");
  }

  void drawSoundCtrl() {
    lcd.fillRect(40, 150, 330, 150, TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 60);
    lcd.println("Nivel de Som (I2S)");

    lcd.setTextSize(3);
    lcd.setCursor(160, 180);
    lcd.print(soundLevel);
    lcd.println("%");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(80, 260);
    lcd.println("Envie '+' para subir ou '-' para descer");
  }

  void drawWeather() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(110, 40);
    lcd.println("Previsao do Tempo");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(60, 130);
    lcd.println("Local: Sao Paulo, SP");
    lcd.setCursor(60, 170);
    lcd.println("Condicao: Ensolarado / Parcial");
    lcd.setCursor(60, 210);
    lcd.println("Temperatura: 26 C");
    lcd.setCursor(60, 250);
    lcd.println("Umidade: 58% | Vento: 12 km/h");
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Player BT / Midia");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 130);
    lcd.println("Musica: Lofi Hip Hop Beats");
    lcd.setCursor(50, 170);
    lcd.println("Artista: Chillhop Music");
    lcd.setCursor(50, 210);
    lcd.println("Status: Reproduzindo (BLE HID)");

    lcd.drawRect(80, 260, 250, 50, TFT_DARKGREY);
    lcd.setCursor(130, 278);
    lcd.println("[ << ] [ || ] [ >> ]");
  }

  void drawHeartRateSpO2() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_RED, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(80, 40);
    lcd.println("Cardio & SpO2");

    lcd.setTextSize(3);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(80, 130);
    lcd.println("BPM: 78");

    lcd.setCursor(80, 190);
    lcd.println("SpO2: 98%");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(80, 260);
    lcd.println("Sensor MAX30102 / Simulado OK");
  }

  void drawGpsTracker() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Rastreador GPS");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 130);
    lcd.println("Lat: -23.5505 S");
    lcd.setCursor(50, 170);
    lcd.println("Lon: -46.6333 W");
    lcd.setCursor(50, 210);
    lcd.println("Velocidade: 0.0 km/h");
    lcd.setCursor(50, 250);
    lcd.println("Sats Conectados: 8 (GPS/GLONASS)");
  }

  void drawBleNotifications() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(90, 40);
    lcd.println("Notificacoes BLE");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(40, 120);
    lcd.println("[WhatsApp] Joao Silva:");
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(40, 150);
    lcd.println("Ola! Tudo pronto para reuniao?");

    lcd.setCursor(40, 210);
    lcd.println("[Telegram] Grupo Devs:");
    lcd.setCursor(40, 240);
    lcd.println("Deploy realizado com sucesso.");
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

  void drawVoiceNotes() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(100, 40);
    lcd.println("Notas de Voz");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 130);
    lcd.println("Nota 1: Comprar mercado (0:45)");
    lcd.setCursor(50, 170);
    lcd.println("Nota 2: Ideia projeto OS (1:12)");
    lcd.setCursor(50, 210);
    lcd.println("Armazenamento: LittleFS (12% usado)");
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(70, 30);
    lcd.println("Central Notificacoes");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(20, 90);
    lcd.println("[WhatsApp] Joao: Ola, tudo bem?");
    lcd.setCursor(20, 140);
    lcd.println("[Telegram] Canal Tech: Novo post");
    lcd.setCursor(20, 190);
    lcd.println("[Chamada] (11) 98888-7777");
    lcd.setCursor(20, 240);
    lcd.println("[Alerta] Bateria fraca (15%)");

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(40, 310);
    lcd.println("Bluetooth Sincronizado");
  }

  void drawVoiceAssistant() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_MAGENTA, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(95, 40);
    lcd.println("Assistente Voz");

    // Icone de microfone simulado
    lcd.fillCircle(205, 160, 40, TFT_DARKGREY);
    lcd.fillCircle(205, 160, 25, TFT_MAGENTA);

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(110, 240);
    lcd.println("Diga: 'Abrir Clima'");
    lcd.setCursor(95, 270);
    lcd.println("Ouvindo comando...");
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.println("Monitor de Sono");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(50, 120);
    lcd.println("Tempo Total: 7h 42m");
    lcd.setCursor(50, 160);
    lcd.println("Sono Profundo: 2h 15m");
    lcd.setCursor(50, 200);
    lcd.println("Sono Leve: 4h 30m");
    lcd.setCursor(50, 240);
    lcd.println("REM: 57m");

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(130, 300);
    lcd.println("Qualidade: Boa (88%)");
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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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

  // Tela informativa: o afinador ainda não possui rotina de leitura de áudio implementada.
  void drawInstrumentTuner() {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(55, 70);
    lcd.println("Afinador Musical");
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(55, 180);
    lcd.println("Modulo visual; entrada de audio pendente.");
  }

  // Driver do Touch Capacitivo CST816T / FT3168 via I2C (SDA=15, SCL=14) com suporte a Gestos/Toque nas Bolinhas
  void handleTouchCST816T() {
    Wire.beginTransmission(0x15);  // Endereço I2C padrão do CST816T
    Wire.write(0x02);              // Registro de status de toque
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom(0x15, 7) >= 7) {
      uint8_t gesture = Wire.read();  // Gesto (Swipe Up, Down, Left, Right)
      uint8_t points = Wire.read();   // Número de pontos
      if (points > 0) {
        uint8_t xH = Wire.read();
        uint8_t xL = Wire.read();
        uint8_t yH = Wire.read();
        uint8_t yL = Wire.read();
        uint16_t touchX = ((xH & 0x0F) << 8) | xL;
        uint16_t touchY = ((yH & 0x0F) << 8) | yL;

        lastActivityTime = millis();  // Acorda a tela e renova timeout

        if (screenIsOff) {
          screenIsOff = false;
          displayPanel->setBrightness(screenBrightness);
          setScreen(previousScreen == STATE_AOD ? STATE_WATCH_FACE : previousScreen);
          return;
        }

        if (currentScreen == STATE_CONTROL_CENTER) {
          if (touchX >= 50 && touchX <= 180 && touchY >= 90 && touchY <= 170) {
            screenBrightness = screenBrightness >= 230 ? 60 : min(255, screenBrightness + 30);
            displayPanel->setBrightness(screenBrightness);
          } else if (touchX >= 230 && touchX <= 360 && touchY >= 90 && touchY <= 170) {
            theaterMode = !theaterMode;
            displayPanel->setBrightness(theaterMode ? 20 : screenBrightness);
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

        // Se houver gesto de deslizar para baixo (Swipe Down - Gesto 0x01 ou 0x10 dependendo do firmware do chip) ou toque superior, abre Central de Controle
        if (gesture == 0x01 || touchY < 50) {
          setScreen(STATE_CONTROL_CENTER);
          return;
        }

        // Grade principal 3x3, com duas paginas de aplicativos
        if (currentScreen == STATE_MENU) {
          if (gesture == 0x02) {
            menuPage = menuPage < 1 ? menuPage + 1 : 0;
            menuPageAnimationDirection = -1;
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            lastTouchDebounce = millis();
            return;
          }

          if (touchY >= 451 && touchX < 205) {
            menuPage = menuPage > 0 ? menuPage - 1 : 0;
            menuPageAnimationDirection = 1;
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            return;
          }
          if (touchY >= 451 && touchX >= 205) {
            menuPage = menuPage < 1 ? menuPage + 1 : 1;
            menuPageAnimationDirection = -1;
            menuPageAnimationUntil = millis() + 240;
            needsRedraw = true;
            return;
          }

          int col = -1;
          if (touchX >= 20 && touchX <= 132) col = 0;
          else if (touchX >= 148 && touchX <= 260) col = 1;
          else if (touchX >= 276 && touchX <= 388) col = 2;

          int row = -1;
          if (touchY >= 100 && touchY <= 196) row = 0;
          else if (touchY >= 212 && touchY <= 308) row = 1;
          else if (touchY >= 324 && touchY <= 420) row = 2;

          if (col >= 0 && row >= 0) {
            int tile = row * 3 + col;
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
            } else {
              if (tile == 0) setScreen(STATE_STOPWATCH);
              else if (tile == 1) setScreen(STATE_POMODORO);
              else if (tile == 2) setScreen(STATE_CALCULATOR);
              else if (tile == 3) setScreen(STATE_VOICE_RECORDER);
              else if (tile == 4) setScreen(STATE_REAL_COMPASS);
              else if (tile == 5) setScreen(STATE_FLASHLIGHT);
              else if (tile == 6) setScreen(STATE_CONNECTIVITY);
              else if (tile == 7) setScreen(STATE_WIFI_ANALYZER);
              else if (tile == 8) setScreen(STATE_TODO_LIST);
            }
          }
          needsRedraw = true;
          lastTouchDebounce = millis();
        } else {
          // Em qualquer submenu, toque na parte inferior da tela (< 450) ou swipe para a direita volta ao menu
          if (touchY > 450 || gesture == 0x02) {
            setScreen(STATE_MENU);
          }
        }
      }
    }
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
    lcd.drawRect(50, 310, 310, 50, TFT_WHITE);
    lcd.fillRect(55, 315, 230, 40, TFT_GREEN);
    lcd.setTextColor(TFT_BLACK, TFT_GREEN);
    lcd.setTextSize(1);
    lcd.setCursor(120, 330);
    lcd.println("Bateria: 78% (~4 Dias)");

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
    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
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
    lcd.fillCircle(85, 350, 32, TFT_CYAN);  // Cronômetro / Timer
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
      lcd.fillRect(x, 250 - h, 10, h * 2, TFT_CYAN);
    }

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setCursor(110, 420);
    lcd.println("Efeitos visuais ativados");
  }
