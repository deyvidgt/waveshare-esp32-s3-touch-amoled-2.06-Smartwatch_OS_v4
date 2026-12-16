// App screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// MEDIA PLAYER
// ============================================================================
void drawMediaPlayer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Media Player");
  
  // Album art placeholder
  gfx->fillRoundRect(60, 60, 120, 120, 10, 0x1082);
  gfx->drawRoundRect(60, 60, 120, 120, 10, appearanceAccentColor());
  gfx->setTextColor(LIGHTGREY, 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(85, 115);
  gfx->print("MUSIC");
  
  // Track info
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(200, 70);
  gfx->print("Track Name");
  gfx->setCursor(200, 100);
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->print("Artist Name");
  gfx->setCursor(200, 130);
  gfx->print("Album Name");
  
  // Progress bar
  gfx->drawRoundRect(30, 200, 350, 12, 6, DARKGREY);
  gfx->fillRoundRect(32, 202, 150, 8, 4, appearanceAccentColor());
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(30, 220);
  gfx->print("1:23");
  gfx->setCursor(330, 220);
  gfx->print("3:45");
  
  // Controls
  drawButton(60, 250, 70, 70, "<<", 0x1082, WHITE, appearanceAccentColor());
  drawButton(140, 250, 70, 70, "||", 0x2104, WHITE, GREEN);
  drawButton(220, 250, 70, 70, ">>", 0x1082, WHITE, appearanceAccentColor());
  drawButton(300, 250, 70, 70, "[]", 0x1082, WHITE, appearanceAccentColor());
  
  // Volume
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(30, 340);
  gfx->print("Vol: ");
  gfx->print(soundLevel);
  gfx->print("%");
  
  gfx->drawRoundRect(30, 360, 350, 12, 6, DARKGREY);
  int fillW = soundLevel * 346 / 100;
  gfx->fillRoundRect(32, 362, fillW, 8, 4, TFT_MAGENTA);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// GALLERY
// ============================================================================
void drawGallery() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(150, 20);
  gfx->print("Galeria");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(80, 200);
  gfx->print("Nenhuma imagem salva");
  gfx->setCursor(60, 230);
  gfx->print("Use o app companion para transferir");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// VOICE RECORDER
// ============================================================================
void drawVoiceRecorder() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 20);
  gfx->print("Gravador Voz");
  
  static bool recording = false;
  static uint32_t recordStart = 0;
  
  if (recording) {
    gfx->setTextColor(RED, BLACK);
    gfx->setTextSize(4);
    gfx->setCursor(150, 120);
    gfx->print("REC");
    
    uint32_t elapsed = (millis() - recordStart) / 1000;
    gfx->setTextSize(2);
    gfx->setCursor(160, 180);
    gfx->printf("%02d:%02d", elapsed / 60, elapsed % 60);
    
    drawButton(100, 250, 210, 70, "PARAR", RED, WHITE, RED);
  } else {
    gfx->setTextColor(TFT_MAGENTA, BLACK);
    gfx->setTextSize(3);
    gfx->setCursor(140, 140);
    gfx->print("MICROFONE");
    
    drawButton(100, 250, 210, 70, "GRAVAR", 0x2104, WHITE, TFT_MAGENTA);
  }
  
  // Recordings list
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 350);
  gfx->print("Gravacoes salvas: 0");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// TIMER
// ============================================================================
void drawTimer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(160, 20);
  gfx->print("Timer");
  
  static uint32_t timerDuration = 60; // seconds
  static bool timerRunning = false;
  static uint32_t timerStart = 0;
  static uint32_t timerRemaining = 60;
  
  if (timerRunning) {
    timerRemaining = timerDuration - (millis() - timerStart) / 1000;
    if ((int32_t)timerRemaining <= 0) {
      timerRunning = false;
      timerRemaining = 0;
      vibratePattern((uint16_t[]){200, 100, 200}, 3);
    }
  }
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(5);
  gfx->setCursor(120, 100);
  gfx->printf("%02d:%02d", timerRemaining / 60, timerRemaining % 60);
  
  // Preset buttons
  drawButton(30, 200, 80, 50, "1m", 0x1082, WHITE, appearanceAccentColor());
  drawButton(120, 200, 80, 50, "5m", 0x1082, WHITE, appearanceAccentColor());
  drawButton(210, 200, 80, 50, "10m", 0x1082, WHITE, appearanceAccentColor());
  drawButton(300, 200, 80, 50, "30m", 0x1082, WHITE, appearanceAccentColor());
  
  // Custom time
  drawButton(30, 260, 175, 50, "- 1min", 0x1082, WHITE, appearanceAccentColor());
  drawButton(215, 260, 175, 50, "+ 1min", 0x1082, WHITE, appearanceAccentColor());
  
  // Start/Stop/Reset
  if (timerRunning) {
    drawButton(30, 330, 175, 60, "PAUSAR", 0x1082, WHITE, ORANGE);
  } else {
    drawButton(30, 330, 175, 60, timerRemaining == timerDuration ? "INICIAR" : "CONTINUAR", 0x2104, WHITE, GREEN);
  }
  drawButton(215, 330, 175, 60, "RESET", 0x1082, WHITE, RED);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// ALARM
// ============================================================================
void drawAlarm() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_ORANGE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(160, 20);
  gfx->print("Alarmes");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(60, 200);
  gfx->print("Nenhum alarme configurado");
  gfx->setCursor(40, 230);
  gfx->print("Toque em + para adicionar");
  
  drawButton(300, 80, 80, 40, "+", 0x2104, WHITE, GREEN);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// STOPWATCH
// ============================================================================
void drawStopwatch() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_CYAN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 20);
  gfx->print("Cronometro");
  
  static bool running = false;
  static uint32_t startTime = 0;
  static uint32_t elapsed = 0;
  static uint32_t laps[10];
  static uint8_t lapCount = 0;
  
  if (running) {
    elapsed = millis() - startTime;
  }
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(5);
  gfx->setCursor(80, 100);
  gfx->printf("%02d:%02d.%02d", 
    elapsed / 60000, (elapsed % 60000) / 1000, (elapsed % 1000) / 10);
  
  // Controls
  if (running) {
    drawButton(60, 220, 130, 60, "PAUSAR", 0x1082, WHITE, ORANGE);
  } else {
    drawButton(60, 220, 130, 60, elapsed == 0 ? "INICIAR" : "CONTINUAR", 0x2104, WHITE, GREEN);
  }
  drawButton(220, 220, 130, 60, running ? "VOLTA" : "RESET", 0x1082, WHITE, running ? TFT_CYAN : RED);
  
  // Laps
  if (lapCount > 0) {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(30, 300);
    gfx->print("Voltas:");
    for (int i = 0; i < min(lapCount, (uint8_t)4); i++) {
      gfx->setCursor(30, 325 + i * 20);
      gfx->printf("%d. %02d:%02d.%02d", i + 1,
        laps[i] / 60000, (laps[i] % 60000) / 1000, (laps[i] % 1000) / 10);
    }
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// CALCULATOR
// ============================================================================
void drawCalculator() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 20);
  gfx->print("Calculadora");
  
  static String display = "0";
  static String operand1 = "";
  static String operand2 = "";
  static char operation = 0;
  static bool newInput = true;
  
  // Display
  gfx->fillRoundRect(20, 60, 370, 70, 10, 0x1082);
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(3);
  gfx->setCursor(40, 85);
  gfx->print(display);
  
  // Buttons
  const char* buttons[4][4] = {
    {"C", "+/-", "%", "/"},
    {"7", "8", "9", "x"},
    {"4", "5", "6", "-"},
    {"1", "2", "3", "+"},
    {"0", ".", "=", ""}
  };
  
  for (int row = 0; row < 5; row++) {
    for (int col = 0; col < 4; col++) {
      if (row == 4 && col == 3) continue; // Skip last
      
      int16_t x = 20 + col * 95;
      int16_t y = 150 + row * 60;
      int16_t w = 85;
      int16_t h = 50;
      
      if (row == 4 && col == 0) { // 0 is wider
        w = 180;
      }
      if (row == 4 && col == 2) { // = position
        x = 210;
      }
      
      uint16_t bgColor = 0x1082;
      uint16_t borderColor = DARKGREY;
      
      if (row == 0 || col == 3) {
        bgColor = appearanceAccentColor();
        borderColor = appearanceAccentColor();
      } else if (row == 4 && col == 2) {
        bgColor = GREEN;
        borderColor = GREEN;
      }
      
      drawButton(x, y, w, h, buttons[row][col], bgColor, WHITE, borderColor);
    }
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// COMPASS
// ============================================================================
void drawCompass() {
  drawRealCompass(); // Same as real compass
}

// ============================================================================
// WEATHER
// ============================================================================
void drawWeather() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Clima Atual");
  
  if (weatherHasData) {
    // Temperature
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(5);
    gfx->setCursor(140, 80);
    gfx->print(weatherTemperature, 1);
    gfx->setTextSize(2);
    gfx->print("C");
    
    // Condition
    gfx->setTextColor(appearanceAccentColor(), BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(100, 160);
    gfx->print(weatherDescription(weatherCode));
    
    // Details
    gfx->setTextColor(WHITE, BLACK);
    gfx->setCursor(50, 200);
    gfx->print("Sensacao: ");
    gfx->print(weatherFeelsLike, 1);
    gfx->print("C");
    
    gfx->setCursor(50, 230);
    gfx->print("Umidade: ");
    gfx->print(weatherHumidity);
    gfx->print("%");
    
    gfx->setCursor(50, 260);
    gfx->print("Atualizado: ");
    struct tm ti;
    if (getLocalTime(&ti)) {
      gfx->printf("%02d:%02d", ti.tm_hour, ti.tm_min);
    }
  } else {
    gfx->setTextColor(ORANGE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(80, 200);
    gfx->print("Sem dados meteorologicos");
    gfx->setCursor(70, 230);
    gfx->print("Conecte Wi-Fi e toque em ATUALIZAR");
  }
  
  // Status
  gfx->setTextColor(YELLOW, BLACK);
  gfx->setCursor(80, 300);
  gfx->print(weatherStatus);
  
  // Refresh button
  drawButton(80, 340, 250, 60, "ATUALIZAR CLIMA", 0x1082, WHITE, appearanceAccentColor());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// FLASHLIGHT
// ============================================================================
void drawFlashlight() {
  gfx->fillScreen(WHITE);
  gfx->setBrightness(255);
  
  // Tap to exit
  gfx->setTextColor(BLACK, WHITE);
  gfx->setTextSize(1);
  gfx->setCursor(120, 450);
  gfx->print("Toque para sair");
}

// ============================================================================
// POMODORO
// ============================================================================
void drawPomodoro() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_RED, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 20);
  gfx->print("Pomodoro");
  
  static uint32_t pomodoroTime = 25 * 60; // 25 minutes
  static bool running = false;
  static uint32_t startTime = 0;
  static bool isWork = true;
  
  if (running) {
    pomodoroTime = isWork ? 25 * 60 : 5 * 60;
    uint32_t elapsed = (millis() - startTime) / 1000;
    if (elapsed >= pomodoroTime) {
      running = false;
      isWork = !isWork;
      vibratePattern((uint16_t[]){300, 100, 300, 100, 300}, 5);
    }
    pomodoroTime -= elapsed;
  }
  
  gfx->setTextColor(isWork ? TFT_RED : TFT_GREEN, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(150, 70);
  gfx->print(isWork ? "FOCO" : "PAUSA");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(5);
  gfx->setCursor(110, 120);
  gfx->printf("%02d:%02d", pomodoroTime / 60, pomodoroTime % 60);
  
  // Progress circle
  int16_t cx = LCD_WIDTH / 2, cy = 250, r = 60;
  float progress = 1.0f - (float)pomodoroTime / (isWork ? 25 * 60 : 5 * 60);
  
  gfx->drawCircle(cx, cy, r, DARKGREY);
  
  // Draw progress arc
  for (float a = -90; a < -90 + progress * 360; a += 2) {
    float rad = a * DEG_TO_RAD;
    int16_t x = cx + cos(rad) * r;
    int16_t y = cy + sin(rad) * r;
    gfx->drawPixel(x, y, isWork ? TFT_RED : TFT_GREEN);
  }
  
  // Controls
  if (running) {
    drawButton(60, 350, 130, 60, "PAUSAR", 0x1082, WHITE, ORANGE);
  } else {
    drawButton(60, 350, 130, 60, pomodoroTime == (isWork ? 25 * 60 : 5 * 60) ? "INICIAR" : "CONTINUAR", 0x2104, WHITE, GREEN);
  }
  drawButton(220, 350, 130, 60, "RESET", 0x1082, WHITE, RED);
  
  // Presets
  drawButton(30, 420, 80, 40, "25m", 0x1082, WHITE, TFT_RED);
  drawButton(120, 420, 80, 40, "5m", 0x1082, WHITE, TFT_GREEN);
  drawButton(210, 420, 80, 40, "15m", 0x1082, WHITE, TFT_BLUE);
  drawButton(300, 420, 80, 40, "10m", 0x1082, WHITE, TFT_ORANGE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens