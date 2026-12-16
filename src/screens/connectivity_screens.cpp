// Connectivity screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"

namespace Screens {

// ============================================================================
// WIFI ANALYZER
// ============================================================================
void drawWifiAnalyzer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Analisador WiFi");
  
  if (wifiScanning) {
    gfx->setTextColor(YELLOW, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(130, 60);
    gfx->print("Escaneando...");
    
    // Animated spinner
    static uint8_t spin = 0;
    spin = (spin + 1) % 4;
    const char* spins[] = {"|", "/", "-", "\\"};
    gfx->setCursor(220, 60);
    gfx->print(spins[spin]);
  } else {
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 60);
    gfx->print("Redes encontradas: ");
    gfx->print(wifiFoundCount);
  }
  
  // Network list
  if (wifiFoundCount > 0 && !wifiScanning) {
    // Would display actual scan results
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(20, 100);
    gfx->print("Toque em ESCANEAR para atualizar");
  }
  
  // Scan button
  drawButton(100, 300, 210, 60, wifiScanning ? "PARAR" : "ESCANEAR", 
             wifiScanning ? RED : 0x1082, WHITE, wifiScanning ? RED : appearanceAccentColor());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// CONNECTIVITY
// ============================================================================
void drawConnectivity() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_YELLOW, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 20);
  gfx->print("Conectividade");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  int y = 80;
  auto printStatus = [&](const char* label, const String& value, uint16_t color = WHITE) {
    gfx->setCursor(40, y);
    gfx->print(label);
    gfx->setTextColor(color, BLACK);
    gfx->setCursor(200, y);
    gfx->print(value);
    gfx->setTextColor(WHITE, BLACK);
    y += 35;
  };
  
  // WiFi
  if (WiFi.status() == WL_CONNECTED) {
    printStatus("Wi-Fi:", WiFi.SSID(), GREEN);
    printStatus("IP:", WiFi.localIP().toString().c_str(), LIGHTGREY);
    printStatus("RSSI:", String(WiFi.RSSI()) + " dBm", 
                WiFi.RSSI() > -50 ? GREEN : (WiFi.RSSI() > -70 ? YELLOW : RED));
  } else {
    printStatus("Wi-Fi:", "Desconectado", RED);
  }
  
  // BLE
  printStatus("BLE:", bleServiceStarted ? "Ativo" : "Inativo", bleServiceStarted ? GREEN : RED);
  printStatus("Companion:", phoneCompanionConnected ? "Conectado" : "Desconectado", 
              phoneCompanionConnected ? GREEN : RED);
  printStatus("BLE HID:", airMouseClientConnected ? "Conectado" : "Aguardando",
              airMouseClientConnected ? GREEN : ORANGE);
  
  // Device info
  y += 20;
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(40, y);
  gfx->print("MAC: ");
  gfx->print(WiFi.macAddress());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// BLE MEDIA CONTROL
// ============================================================================
void drawBleMediaCtrl() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 20);
  gfx->print("Controle Media");
  
  // Connection status
  gfx->setTextColor(phoneCompanionConnected ? GREEN : ORANGE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 60);
  gfx->print(phoneCompanionConnected ? "Companion Conectado" : "Aguardando Companion...");
  
  // Media controls
  drawButton(20, 90, 175, 70, "ANTERIOR", 0x1082, WHITE, appearanceAccentColor());
  drawButton(215, 90, 175, 70, "PROXIMA", 0x1082, WHITE, appearanceAccentColor());
  
  drawButton(20, 180, 115, 70, "REWIND", 0x1082, WHITE, appearanceAccentColor());
  drawButton(155, 180, 100, 70, "PLAY/PAUSE", 0x2104, WHITE, GREEN);
  drawButton(275, 180, 115, 70, "FORWARD", 0x1082, WHITE, appearanceAccentColor());
  
  // Volume
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(20, 270);
  gfx->print("Volume: ");
  gfx->print(soundLevel);
  gfx->print("%");
  
  drawButton(20, 295, 175, 50, "VOL -", 0x1082, WHITE, TFT_MAGENTA);
  drawButton(215, 295, 175, 50, "VOL +", 0x1082, WHITE, TFT_MAGENTA);
  
  // Device controls
  drawButton(20, 370, 370, 50, "LOCALIZAR CELULAR", 0x1082, WHITE, BLUE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// HTTP CLIENT
// ============================================================================
void drawHttpClient() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_GREEN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 20);
  gfx->print("Cliente HTTP");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  if (WiFi.status() == WL_CONNECTED) {
    gfx->setCursor(20, 80);
    gfx->print("Conectado a: ");
    gfx->print(WiFi.SSID());
    
    gfx->setCursor(20, 120);
    gfx->print("IP Local: ");
    gfx->print(WiFi.localIP().toString());
    
    gfx->setCursor(20, 180);
    gfx->print("Pronto para requisicoes REST");
    
    // Test buttons
    drawButton(20, 250, 175, 50, "GET Example", 0x1082, WHITE, GREEN);
    drawButton(215, 250, 175, 50, "POST Test", 0x1082, WHITE, BLUE);
  } else {
    gfx->setCursor(80, 200);
    gfx->setTextColor(ORANGE, BLACK);
    gfx->print("Conecte o Wi-Fi primeiro");
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// BT SCANNER
// ============================================================================
void drawBtScanner() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(90, 20);
  gfx->print("Scanner Bluetooth");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 80);
  gfx->print("Modo: BLE Peripheral");
  gfx->setCursor(20, 110);
  gfx->print("Nome: Smartwatch_OS_V4");
  gfx->setCursor(20, 140);
  gfx->print("Servicos: HID, Battery, Companion");
  
  if (bleServiceStarted) {
    gfx->setTextColor(GREEN, BLACK);
    gfx->setCursor(20, 180);
    gfx->print("Status: Advertising ativo");
    
    if (phoneCompanionConnected) {
      gfx->setCursor(20, 210);
      gfx->print("Cliente conectado!");
    }
  } else {
    gfx->setTextColor(RED, BLACK);
    gfx->setCursor(20, 180);
    gfx->print("BLE nao iniciado");
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens