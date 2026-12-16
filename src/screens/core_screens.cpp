// Core screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// WELCOME SCREEN
// ============================================================================
void drawWelcomeScreen() {
  gfx->fillScreen(BLACK);
  
  // Logo/Title
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(3);
  gfx->setCursor(120, 100);
  gfx->print("Smartwatch OS");
  
  gfx->setTextSize(2);
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(140, 150);
  gfx->print("v" FIRMWARE_VERSION);
  
  // Progress bar animation
  static uint8_t progress = 0;
  static uint32_t lastAnim = 0;
  if (millis() - lastAnim > 50) {
    progress = (progress + 2) % 102;
    lastAnim = millis();
  }
  
  // Progress bar
  gfx->drawRoundRect(50, 250, 310, 20, 10, WHITE);
  gfx->fillRoundRect(52, 252, progress * 3, 16, 8, appearanceAccentColor());
  
  gfx->setTextSize(1);
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(180, 290);
  gfx->print("Carregando...");
  
  // Version info
  gfx->setTextSize(1);
  gfx->setCursor(10, 480);
  gfx->print("Waveshare ESP32-S3 AMOLED 2.06");
  
  // Auto-advance after animation
  if (progress >= 100) {
    delay(500);
    setScreen(AppState::STATE_WATCH_FACE);
  }
}

// ============================================================================
// WATCH FACE
// ============================================================================
void drawWatchFace() {
  gfx->fillScreen(BLACK);
  
  struct tm timeinfo;
  getLocalTime(&timeinfo);
  
  char timeStr[16];
  char dateStr[32];
  
  switch (watchFaceStyle) {
    case 0: // Digital
      snprintf(timeStr, sizeof(timeStr), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
      gfx->setTextColor(appearanceAccentColor(), BLACK);
      gfx->setTextSize(5);
      int16_t tw = strlen(timeStr) * 30;
      gfx->setCursor((LCD_WIDTH - tw) / 2, 150);
      gfx->print(timeStr);
      
      // Seconds
      gfx->setTextSize(2);
      snprintf(timeStr, sizeof(timeStr), ":%02d", timeinfo.tm_sec);
      tw = strlen(timeStr) * 12;
      gfx->setCursor((LCD_WIDTH - tw) / 2, 230);
      gfx->print(timeStr);
      break;
      
    case 1: // Analog
      // Draw clock face
      int16_t cx = LCD_WIDTH / 2, cy = 200, r = 120;
      gfx->drawCircle(cx, cy, r, WHITE);
      gfx->drawCircle(cx, cy, r - 5, DARKGREY);
      
      // Hour marks
      for (int i = 0; i < 12; i++) {
        float angle = (i * 30 - 90) * DEG_TO_RAD;
        int16_t x1 = cx + cos(angle) * (r - 15);
        int16_t y1 = cy + sin(angle) * (r - 15);
        int16_t x2 = cx + cos(angle) * (r - 5);
        int16_t y2 = cy + sin(angle) * (r - 5);
        gfx->drawLine(x1, y1, x2, y2, WHITE);
      }
      
      // Hands
      float hourAngle = ((timeinfo.tm_hour % 12) + timeinfo.tm_min / 60.0) * 30 - 90;
      float minAngle = timeinfo.tm_min * 6 - 90;
      float secAngle = timeinfo.tm_sec * 6 - 90;
      
      hourAngle *= DEG_TO_RAD;
      minAngle *= DEG_TO_RAD;
      secAngle *= DEG_TO_RAD;
      
      // Hour hand
      gfx->drawLine(cx, cy, 
        cx + cos(hourAngle) * (r * 0.5), 
        cy + sin(hourAngle) * (r * 0.5), WHITE);
      // Minute hand
      gfx->drawLine(cx, cy, 
        cx + cos(minAngle) * (r * 0.75), 
        cy + sin(minAngle) * (r * 0.75), WHITE);
      // Second hand
      gfx->drawLine(cx, cy, 
        cx + cos(secAngle) * (r * 0.9), 
        cy + sin(secAngle) * (r * 0.9), RED);
      
      // Center dot
      gfx->fillCircle(cx, cy, 5, WHITE);
      break;
      
    case 2: // Hybrid
      // Digital time + analog seconds
      snprintf(timeStr, sizeof(timeStr), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
      gfx->setTextColor(appearanceAccentColor(), BLACK);
      gfx->setTextSize(4);
      tw = strlen(timeStr) * 24;
      gfx->setCursor((LCD_WIDTH - tw) / 2, 80);
      gfx->print(timeStr);
      
      // Small analog seconds
      cx = LCD_WIDTH / 2; cy = 280; r = 60;
      gfx->drawCircle(cx, cy, r, DARKGREY);
      secAngle = timeinfo.tm_sec * 6 - 90;
      secAngle *= DEG_TO_RAD;
      gfx->drawLine(cx, cy, cx + cos(secAngle) * (r - 5), cy + sin(secAngle) * (r - 5), RED);
      break;
      
    case 3: // Minimal
      snprintf(timeStr, sizeof(timeStr), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
      gfx->setTextColor(WHITE, BLACK);
      gfx->setTextSize(4);
      tw = strlen(timeStr) * 24;
      gfx->setCursor((LCD_WIDTH - tw) / 2, 220);
      gfx->print(timeStr);
      break;
  }
  
  // Date
  snprintf(dateStr, sizeof(dateStr), "%s, %02d %s %d", 
           getDayName(timeinfo.tm_wday).c_str(),
           timeinfo.tm_mday,
           getMonthName(timeinfo.tm_mon).c_str(),
           timeinfo.tm_year + 1900);
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  tw = strlen(dateStr) * 6;
  gfx->setCursor((LCD_WIDTH - tw) / 2, 320);
  gfx->print(dateStr);
  
  // Battery
  drawBatteryIndicator(LCD_WIDTH - 60, 10, batteryLevel, batteryCharging);
  
  // Step count
  gfx->setTextColor(GREEN, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(10, 10);
  gfx->print(getStepIcon());
  gfx->print(" ");
  gfx->print(formatNumber(dailyStepCount));
  
  // Notifications indicator
  if (phoneNotificationCount > 0) {
    gfx->fillCircle(LCD_WIDTH - 20, 40, 8, RED);
    gfx->setTextColor(WHITE, RED);
    gfx->setTextSize(1);
    gfx->setCursor(LCD_WIDTH - 24, 36);
    gfx->print(phoneNotificationCount > 9 ? "9+" : String(phoneNotificationCount));
  }
  
  // Bluetooth status
  if (bleServiceStarted) {
    gfx->setTextColor(bluetoothEnabled ? BLUE : DARKGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(LCD_WIDTH - 100, 10);
    gfx->print("\uE003"); // Bluetooth icon
  }
}

String getDayName(int day) {
  static const char* days[] = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sab"};
  return days[day % 7];
}

String getMonthName(int month) {
  static const char* months[] = {"Jan", "Fev", "Mar", "Abr", "Mai", "Jun", 
                                  "Jul", "Ago", "Set", "Out", "Nov", "Dez"};
  return months[month % 12];
}

void drawBatteryIndicator(int16_t x, int16_t y, uint8_t level, bool charging) {
  gfx->drawRect(x, y, 50, 20, WHITE);
  gfx->fillRect(x + 50, y + 5, 4, 10, WHITE);
  
  uint16_t color = getBatteryColor(level);
  if (charging) color = BLUE;
  
  int16_t fillW = level * 46 / 100;
  gfx->fillRect(x + 2, y + 2, fillW, 16, color);
  
  if (charging) {
    gfx->setTextColor(WHITE, color);
    gfx->setTextSize(1);
    gfx->setCursor(x + 12, y + 4);
    gfx->print("+");
  }
}

String getStepIcon() {
  return "\uE004"; // Walking icon
}

// ============================================================================
// MENU
// ============================================================================
static const char* menuItems[][9] = {
  // Page 0 - Main Apps
  {"Media", "Galeria", "Clima", "Cardio", "Passos", "Alarme", "Timer", "Config", "Sobre"},
  // Page 1 - Tools
  {"Cronometro", "Pomodoro", "Calc", "Gravador", "Bussola", "Lanterna", "Conect.", "WiFi", "Tarefas"},
  // Page 2 - Dev Tools
  {"Bleep", "GPS", "I2C", "Afinador", "BT Scan", "Tacometro", "Ambiente", "Sniffer", "Astro"},
  // Page 3 - Apps
  {"Loja", "Instalados", "GPS Track", "Notas", "Conversor", "SOS", "Media Ctrl", "EMF", "GPS View"},
  // Page 4 - Games
  {"Snake", "2048", "Tamagotchi"},
  // Page 5 - BLE
  {"Air Mouse", "Media BLE", "Notifs BLE"},
  // Page 6 - Phone
  {"Calendario", "Notifs", "Voz"},
  // Page 7 - More Games
  {"Dados", "Breakout", "Senhas"},
  // Page 8 - System
  {"Pinout", "Tasks", "Servicos", "Placa"},
  // Page 9 - Health
  {"Sono", "Treino", "Voz Assis"}
};

static const uint16_t menuIcons[][9] = {
  {0xE010, 0xE011, 0xE012, 0xE013, 0xE014, 0xE015, 0xE016, 0xE017, 0xE018},
  {0xE020, 0xE021, 0xE022, 0xE023, 0xE024, 0xE025, 0xE026, 0xE027, 0xE028},
  {0xE030, 0xE031, 0xE032, 0xE033, 0xE034, 0xE035, 0xE036, 0xE037, 0xE038},
  {0xE040, 0xE041, 0xE042, 0xE043, 0xE044, 0xE045, 0xE046, 0xE047, 0xE048},
  {0xE050, 0xE051, 0xE052},
  {0xE060, 0xE061, 0xE062},
  {0xE070, 0xE071, 0xE072},
  {0xE080, 0xE081, 0xE082},
  {0xE090, 0xE091, 0xE092, 0xE093},
  {0xE0A0, 0xE0A1, 0xE0A2}
};

static const AppState menuActions[][9] = {
  {AppState::STATE_MEDIA_PLAYER, AppState::STATE_GALLERY, AppState::STATE_WEATHER, 
   AppState::STATE_HEARTRATE_SPO2, AppState::STATE_STEP_COUNTER, AppState::STATE_ALARM, 
   AppState::STATE_TIMER, AppState::STATE_SETTINGS, AppState::STATE_ABOUT},
  {AppState::STATE_STOPWATCH, AppState::STATE_POMODORO, AppState::STATE_CALCULATOR,
   AppState::STATE_VOICE_RECORDER, AppState::STATE_REAL_COMPASS, AppState::STATE_FLASHLIGHT,
   AppState::STATE_CONNECTIVITY, AppState::STATE_WIFI_ANALYZER, AppState::STATE_TODO_LIST},
  {AppState::STATE_BLEEP_MIXER, AppState::STATE_GPS_VIEWER, AppState::STATE_I2C_SCANNER,
   AppState::STATE_INSTRUMENT_TUNER, AppState::STATE_BT_SCANNER, AppState::STATE_RPM_TACHOMETER,
   AppState::STATE_ENV_MONITOR, AppState::STATE_WIFI_SNIFFER, AppState::STATE_ASTRO_COMPASS},
  {AppState::STATE_APP_STORE, AppState::STATE_INSTALLED_APPS, AppState::STATE_GPS_TRACKER,
   AppState::STATE_VOICE_NOTES, AppState::STATE_UNIT_CONVERTER, AppState::STATE_SOS_FLASHLIGHT,
   AppState::STATE_BLE_MEDIA_CTRL, AppState::STATE_EMF_METER, AppState::STATE_GPS_VIEWER},
  {AppState::STATE_SNAKE, AppState::STATE_GAME_2048, AppState::STATE_TAMAGOTCHI},
  {AppState::STATE_AIR_MOUSE, AppState::STATE_BLE_MEDIA_CTRL, AppState::STATE_BLE_NOTIFICATIONS},
  {AppState::STATE_PHONE_CALENDAR, AppState::STATE_PHONE_NOTIFICATIONS, AppState::STATE_VOICE_ASSISTANT},
  {AppState::STATE_DICE, AppState::STATE_BREAKOUT, AppState::STATE_PASSWORD_GENERATOR},
  {AppState::STATE_GPIO_MANAGER, AppState::STATE_TASK_MANAGER, AppState::STATE_SERVICE_MANAGER, AppState::STATE_BOARD_VIEWER},
  {AppState::STATE_SLEEP_MONITOR, AppState::STATE_WORKOUT, AppState::STATE_VOICE_ASSISTANT}
};

void drawMenu() {
  gfx->fillScreen(BLACK);
  
  // Header
  gfx->fillRect(0, 0, LCD_WIDTH, 50, 0x1082);
  gfx->setTextColor(appearanceAccentColor(), 0x1082);
  gfx->setTextSize(2);
  gfx->setCursor(10, 15);
  gfx->print("Menu");
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setCursor(LCD_WIDTH - 80, 15);
  gfx->print(String(menuPage + 1) + "/" + String(MENU_PAGE_COUNT));
  
  // Grid
  int cols = (menuPage == 8) ? 2 : 3;
  int rows = (menuPage >= 4 && menuPage <= 7) ? 1 : 3;
  if (menuPage == 8) rows = 2;
  
  int cellW = (LCD_WIDTH - 40) / cols;
  int cellH = 100;
  int startX = 20;
  int startY = 70;
  
  int itemCount = (menuPage >= 4 && menuPage <= 7) ? 3 : 9;
  if (menuPage == 8) itemCount = 4;
  
  for (int i = 0; i < itemCount; i++) {
    int row = i / cols;
    int col = i % cols;
    
    int16_t x = startX + col * (cellW + 10);
    int16_t y = startY + row * (cellH + 10);
    
    // Highlight selected
    if (menuSelectedTile == i && millis() < menuSelectionUntil) {
      gfx->fillRoundRect(x - 2, y - 2, cellW + 4, cellH + 4, 10, appearanceAccentColor());
    } else {
      gfx->fillRoundRect(x, y, cellW, cellH, 10, 0x1082);
      gfx->drawRoundRect(x, y, cellW, cellH, 10, DARKGREY);
    }
    
    // Icon
    gfx->setTextColor(appearanceAccentColor(), 0x1082);
    gfx->setTextSize(3);
    gfx->setCursor(x + (cellW - 30) / 2, y + 20);
    // gfx->print(menuIcons[menuPage][i]); // Unicode icons
    
    // Label
    gfx->setTextColor(WHITE, 0x1082);
    gfx->setTextSize(1);
    const char* label = menuItems[menuPage][i];
    int16_t tw = strlen(label) * 6;
    gfx->setCursor(x + (cellW - tw) / 2, y + 70);
    gfx->print(label);
  }
  
  // Page indicators
  int indY = LCD_HEIGHT - 40;
  for (int p = 0; p < MENU_PAGE_COUNT; p++) {
    int16_t ix = (LCD_WIDTH - MENU_PAGE_COUNT * 20) / 2 + p * 20;
    if (p == menuPage) {
      gfx->fillCircle(ix + 10, indY, 4, appearanceAccentColor());
    } else {
      gfx->drawCircle(ix + 10, indY, 4, DARKGREY);
    }
  }
}

// ============================================================================
// CONTROL CENTER
// ============================================================================
void drawControlCenter() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 20);
  gfx->print("Central");
  
  // Brightness
  drawButton(20, 70, 180, 80, "Brilho", 0x1082, WHITE, appearanceAccentColor());
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(2);
  gfx->setCursor(70, 110);
  gfx->print(screenBrightness);
  gfx->print("%");
  
  // Theater mode
  drawButton(210, 70, 180, 80, theaterMode ? "Teatro ON" : "Teatro OFF", 
             theaterMode ? 0x2104 : 0x1082, WHITE, theaterMode ? RED : appearanceAccentColor());
  
  // Bluetooth
  drawButton(20, 170, 180, 80, bluetoothEnabled ? "BT ON" : "BT OFF", 
             bluetoothEnabled ? 0x1082 : 0x7BEF, WHITE, bluetoothEnabled ? BLUE : DARKGREY);
  
  // Flashlight
  drawButton(210, 170, 180, 80, "Lanterna", 0x1082, WHITE, YELLOW);
  
  // Quick settings
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 280);
  gfx->print("Deslize para baixo para fechar");
  
  // Battery large
  gfx->setTextSize(4);
  gfx->setTextColor(getBatteryColor(batteryLevel), BLACK);
  gfx->setCursor(150, 300);
  gfx->print(batteryLevel);
  gfx->print("%");
  
  if (batteryCharging) {
    gfx->setTextColor(BLUE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(150, 350);
    gfx->print("Carregando...");
  }
}

// ============================================================================
// AOD (Always On Display)
// ============================================================================
void drawAod() {
  gfx->fillScreen(BLACK);
  
  struct tm timeinfo;
  getLocalTime(&timeinfo);
  
  // Minimal time display
  char timeStr[16];
  snprintf(timeStr, sizeof(timeStr), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
  
  gfx->setTextColor(DARKGREY, BLACK); // Very dim
  gfx->setTextSize(3);
  int16_t tw = strlen(timeStr) * 18;
  gfx->setCursor((LCD_WIDTH - tw) / 2, 200);
  gfx->print(timeStr);
  
  // Battery
  gfx->setTextSize(1);
  gfx->setCursor(10, 10);
  gfx->print(batteryLevel);
  gfx->print("%");
  
  // Date
  char dateStr[32];
  snprintf(dateStr, sizeof(dateStr), "%02d/%02d", timeinfo.tm_mday, timeinfo.tm_mon + 1);
  gfx->setCursor(LCD_WIDTH - 50, 10);
  gfx->print(dateStr);
  
  // Only update once per minute (handled by power manager)
}

// ============================================================================
// SETTINGS
// ============================================================================
void drawSettings() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 20);
  gfx->print("Configuracoes");
  
  // Brightness slider
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 70);
  gfx->print("Brilho: ");
  gfx->print(screenBrightness);
  gfx->print("/255");
  
  gfx->drawRoundRect(20, 95, 370, 20, 10, DARKGREY);
  int fillW = screenBrightness * 366 / 255;
  gfx->fillRoundRect(22, 97, fillW, 16, 8, appearanceAccentColor());
  
  // Sound
  gfx->setCursor(20, 140);
  gfx->print("Som: ");
  gfx->print(soundLevel);
  gfx->print("% ");
  gfx->print(bleepMuted ? "(MUDO)" : "");
  
  // Power saving
  gfx->setCursor(20, 180);
  gfx->print("Economia: ");
  gfx->print(powerSavingMode ? "ATIVADO" : "DESLIGADO");
  
  // AOD
  gfx->setCursor(20, 210);
  gfx->print("AOD: ");
  gfx->print(aodEnabled ? "ATIVADO" : "DESLIGADO");
  
  // Screen timeout
  gfx->setCursor(20, 240);
  gfx->print("Timeout: ");
  gfx->print(screenTimeoutSeconds);
  gfx->print("s");
  
  // Appearance
  gfx->setCursor(20, 280);
  gfx->print("Aparencia >");
  
  // Date/Time
  gfx->setCursor(20, 310);
  gfx->print("Data e Hora >");
  
  // About
  gfx->setCursor(20, 340);
  gfx->print("Sobre >");
  
  // Quick actions
  gfx->fillRoundRect(20, 380, 370, 50, 10, 0x1082);
  gfx->setTextColor(appearanceAccentColor(), 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(60, 395);
  gfx->print("REDEFINIR CONFIGURACOES");
  
  // Version
  gfx->setTextColor(DARKGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(150, 450);
  gfx->print("v" FIRMWARE_VERSION);
}

// ============================================================================
// ABOUT
// ============================================================================
void drawAbout() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(160, 20);
  gfx->print("Sobre");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  int y = 80;
  auto printInfo = [&](const char* label, const char* value) {
    gfx->setCursor(40, y);
    gfx->print(label);
    gfx->setCursor(200, y);
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->print(value);
    gfx->setTextColor(WHITE, BLACK);
    y += 30;
  };
  
  printInfo("Placa:", "Waveshare ESP32-S3-Touch-AMOLED-2.06");
  printInfo("SKU:", "31957");
  printInfo("Display:", "CO5300 QSPI 410x502");
  printInfo("Touch:", "FT3168 I2C");
  printInfo("IMU:", "QMI8658 6-axis");
  printInfo("PMIC:", "AXP2101");
  printInfo("Audio:", "ES8311 I2S");
  printInfo("RTC:", "PCF85063");
  printInfo("Flash:", getFlashSize().c_str());
  printInfo("PSRAM:", String(ESP.getPsramSize() / (1024*1024) + " MB").c_str());
  printInfo("Firmware:", "v" FIRMWARE_VERSION);
  printInfo("SDK:", getSdkVersion().c_str());
  printInfo("Chip:", getChipModel().c_str() + " Rev " + getChipRevision());
  printInfo("Reset:", getResetReason().c_str());
  printInfo("Heap Livre:", String(esp_get_free_heap_size() / 1024) + " KB");
  
  // Back button
  drawButton(20, LCD_HEIGHT - 70, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens