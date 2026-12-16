// System screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// BRIGHTNESS CONTROL
// ============================================================================
void drawBrightnessCtrl() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 20);
  gfx->print("Brilho e Tela");
  
  // Current brightness display
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(3);
  gfx->setCursor(160, 70);
  gfx->print(screenBrightness);
  gfx->print(" / 255");
  
  // Slider
  gfx->drawRoundRect(30, 120, 350, 24, 12, DARKGREY);
  int fillW = screenBrightness * 346 / 255;
  gfx->fillRoundRect(32, 122, fillW, 20, 10, appearanceAccentColor());
  
  // Buttons
  drawButton(30, 160, 100, 50, "-", 0x1082, WHITE, appearanceAccentColor());
  drawButton(150, 160, 110, 50, "Padrao", 0x1082, WHITE, YELLOW);
  drawButton(280, 160, 100, 50, "+", 0x1082, WHITE, appearanceAccentColor());
  
  // Power saving toggle
  gfx->fillRoundRect(30, 230, 180, 60, 12, 0x1082);
  gfx->drawRoundRect(30, 230, 180, 60, 12, powerSavingMode ? GREEN : DARKGREY);
  gfx->setTextColor(powerSavingMode ? GREEN : WHITE, 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(45, 250);
  gfx->print(powerSavingMode ? "Economia: ATIVA" : "Economia: OFF");
  
  // AOD toggle
  gfx->fillRoundRect(230, 230, 150, 60, 12, 0x1082);
  gfx->drawRoundRect(230, 230, 150, 60, 12, aodEnabled ? appearanceAccentColor() : DARKGREY);
  gfx->setTextColor(aodEnabled ? WHITE : LIGHTGREY, 0x1082);
  gfx->setCursor(260, 250);
  gfx->print(aodEnabled ? "AOD: ON" : "AOD: OFF");
  
  // Screen timeout
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(120, 310);
  gfx->print("Timeout da tela");
  
  gfx->setTextSize(2);
  gfx->setCursor(180, 335);
  gfx->print(screenTimeoutSeconds);
  gfx->print(" s");
  
  drawButton(50, 330, 60, 50, "-", 0x1082, WHITE, appearanceAccentColor());
  drawButton(300, 330, 60, 50, "+", 0x1082, WHITE, appearanceAccentColor());
  
  // Back button
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// POWER SAVING
// ============================================================================
void drawPowerSaving() {
  drawBrightnessCtrl(); // Same screen
}

// ============================================================================
// APPEARANCE SETTINGS
// ============================================================================
void drawAppearanceSettings() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 20);
  gfx->print("Aparencia");
  
  // Accent color picker
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 70);
  gfx->print("Cor de destaque:");
  
  for (int i = 0; i < APPEARANCE_COLOR_COUNT; i++) {
    int16_t x = 40 + i * 45;
    int16_t y = 100;
    
    if (i == appearanceColorIndex) {
      gfx->drawCircle(x, y, 22, WHITE);
    } else {
      gfx->drawCircle(x, y, 22, DARKGREY);
    }
    gfx->fillCircle(x, y, 18, APPEARANCE_ACCENT_COLORS[i]);
  }
  
  gfx->setTextColor(APPEARANCE_ACCENT_COLORS[appearanceColorIndex], BLACK);
  gfx->setCursor(20, 145);
  gfx->print(APPEARANCE_COLOR_NAMES[appearanceColorIndex]);
  
  // Watch face style
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(20, 180);
  gfx->print("Estilo do mostrador:");
  
  drawButton(30, 210, 80, 50, "<", 0x1082, WHITE, appearanceAccentColor());
  gfx->fillRoundRect(120, 210, 170, 50, 10, 0x1082);
  gfx->drawRoundRect(120, 210, 170, 50, 10, DARKGREY);
  gfx->setTextColor(appearanceAccentColor(), 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(145, 225);
  gfx->print(WATCH_FACE_STYLE_NAMES[watchFaceStyle]);
  drawButton(300, 210, 80, 50, ">", 0x1082, WHITE, appearanceAccentColor());
  
  // Wallpaper
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(20, 280);
  gfx->print("Wallpaper: ");
  gfx->print(wallpapers[wallpaperIndex].name);
  
  // Font
  gfx->setCursor(20, 320);
  gfx->print("Fonte: ");
  gfx->print(FONT_OPTIONS[selectedFontIndex].name);
  
  // Back button
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// DATE TIME SETTINGS
// ============================================================================
void drawDateTimeSettings() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Data e Hora");
  
  static const char* labels[] = {"Ano", "Mes", "Dia", "Hora", "Minuto", "Fuso (UTC)"};
  char values[6][16];
  
  snprintf(values[0], 16, "%04d", dateTimeDraft.tm_year + 1900);
  snprintf(values[1], 16, "%02d", dateTimeDraft.tm_mon + 1);
  snprintf(values[2], 16, "%02d", dateTimeDraft.tm_mday);
  snprintf(values[3], 16, "%02d", dateTimeDraft.tm_hour);
  snprintf(values[4], 16, "%02d", dateTimeDraft.tm_min);
  snprintf(values[5], 16, "%+03ld", timezoneOffsetSeconds / 3600);
  
  for (int i = 0; i < 6; i++) {
    int16_t y = 70 + i * 55;
    
    gfx->fillRoundRect(20, y, 370, 48, 10, 0x1082);
    gfx->drawRoundRect(20, y, 370, 48, 10, DARKGREY);
    
    gfx->setTextColor(WHITE, 0x1082);
    gfx->setTextSize(1);
    gfx->setCursor(35, y + 18);
    gfx->print(labels[i]);
    
    gfx->setTextColor(appearanceAccentColor(), 0x1082);
    gfx->setTextSize(2);
    gfx->setCursor(150, y + 16);
    gfx->print(values[i]);
    
    drawButton(310, y + 8, 40, 32, "-", 0x1082, WHITE, appearanceAccentColor());
    drawButton(355, y + 8, 40, 32, "+", 0x1082, WHITE, appearanceAccentColor());
  }
  
  // Save button
  drawButton(30, 400, 160, 50, "SALVAR", 0x2104, WHITE, GREEN);
  
  // NTP Sync button
  drawButton(220, 400, 160, 50, "SINC NTP", 0x1082, WHITE, appearanceAccentColor());
  
  // Status
  if (dateTimeStatus.length() > 0) {
    gfx->setTextColor(YELLOW, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(60, 460);
    gfx->print(dateTimeStatus);
  }
}

// ============================================================================
// SOUND CONTROL
// ============================================================================
void drawSoundCtrl() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 20);
  gfx->print("Som e Alertas");
  
  // Volume display
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(4);
  gfx->setCursor(170, 80);
  gfx->print(soundLevel);
  gfx->print("%");
  
  // Slider
  gfx->drawRoundRect(30, 150, 350, 24, 12, DARKGREY);
  int fillW = soundLevel * 346 / 100;
  gfx->fillRoundRect(32, 152, fillW, 20, 10, TFT_MAGENTA);
  
  // Buttons
  drawButton(30, 190, 100, 50, "-", 0x1082, WHITE, TFT_MAGENTA);
  drawButton(150, 190, 110, 50, bleepMuted ? "MUDO" : "ATIVO", 
             bleepMuted ? RED : 0x1082, WHITE, bleepMuted ? RED : TFT_MAGENTA);
  drawButton(280, 190, 100, 50, "+", 0x1082, WHITE, TFT_MAGENTA);
  
  // Test sound
  drawButton(80, 260, 250, 60, "TESTAR SOM", 0x2104, WHITE, TFT_MAGENTA);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// NOTIFICATION SETTINGS
// ============================================================================
void drawNotificationSettings() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Notificacoes");
  
  gfx->fillRoundRect(20, 80, 370, 80, 12, 0x1082);
  gfx->drawRoundRect(20, 80, 370, 80, 12, notificationsEnabled ? GREEN : DARKGREY);
  
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(1);
  gfx->setCursor(40, 115);
  gfx->print(notificationsEnabled ? "Alertas no relogio: ATIVADOS" : "Alertas no relogio: DESATIVADOS");
  
  // Vibration settings
  gfx->setCursor(40, 180);
  gfx->print("Vibracao: ATIVADA");
  
  // Per-app settings placeholder
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(40, 240);
  gfx->print("Configuracoes por app em desenvolvimento");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// SCREEN TIMEOUT
// ============================================================================
void drawScreenTimeout() {
  drawBrightnessCtrl(); // Same as brightness control
}

} // namespace Screens