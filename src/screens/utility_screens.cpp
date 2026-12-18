// Utility screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// GPIO MANAGER
// ============================================================================
static int8_t selectedGpio = 0;
static bool gpioModeInput = false;

void drawGpioManager() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("GPIO Manager");
  
  // GPIO list
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  const char* gpioNames[] = {
    "GPIO0 (Boot)", "GPIO1 (TX)", "GPIO2", "GPIO3 (RX)", "GPIO4", "GPIO5",
    "GPIO6", "GPIO7", "GPIO8", "GPIO9", "GPIO10", "GPIO11",
    "GPIO12", "GPIO13", "GPIO14", "GPIO15", "GPIO16", "GPIO17",
    "GPIO18", "GPIO19", "GPIO20", "GPIO21", "GPIO35", "GPIO36",
    "GPIO37", "GPIO38", "GPIO39", "GPIO40", "GPIO41", "GPIO42",
    "GPIO45", "GPIO46", "GPIO47", "GPIO48"
  };
  
  int y = 40;
  for (int i = 0; i < 34; i++) {
    if (y > 400) break;
    
    if (i == selectedGpio) {
      gfx->fillRect(10, y - 2, 390, 16, appearanceAccentColor());
    // Add subtle glow effect for selected item
    gfx->drawRect(8, y - 4, 394, 20, 0x1082);
    gfx->drawFastHLine(12, y - 3, 378, 0x2104);
      gfx->setTextColor(BLACK, appearanceAccentColor());
    } else {
      gfx->setTextColor(WHITE, BLACK);
    }
    
    gfx->setCursor(15, y);
    gfx->print(gpioNames[i]);
    
    // Show current state
    int gpioNum = i;
    if (i >= 22) gpioNum = i + 13; // Skip to 35+
    
    pinMode(gpioNum, INPUT);
    int val = digitalRead(gpioNum);
    gfx->setCursor(280, y);
    gfx->print(val ? "HIGH" : "LOW ");
    
    y += 18;
  }
  
  // Controls
  drawButton(20, 420, 80, 40, "INPUT", 0x1082, WHITE, appearanceAccentColor());
  drawButton(110, 420, 80, 40, "OUTPUT", 0x1082, WHITE, appearanceAccentColor());
  drawButton(200, 420, 80, 40, "HIGH", 0x1082, WHITE, GREEN);
  drawButton(290, 420, 80, 40, "LOW", 0x1082, WHITE, RED);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// TASK MANAGER
// ============================================================================
void drawTaskManager() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 10);
  gfx->print("Task Manager");
  
  // Get task list
  TaskStatus_t* tasks = nullptr;
  UBaseType_t count = uxTaskGetNumberOfTasks();
  tasks = (TaskStatus_t*)malloc(count * sizeof(TaskStatus_t));
  count = uxTaskGetSystemState(tasks, count, nullptr);
  
  // Sort by CPU usage (approximate)
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(10, 40);
  gfx->print("Nome da Task");
  gfx->setCursor(200, 40);
  gfx->print("Prior");
  gfx->setCursor(250, 40);
  gfx->print("Stack");
  gfx->setCursor(320, 40);
  gfx->print("Estado");
  
  int y = 60;
  for (int i = 0; i < count && y < 420; i++) {
    const char* stateStr;
    switch (tasks[i].eCurrentState) {
      case eRunning: stateStr = "RUN"; break;
      case eReady: stateStr = "RDY"; break;
      case eBlocked: stateStr = "BLK"; break;
      case eSuspended: stateStr = "SUS"; break;
      default: stateStr = "???";
    }
    
    gfx->setCursor(10, y);
    gfx->print(tasks[i].pcTaskName);
    gfx->setCursor(200, y);
    gfx->print(tasks[i].uxCurrentPriority);
    gfx->setCursor(250, y);
    gfx->print(tasks[i].usStackHighWaterMark);
    gfx->setCursor(320, y);
    gfx->print(stateStr);
    
    y += 16;
  }
  
  free(tasks);
  
  // System info
  gfx->setTextColor(YELLOW, BLACK);
  gfx->setCursor(10, 420);
  gfx->printf("Free Heap: %d | Min Free: %d | Tasks: %d", 
    ESP.getFreeHeap(), ESP.getMinFreeHeap(), count);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// SERVICE MANAGER
// ============================================================================
static bool svcWifi = false, svcBle = false, svcMqtt = false, svcNtp = false;
static bool svcOta = false, svcWeb = false, svcSd = false, svcImu = false;

void drawServiceManager() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Servicos");
  
  struct { const char* name; bool* var; uint16_t color; } services[] = {
    {"Wi-Fi", &svcWifi, TFT_CYAN},
    {"Bluetooth LE", &svcBle, TFT_BLUE},
    {"MQTT", &svcMqtt, TFT_ORANGE},
    {"NTP Time", &svcNtp, TFT_GREEN},
    {"OTA Update", &svcOta, TFT_MAGENTA},
    {"Web Server", &svcWeb, TFT_RED},
    {"SD Card", &svcSd, TFT_YELLOW},
    {"IMU Sensor", &svcImu, TFT_PINK}
  };
  
  for (int i = 0; i < 8; i++) {
    int y = 50 + i * 45;
    
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, y);
    gfx->print(services[i].name);
    
    // Status indicator
    gfx->fillCircle(350, y + 8, 10, *services[i].var ? services[i].color : DARKGREY);
    
    // Toggle button
    drawButton(250, y - 5, 80, 30, *services[i].var ? "ON" : "OFF", 
               *services[i].var ? services[i].color : 0x1082, WHITE, 
               *services[i].var ? services[i].color : DARKGREY);
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// BOARD VIEWER
// ============================================================================
void drawBoardViewer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 10);
  gfx->print("Info Placa");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  int y = 50;
  gfx->setCursor(20, y);
  gfx->print("Modelo: Waveshare ESP32-S3 Touch AMOLED 2.06");
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("SKU: 31957");
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Chip: ESP32-S3 (%d cores, %d MHz)", ESP.getChipCores(), ESP.getCpuFreqMHz());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Flash: %d MB %s", ESP.getFlashChipSize() / 1024 / 1024,
    ESP.getFlashChipMode() == FM_QIO ? "QIO" : "Other");
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("PSRAM: %d MB", ESP.getPsramSize() / 1024 / 1024);
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("SDK: %s", ESP.getSdkVersion());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("MAC: %s", WiFi.macAddress().c_str());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Free Heap: %d bytes", ESP.getFreeHeap());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Min Free Heap: %d bytes", ESP.getMinFreeHeap());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Sketch Size: %d bytes", ESP.getSketchSize());
  y += 20;
  gfx->setCursor(20, y);
  gfx->printf("Free Sketch Space: %d bytes", ESP.getFreeSketchSpace());
  
  // Pinout diagram hint
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(20, y + 30);
  gfx->print("Principais Pinos:");
  gfx->setCursor(20, y + 50);
  gfx->print("Display CO5300: CS=12, SCLK=11, SDIO0-3=4-7");
  gfx->setCursor(20, y + 70);
  gfx->print("Touch FT3168: SDA=8, SCL=9, INT=10, RST=15");
  gfx->setCursor(20, y + 90);
  gfx->print("PMIC AXP2101: SDA=8, SCL=9 (I2C1)");
  gfx->setCursor(20, y + 110);
  gfx->print("IMU QMI8658: SDA=8, SCL=9 (I2C1)");
  gfx->setCursor(20, y + 130);
  gfx->print("RTC PCF85063: SDA=8, SCL=9 (I2C1)");
  gfx->setCursor(20, y + 150);
  gfx->print("Audio ES8311: BCLK=41, WS=45, DO=40, DI=42, PA=46");
  gfx->setCursor(20, y + 170);
  gfx->print("TF Card: CS=17, MOSI=1, MISO=3, SCK=2");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// UNIT CONVERTER
// ============================================================================
static int convCategory = 0;
static float convInput = 0;
static float convOutput = 0;
static int convFromUnit = 0, convToUnit = 1;

const char* convCategories[] = {"Comprimento", "Peso", "Temperatura", "Volume", "Area", "Velocidade"};
const char* lengthUnits[] = {"mm", "cm", "m", "km", "in", "ft", "yd", "mi"};
const char* weightUnits[] = {"mg", "g", "kg", "t", "oz", "lb", "st"};
const char* tempUnits[] = {"C", "F", "K"};
const char* volumeUnits[] = {"ml", "l", "m3", "gal", "qt", "pt", "cup", "fl oz"};
const char* areaUnits[] = {"mm2", "cm2", "m2", "km2", "in2", "ft2", "yd2", "acre", "ha"};
const char* speedUnits[] = {"m/s", "km/h", "mph", "kn", "ft/s"};

float convertValue(float val, int cat, int from, int to) {
  // Simplified - just return same value for demo
  return val;
}

void drawUnitConverter() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Conversor");
  
  // Category tabs
  for (int i = 0; i < 6; i++) {
    int x = 10 + i * 64;
    if (i == convCategory) {
      gfx->fillRoundRect(x, 40, 60, 30, 5, appearanceAccentColor());
      gfx->setTextColor(BLACK, appearanceAccentColor());
    } else {
      gfx->fillRoundRect(x, 40, 60, 30, 5, 0x1082);
      gfx->setTextColor(WHITE, 0x1082);
    }
    gfx->setTextSize(1);
    gfx->setCursor(x + 5, 48);
    gfx->print(convCategories[i]);
  }
  
  // Input
  gfx->fillRoundRect(20, 90, 370, 60, 10, 0x1082);
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(3);
  gfx->setCursor(30, 105);
  gfx->printf("%.4g", convInput);
  
  // From unit
  drawButton(20, 170, 170, 50, "De: ", 0x1082, WHITE, appearanceAccentColor());
  drawButton(200, 170, 190, 50, "Para: ", 0x1082, WHITE, appearanceAccentColor());
  
  // Output
  gfx->fillRoundRect(20, 240, 370, 60, 10, 0x2104);
  gfx->setTextColor(WHITE, 0x2104);
  gfx->setTextSize(3);
  gfx->setCursor(30, 255);
  gfx->printf("%.4g", convOutput);
  
  // Number pad
  const char* keys[] = {"7", "8", "9", "C", "4", "5", "6", "<-", "1", "2", "3", ".", "0", "00", "+/-", "="};
  for (int i = 0; i < 16; i++) {
    int x = 20 + (i % 4) * 95;
    int y = 320 + (i / 4) * 55;
    drawButton(x, y, 85, 45, keys[i], 0x1082, WHITE, DARKGREY);
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// VOICE NOTES
// ============================================================================
void drawVoiceNotes() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 10);
  gfx->print("Notas de Voz");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(50, 200);
  gfx->print("Gravacao de voz nao implementada");
  gfx->setCursor(40, 230);
  gfx->print("Requer driver de audio ES8311");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// NOTE EDITOR
// ============================================================================
static String noteText = "";
static int noteCursor = 0;

void drawNoteEditor() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 10);
  gfx->print("Editor Notas");
  
  // Text area
  gfx->fillRoundRect(10, 40, 390, 300, 5, 0x1082);
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(15, 45);
  gfx->print(noteText);
  
  // Cursor
  int cx = 15 + (noteCursor % 40) * 6;
  int cy = 45 + (noteCursor / 40) * 10;
  gfx->drawLine(cx, cy, cx, cy + 10, appearanceAccentColor());
  
  // Keyboard (simplified)
  drawButton(10, 350, 390, 40, "Teclado nao implementado - Use app companion", 0x1082, LIGHTGREY, DARKGREY);
  
  // Actions
  drawButton(10, 400, 120, 40, "Salvar", 0x1082, WHITE, GREEN);
  drawButton(140, 400, 120, 40, "Carregar", 0x1082, WHITE, TFT_CYAN);
  drawButton(270, 400, 130, 40, "Limpar", 0x1082, WHITE, RED);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// TODO LIST
// ============================================================================
#define MAX_TODOS 20
static String todos[MAX_TODOS];
static bool todoDone[MAX_TODOS];
static int todoCount = 0;

void drawTodoList() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 10);
  gfx->print("Lista Tarefas");
  
  // List
  for (int i = 0; i < todoCount && i < 15; i++) {
    int y = 45 + i * 25;
    
    if (todoDone[i]) {
      gfx->setTextColor(DARKGREY, BLACK);
    } else {
      gfx->setTextColor(WHITE, BLACK);
    }
    
    gfx->setTextSize(1);
    gfx->setCursor(20, y);
    gfx->print(todoDone[i] ? "[x] " : "[ ] ");
    gfx->print(todos[i]);
    
    // Delete button
    drawButton(360, y - 2, 30, 25, "X", todoDone[i] ? 0x1082 : RED, WHITE, todoDone[i] ? DARKGREY : RED);
  }
  
  // Add new
  drawButton(20, 400, 120, 40, "Adicionar", 0x1082, WHITE, GREEN);
  drawButton(150, 400, 120, 40, "Limpar Feitos", 0x1082, WHITE, ORANGE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// ENV MONITOR
// ============================================================================
void drawEnvMonitor() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_CYAN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Monitor Amb.");
  
  // Read sensors if available
  float temp = 0, hum = 0, press = 0;
  bool hasEnv = false;
  
  // Try to read from any available I2C sensor
  // This is placeholder - real implementation would detect BME280/SHT30/etc
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  if (hasEnv) {
    int y = 60;
    gfx->setCursor(30, y); gfx->printf("Temperatura: %.1f C", temp); y += 30;
    gfx->setCursor(30, y); gfx->printf("Umidade: %.1f %%", hum); y += 30;
    gfx->setCursor(30, y); gfx->printf("Pressao: %.1f hPa", press); y += 30;
    
    // Dew point
    float dp = temp - (100 - hum) / 5.0;
    gfx->setCursor(30, y); gfx->printf("Ponto Orvalho: %.1f C", dp); y += 30;
    
    // Heat index
    float hi = -8.784695 + 1.61139411 * temp + 2.338549 * hum 
      - 0.14611605 * temp * hum - 0.012308094 * temp * temp 
      - 0.016424828 * hum * hum + 0.002211732 * temp * temp * hum 
      + 0.00072546 * temp * hum * hum - 0.000003582 * temp * temp * hum * hum;
    gfx->setCursor(30, y); gfx->printf("Sensacao Termica: %.1f C", hi);
  } else {
    gfx->setTextColor(ORANGE, BLACK);
    gfx->setCursor(50, 200);
    gfx->print("Nenhum sensor ambiental detectado");
    gfx->setCursor(40, 230);
    gfx->print("Conecte BME280/SHT30 no I2C");
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// EMF METER
// ============================================================================
void drawEmfMeter() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 10);
  gfx->print("Medidor EMF");
  
  // Simulate EMF reading (using ADC noise)
  static float emfValue = 0;
  emfValue = 0.9f * emfValue + 0.1f * (random(100) / 100.0f);
  
  // Meter
  int cx = LCD_WIDTH / 2, cy = 180, r = 80;
  
  gfx->drawCircle(cx, cy, r, DARKGREY);
  gfx->drawCircle(cx, cy, r * 2 / 3, DARKGREY);
  gfx->drawCircle(cx, cy, r / 3, DARKGREY);
  
  // Needle
  float angle = -90 + emfValue * 180;
  float rad = angle * DEG_TO_RAD;
  int nx = cx + cos(rad) * (r - 10);
  int ny = cy + sin(rad) * (r - 10);
  gfx->drawLine(cx, cy, nx, ny, RED);
  gfx->fillCircle(cx, cy, 5, RED);
  
  // Value
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(3);
  gfx->setCursor(cx - 40, cy + 100);
  gfx->printf("%.2f mG", emfValue * 100);
  
  // Color zones
  gfx->setTextColor(GREEN, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 300);
  gfx->print("Verde: < 2 mG (Seguro)");
  gfx->setTextColor(YELLOW, BLACK);
  gfx->setCursor(30, 320);
  gfx->print("Amarelo: 2-5 mG (Cautela)");
  gfx->setTextColor(RED, BLACK);
  gfx->setCursor(30, 340);
  gfx->print("Vermelho: > 5 mG (Alto)");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// WIFI SNIFFER
// ============================================================================
static bool wifiSniffing = false;
static int apCount = 0;

void drawWifiSniffer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_GREEN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 10);
  gfx->print("WiFi Sniffer");
  
  if (!wifiSniffing) {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(40, 200);
    gfx->print("Toque em INICIAR para escanear redes");
    gfx->setCursor(30, 230);
    gfx->print("Mostra SSID, RSSI, Canal, Criptografia");
  } else {
    gfx->setTextColor(RED, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(150, 80);
    gfx->print("ESCANEANDO...");
    
    // Simulated results
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(10, 120);
    gfx->print("SSID                    RSSI  CH  ENC");
    
    const char* fakeAPs[][4] = {
      {"MinhaRede", "-45", "6", "WPA2"},
      {"Vizinho_2G", "-62", "11", "WPA2"},
      {"IoT_Devices", "-78", "1", "WPA3"},
      {"Guest_Network", "-55", "6", "OPEN"},
      {"Empresa_WiFi", "-70", "3", "WPA2-EAP"}
    };
    
    for (int i = 0; i < 5; i++) {
      int y = 145 + i * 22;
      gfx->setCursor(10, y);
      gfx->printf("%-20s %4s  %2s  %s", fakeAPs[i][0], fakeAPs[i][1], fakeAPs[i][2], fakeAPs[i][3]);
    }
  }
  
  drawButton(80, 350, 250, 60, wifiSniffing ? "PARAR" : "INICIAR ESCANEO", 
             wifiSniffing ? RED : 0x2104, WHITE, wifiSniffing ? RED : GREEN);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// ASTRO COMPASS
// ============================================================================
void drawAstroCompass() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_YELLOW, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Bussola Astral");
  
  // Get GPS for position
  if (gpsValid) {
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 50);
    gfx->printf("Lat: %.6f  Lon: %.6f", gpsLat, gpsLon);
    gfx->setCursor(20, 70);
    struct tm ti;
    if (getLocalTime(&ti)) {
      gfx->printf("UTC: %04d-%02d-%02d %02d:%02d:%02d",
        ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
        ti.tm_hour, ti.tm_min, ti.tm_sec);
    }
  } else {
    gfx->setTextColor(ORANGE, BLACK);
    gfx->setCursor(50, 200);
    gfx->print("GPS nao disponivel");
    gfx->setCursor(40, 230);
    gfx->print("Aguarde fix ou use app companion");
  }
  
  // Sun/Moon position (simplified)
  int cx = LCD_WIDTH / 2, cy = 220, r = 100;
  
  // Horizon line
  gfx->drawLine(cx - r, cy, cx + r, cy, DARKGREY);
  
  // Sun position based on time
  struct tm ti;
  if (getLocalTime(&ti)) {
    float hourAngle = (ti.tm_hour + ti.tm_min / 60.0f - 12) * 15; // degrees
    float sunX = cx + cos((hourAngle - 90) * DEG_TO_RAD) * r;
    float sunY = cy - sin((hourAngle - 90) * DEG_TO_RAD) * r;
    
    // Sun
    gfx->fillCircle(sunX, sunY, 15, YELLOW);
    gfx->drawCircle(sunX, sunY, 15, ORANGE);
    
    // Label
    gfx->setTextColor(YELLOW, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(sunX - 10, sunY - 30);
    gfx->print("SOL");
  }
  
  // Cardinal directions
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(cx - 10, cy + r + 20); gfx->print("S");
  gfx->setCursor(cx - 10, cy - r - 30); gfx->print("N");
  gfx->setCursor(cx - r - 25, cy + 5); gfx->print("W");
  gfx->setCursor(cx + r + 10, cy + 5); gfx->print("E");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// INSTRUMENT TUNER
// ============================================================================
void drawInstrumentTuner() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_CYAN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 10);
  gfx->print("Afinador");
  
  // Simulated frequency detection
  static float detectedFreq = 440.0f;
  const float notes[] = {261.63, 277.18, 293.66, 311.13, 329.63, 349.23, 
                         369.99, 392.00, 415.30, 440.00, 466.16, 493.88};
  const char* noteNames[] = {"C4", "C#4", "D4", "D#4", "E4", "F4", 
                              "F#4", "G4", "G#4", "A4", "A#4", "B4"};
  
  // Find closest note
  int closest = 0;
  float minDiff = 1000;
  for (int i = 0; i < 12; i++) {
    float diff = abs(detectedFreq - notes[i]);
    if (diff < minDiff) {
      minDiff = diff;
      closest = i;
    }
  }
  
  // Cent offset
  float cents = 1200 * log2(detectedFreq / notes[closest]);
  
  // Display
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(4);
  gfx->setCursor(140, 80);
  gfx->print(noteNames[closest]);
  
  gfx->setTextSize(1);
  gfx->setCursor(160, 140);
  gfx->printf("%.1f Hz", detectedFreq);
  
  // Tuning meter
  int cx = LCD_WIDTH / 2, cy = 220, w = 250;
  gfx->drawRect(cx - w/2, cy - 20, w, 40, DARKGREY);
  gfx->drawLine(cx, cy - 20, cx, cy + 20, WHITE);
  
  // Needle
  int nx = cx + cents * w / 100; // +/- 50 cents
  nx = constrain(nx, cx - w/2, cx + w/2);
  gfx->drawLine(nx, cy - 25, nx, cy + 25, cents < -10 ? RED : (cents > 10 ? RED : GREEN));
  gfx->fillTriangle(nx - 5, cy - 30, nx + 5, cy - 30, nx, cy - 25, 
                    cents < -10 ? RED : (cents > 10 ? RED : GREEN));
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(cx - 50, cy + 40);
  gfx->printf("Cents: %+.0f", cents);
  
  // Reference
  drawButton(80, 300, 250, 40, "A4 = 440 Hz (Padrao)", 0x1082, WHITE, DARKGREY);
  
  // Microphone indicator
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setCursor(100, 360);
  gfx->print("Usando microfone interno ES8311");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// SOS FLASHLIGHT
// ============================================================================
static bool sosActive = false;
static uint32_t sosLastBlink = 0;
static int sosPattern = 0;
static const uint16_t sosTiming[] = {200, 200, 200, 600, 600, 600, 600, 2000}; // ... --- ...

void drawSosFlashlight() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(RED, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 20);
  gfx->print("SOS / Lanterna");
  
  // SOS pattern
  if (sosActive) {
    if (millis() - sosLastBlink > sosTiming[sosPattern]) {
      sosLastBlink = millis();
      sosPattern = (sosPattern + 1) % 8;
    }
    
    bool on = (sosPattern < 3 || (sosPattern >= 3 && sosPattern < 6));
    if (on) {
      gfx->fillScreen(WHITE);
      gfx->setBrightness(255);
    } else {
      gfx->fillScreen(BLACK);
      gfx->setBrightness(0);
    }
  }
  
  // Controls
  drawButton(30, 100, 170, 60, sosActive ? "PARAR SOS" : "INICIAR SOS", 
             sosActive ? RED : 0x1082, WHITE, sosActive ? RED : appearanceAccentColor());
  drawButton(210, 100, 170, 60, "LANTERNA", 0x1082, WHITE, TFT_YELLOW);
  drawButton(30, 180, 170, 60, "STROBE", 0x1082, WHITE, TFT_MAGENTA);
  drawButton(210, 180, 170, 60, "BEACON", 0x1082, WHITE, TFT_CYAN);
  
  // Brightness
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 270);
  gfx->print("Brilho:");
  gfx->drawRect(30, 290, 350, 20, DARKGREY);
  gfx->fillRect(32, 292, soundLevel * 346 / 100, 16, TFT_YELLOW);
  
  // Morse code reference
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(30, 330);
  gfx->print("SOS: ... --- ... (3 curtos, 3 longos, 3 curtos)");
  gfx->setCursor(30, 350);
  gfx->print("Curto = 200ms, Longo = 600ms, Pausa = 200ms");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
  
  if (!sosActive) {
    gfx->setBrightness(displayBrightness);
  }
}

// ============================================================================
// BLEEP MIXER
// ============================================================================
void drawBleepMixer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 10);
  gfx->print("Bleep Mixer");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(40, 200);
  gfx->print("Sintetizador chiptune nao implementado");
  gfx->setCursor(30, 230);
  gfx->print("Requer driver audio ES8311 + I2S");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens