// Companion screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"
#include "../ble/ble_manager.h"

namespace Screens {

// ============================================================================
// PHONE CALENDAR
// ============================================================================
static String calEvents[20] = {
  "09:00 - Reuniao equipe",
  "12:30 - Almoco",
  "14:00 - Call cliente",
  "16:00 - Review codigo",
  "18:00 - Academia"
};
static int calEventCount = 5;

void drawPhoneCalendar() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_BLUE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Calendario Tel");
  
  struct tm ti;
  if (getLocalTime(&ti)) {
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 50);
    gfx->printf("Hoje: %02d/%02d/%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
  }
  
  if (calEventCount > 0) {
    for (int i = 0; i < calEventCount && i < 15; i++) {
      int y = 80 + i * 25;
      
      gfx->setTextColor(TFT_CYAN, BLACK);
      gfx->setTextSize(1);
      gfx->setCursor(20, y);
      gfx->print(calEvents[i]);
      
      // Reminder indicator
      gfx->fillCircle(360, y + 8, 5, ORANGE);
    }
  } else {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(50, 200);
    gfx->print("Nenhum evento sincronizado");
    gfx->setCursor(40, 230);
    gfx->print("Conecte app companion no telefone");
  }
  
  // Sync button
  drawButton(80, 350, 250, 50, "SINCRONIZAR AGORA", 0x2104, WHITE, TFT_BLUE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// PHONE NOTIFICATIONS
// ============================================================================
#define MAX_PHONE_NOTIFS 30
static String phoneNotifs[MAX_PHONE_NOTIFS];
static uint32_t phoneNotifTimes[MAX_PHONE_NOTIFS];
static uint8_t phoneNotifIcons[MAX_PHONE_NOTIFS];
static int phoneNotifCount = 0;

void addPhoneNotification(const char* app, const char* title, const char* msg) {
  if (phoneNotifCount >= MAX_PHONE_NOTIFS) {
    // Shift down
    for (int i = 1; i < MAX_PHONE_NOTIFS; i++) {
      phoneNotifs[i - 1] = phoneNotifs[i];
      phoneNotifTimes[i - 1] = phoneNotifTimes[i];
      phoneNotifIcons[i - 1] = phoneNotifIcons[i];
    }
    phoneNotifCount = MAX_PHONE_NOTIFS - 1;
  }
  
  phoneNotifs[phoneNotifCount] = String(app) + ": " + title + " - " + msg;
  phoneNotifTimes[phoneNotifCount] = millis();
  phoneNotifIcons[phoneNotifCount] = 0; // placeholder
  phoneNotifCount++;
}

void drawPhoneNotifications() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_GREEN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(80, 10);
  gfx->print("Notif. Telefone");
  
  if (phoneNotifCount > 0) {
    for (int i = phoneNotifCount - 1; i >= 0 && i > phoneNotifCount - 15; i--) {
      int idx = phoneNotifCount - 1 - i;
      int y = 50 + idx * 28;
      
      // App color based on index
      uint16_t appColor = appearanceAccentColor();
      
      gfx->fillRoundRect(10, y, 390, 25, 3, 0x1082);
      gfx->setTextColor(WHITE, 0x1082);
      gfx->setTextSize(1);
      gfx->setCursor(15, y + 6);
      gfx->print(phoneNotifs[i]);
      
      // Time ago
      uint32_t ago = (millis() - phoneNotifTimes[i]) / 1000;
      gfx->setTextColor(LIGHTGREY, 0x1082);
      gfx->setCursor(320, y + 6);
      if (ago < 60) gfx->printf("%ds", ago);
      else if (ago < 3600) gfx->printf("%dm", ago / 60);
      else gfx->printf("%dh", ago / 3600);
    }
  } else {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(50, 200);
    gfx->print("Nenhuma notificacao");
    gfx->setCursor(40, 230);
    gfx->print("Ative pareamento no app companion");
  }
  
  // Clear all
  if (phoneNotifCount > 0) {
    drawButton(80, 400, 250, 40, "LIMPAR TODAS", RED, WHITE, RED);
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// BLE NOTIFICATIONS (from smartwatch to phone)
// ============================================================================
static String bleNotifs[20] = {
  "Freq. cardiaca alta: 135 bpm",
  "Meta de passos atingida!",
  "Bateria baixa: 15%",
  "Chamada perdida: Maria",
  "MSG WhatsApp: Oi, tudo bem?"
};
static int bleNotifCount = 5;

void drawBleNotifications() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_BLUE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(80, 10);
  gfx->print("Notif. BLE");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 50);
  gfx->print("Enviadas para o telefone:");
  
  if (bleNotifCount > 0) {
    for (int i = 0; i < bleNotifCount && i < 15; i++) {
      int y = 80 + i * 25;
      
      gfx->fillRoundRect(10, y, 390, 22, 3, 0x1082);
      gfx->setTextColor(WHITE, 0x1082);
      gfx->setTextSize(1);
      gfx->setCursor(15, y + 5);
      gfx->print(bleNotifs[i]);
      
      // Status
      gfx->setTextColor(GREEN, 0x1082);
      gfx->setCursor(330, y + 5);
      gfx->print("ENTREGUE");
    }
  } else {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(50, 150);
    gfx->print("Nenhuma notificacao enviada");
  }
  
  // Test notification
  drawButton(80, 380, 250, 50, "ENVIAR TESTE", 0x2104, WHITE, TFT_BLUE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// VOICE ASSISTANT
// ============================================================================
static bool voiceListening = false;
static String voiceResult = "";
static uint32_t voiceStartTime = 0;

void drawVoiceAssistant() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_MAGENTA, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Assistente Voz");
  
  if (voiceListening) {
    // Animated listening indicator
    int dots = (millis() / 300) % 4;
    
    gfx->setTextColor(RED, BLACK);
    gfx->setTextSize(4);
    gfx->setCursor(130, 120);
    gfx->print("OUVINDO");
    
    gfx->setTextSize(1);
    gfx->setCursor(150, 180);
    for (int i = 0; i < dots; i++) gfx->print(".");
    
    // Waveform visualization
    for (int i = 0; i < 40; i++) {
      int h = random(5, 40);
      gfx->fillRect(30 + i * 9, 250 - h, 6, h, RED);
    }
    
    drawButton(100, 320, 210, 60, "PARAR", RED, WHITE, RED);
  } else {
    gfx->setTextColor(TFT_MAGENTA, BLACK);
    gfx->setTextSize(3);
    gfx->setCursor(130, 140);
    gfx->print("MICROFONE");
    
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(40, 200);
    gfx->print("Toque para ativar comando de voz");
    gfx->setCursor(50, 220);
    gfx->print("Comandos: hora, clima, alarme, timer");
    gfx->setCursor(50, 240);
    gfx->print("notificacao, ligar lanterna, etc");
    
    drawButton(80, 290, 250, 70, "ATIVAR VOZ", 0x2104, WHITE, TFT_MAGENTA);
  }
  
  // Last result
  if (voiceResult.length() > 0) {
    gfx->fillRoundRect(20, 380, 370, 60, 10, 0x1082);
    gfx->setTextColor(WHITE, 0x1082);
    gfx->setTextSize(1);
    gfx->setCursor(30, 390);
    gfx->print("Voce disse: ");
    gfx->print(voiceResult);
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens