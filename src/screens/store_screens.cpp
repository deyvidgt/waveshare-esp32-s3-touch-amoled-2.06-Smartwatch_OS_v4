// Store screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"
#include "../storage/storage_manager.h"

namespace Screens {

// ============================================================================
// APP STORE
// ============================================================================
struct AppStoreItem {
  const char* name;
  const char* developer;
  const char* version;
  const char* category;
  const char* description;
  uint32_t size;
  uint16_t iconColor;
  bool installed;
  bool updateAvailable;
};

static AppStoreItem storeApps[] = {
  {"Calculadora Pro", "DevTeam", "2.1.0", "Utilidades", "Calc cientifica + historico", 45000, TFT_BLUE, true, false},
  {"Temporizador+", "TimeLab", "1.5.2", "Utilidades", "Multi-timers, presets", 32000, TFT_ORANGE, false, false},
  {"Conversor Uni", "UnitCo", "3.0.1", "Utilidades", "100+ unidades", 58000, TFT_GREEN, false, true},
  {"Notas Rápidas", "NoteApp", "1.0.0", "Produtividade", "Markdown, sync cloud", 67000, TFT_CYAN, false, false},
  {"Lista Tarefas", "TaskMaster", "2.3.1", "Produtividade", "Subtarefas, lembretes", 41000, TFT_MAGENTA, true, true},
  {"Pomodoro Pro", "FocusInc", "1.2.0", "Saude", "Estatisticas, sons", 29000, TFT_RED, false, false},
  {"Monitor Sono", "SleepTech", "3.1.4", "Saude", "Ciclos, relatorios", 72000, TFT_BLUE, false, false},
  {"Frequencia Card", "HeartLab", "1.0.0", "Saude", "HRV, zonas, export", 53000, TFT_RED, false, true},
  {"Snake Classic", "RetroGames", "1.0.0", "Jogos", "Modo classico + cores", 18000, TFT_GREEN, true, false},
  {"2048 Deluxe", "PuzzleCo", "2.0.1", "Jogos", "Temas, undo, stats", 35000, TFT_ORANGE, false, false},
  {"Breakout HD", "ArcadeDev", "1.1.0", "Jogos", "Power-ups, niveis", 42000, TFT_CYAN, false, false},
  {"Space Invaders", "RetroGames", "1.0.0", "Jogos", "Arcade autentico", 28000, TFT_YELLOW, false, false},
  {"Bussola 3D", "NavTools", "2.5.0", "Ferramentas", "AR, waypoints", 61000, TFT_BLUE, false, false},
  {"Nivel Bolha", "ToolBox", "1.0.0", "Ferramentas", "Calibracao, som", 22000, TFT_GREEN, false, false},
  {"Medidor Ruido", "AudioLab", "1.3.2", "Ferramentas", "dB, FFT, log", 48000, TFT_MAGENTA, false, true},
  {"Lanterna Pro", "LightCo", "2.0.0", "Ferramentas", "Strobe, SOS, cor", 19000, TFT_YELLOW, true, false}
};
static const int storeAppCount = 16;

static int storeCategory = 0;
static int storeSelected = 0;
static int storeScroll = 0;

const char* storeCategories[] = {"Todos", "Utilidades", "Produtividade", "Saude", "Jogos", "Ferramentas"};

void drawAppStore() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 10);
  gfx->print("Loja Apps");
  
  // Category tabs
  for (int i = 0; i < 6; i++) {
    int x = 5 + i * 65;
    if (i == storeCategory) {
      gfx->fillRoundRect(x, 40, 62, 28, 4, appearanceAccentColor());
      gfx->setTextColor(BLACK, appearanceAccentColor());
    } else {
      gfx->fillRoundRect(x, 40, 62, 28, 4, 0x1082);
      gfx->setTextColor(WHITE, 0x1082);
    }
    gfx->setTextSize(1);
    gfx->setCursor(x + 5, 46);
    gfx->print(storeCategories[i]);
  }
  
  // App list
  int visibleCount = 0;
  for (int i = storeScroll; i < storeAppCount && visibleCount < 6; i++) {
    if (storeCategory != 0) {
      bool match = false;
      if (storeCategory == 1 && strcmp(storeApps[i].category, "Utilidades") == 0) match = true;
      if (storeCategory == 2 && strcmp(storeApps[i].category, "Produtividade") == 0) match = true;
      if (storeCategory == 3 && strcmp(storeApps[i].category, "Saude") == 0) match = true;
      if (storeCategory == 4 && strcmp(storeApps[i].category, "Jogos") == 0) match = true;
      if (storeCategory == 5 && strcmp(storeApps[i].category, "Ferramentas") == 0) match = true;
      if (!match) continue;
    }
    
    int y = 80 + visibleCount * 55;
    bool selected = (i == storeSelected);
    
    if (selected) {
      gfx->fillRoundRect(10, y, 390, 50, 5, 0x2104);
    } else {
      gfx->fillRoundRect(10, y, 390, 50, 5, 0x1082);
    }
    
    // Icon
    gfx->fillCircle(30, y + 25, 18, storeApps[i].iconColor);
    
    // Info
    gfx->setTextColor(selected ? WHITE : LIGHTGREY, selected ? 0x2104 : 0x1082);
    gfx->setTextSize(1);
    gfx->setCursor(60, y + 5);
    gfx->print(storeApps[i].name);
    gfx->setCursor(60, y + 20);
    gfx->print(storeApps[i].developer);
    gfx->setCursor(60, y + 35);
    gfx->printf("v%s | %s | %dkB", storeApps[i].version, storeApps[i].category, storeApps[i].size / 1024);
    
    // Status badge
    if (storeApps[i].installed) {
      if (storeApps[i].updateAvailable) {
        gfx->fillRoundRect(320, y + 5, 70, 18, 3, ORANGE);
        gfx->setTextColor(BLACK, ORANGE);
        gfx->setCursor(325, y + 7);
        gfx->print("ATUALIZAR");
      } else {
        gfx->fillRoundRect(320, y + 5, 70, 18, 3, GREEN);
        gfx->setTextColor(BLACK, GREEN);
        gfx->setCursor(330, y + 7);
        gfx->print("INSTALADO");
      }
    } else {
      gfx->fillRoundRect(320, y + 5, 70, 18, 3, appearanceAccentColor());
      gfx->setTextColor(WHITE, appearanceAccentColor());
      gfx->setCursor(335, y + 7);
      gfx->print("INSTALAR");
    }
    
    visibleCount++;
  }
  
  // Scroll indicators
  if (storeScroll > 0) {
    gfx->fillTriangle(200, 70, 210, 75, 190, 75, WHITE);
  }
  if (storeScroll + 6 < storeAppCount) {
    gfx->fillTriangle(200, 410, 210, 405, 190, 405, WHITE);
  }
  
  // Detail view (when selected)
  if (storeSelected >= 0 && storeSelected < storeAppCount) {
    // Could show detail panel on right or bottom
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// INSTALLED APPS
// ============================================================================
struct InstalledApp {
  const char* name;
  const char* packageId;
  const char* version;
  uint32_t size;
  uint16_t iconColor;
  bool systemApp;
  bool running;
};

static InstalledApp installedApps[] = {
  {"Watch Face", "system.watchface", "1.0.0", 120000, TFT_BLUE, true, true},
  {"Menu", "system.menu", "1.0.0", 45000, TFT_GREEN, true, false},
  {"Control Center", "system.control", "1.0.0", 28000, TFT_CYAN, true, false},
  {"Configuracoes", "system.settings", "1.0.0", 67000, TFT_ORANGE, true, false},
  {"Calculadora Pro", "com.dev.calcpro", "2.1.0", 45000, TFT_BLUE, false, false},
  {"Lista Tarefas", "com.task.master", "2.3.1", 41000, TFT_MAGENTA, false, false},
  {"Snake Classic", "com.retro.snake", "1.0.0", 18000, TFT_GREEN, false, false},
  {"Lanterna Pro", "com.light.pro", "2.0.0", 19000, TFT_YELLOW, false, false}
};
static const int installedAppCount = 8;
static int installedSelected = 0;

void drawInstalledApps() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 10);
  gfx->print("Apps Instalados");
  
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 40);
  gfx->printf("%d apps (%d do sistema)", installedAppCount, 4);
  
  for (int i = 0; i < installedAppCount; i++) {
    int y = 65 + i * 45;
    bool selected = (i == installedSelected);
    
    if (selected) {
      gfx->fillRoundRect(10, y, 390, 40, 5, 0x2104);
    } else {
      gfx->fillRoundRect(10, y, 390, 40, 5, 0x1082);
    }
    
    // Icon
    gfx->fillCircle(30, y + 20, 15, installedApps[i].iconColor);
    if (installedApps[i].systemApp) {
      gfx->drawCircle(30, y + 20, 15, YELLOW);
    }
    
    // Info
    gfx->setTextColor(selected ? WHITE : LIGHTGREY, selected ? 0x2104 : 0x1082);
    gfx->setTextSize(1);
    gfx->setCursor(60, y + 5);
    gfx->print(installedApps[i].name);
    if (installedApps[i].systemApp) {
      gfx->setTextColor(YELLOW, selected ? 0x2104 : 0x1082);
      gfx->print(" [SISTEMA]");
    }
    gfx->setCursor(60, y + 22);
    gfx->printf("v%s | %dkB", installedApps[i].version, installedApps[i].size / 1024);
    
    // Running indicator
    if (installedApps[i].running) {
      gfx->fillCircle(370, y + 20, 6, GREEN);
    }
  }
  
  // Actions
  drawButton(20, 400, 120, 40, installedApps[installedSelected].systemApp ? "SISTEMA" : "DESINSTALAR", 
             installedApps[installedSelected].systemApp ? 0x1082 : RED, WHITE, 
             installedApps[installedSelected].systemApp ? DARKGREY : RED);
  drawButton(150, 400, 120, 40, "DETALHES", 0x1082, WHITE, appearanceAccentColor());
  drawButton(280, 400, 120, 40, "ATUALIZAR", 0x1082, WHITE, TFT_BLUE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// INSTALLED PACKAGE DETAILS
// ============================================================================
void drawInstalledPackage() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(80, 10);
  gfx->print("Detalhes App");
  
  // Using installedSelected from previous screen
  InstalledApp& app = installedApps[installedSelected];
  
  gfx->fillRoundRect(20, 50, 370, 100, 10, 0x1082);
  gfx->fillCircle(50, 100, 30, app.iconColor);
  
  gfx->setTextColor(WHITE, 0x1082);
  gfx->setTextSize(2);
  gfx->setCursor(100, 55);
  gfx->print(app.name);
  gfx->setTextSize(1);
  gfx->setCursor(100, 85);
  gfx->printf("ID: %s", app.packageId);
  gfx->setCursor(100, 100);
  gfx->printf("Versao: %s | Tamanho: %dkB", app.version, app.size / 1024);
  gfx->setCursor(100, 115);
  gfx->printf("%s", app.systemApp ? "App de Sistema" : "App de Usuario");
  
  // Permissions
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(20, 170);
  gfx->print("Permissoes:");
  
  const char* perms[] = {"Bluetooth", "Armazenamento", "Sensores", "Vibracao", "Display"};
  for (int i = 0; i < 5; i++) {
    int y = 195 + i * 22;
    gfx->fillRoundRect(30, y, 350, 20, 3, app.systemApp ? 0x2104 : 0x1082);
    gfx->setTextColor(WHITE, app.systemApp ? 0x2104 : 0x1082);
    gfx->setCursor(40, y + 4);
    gfx->print(perms[i]);
    gfx->setCursor(320, y + 4);
    gfx->print(random(2) ? "CONCEDIDO" : "NEGADO");
  }
  
  // Actions
  if (!app.systemApp) {
    drawButton(30, 330, 170, 50, "DESINSTALAR", RED, WHITE, RED);
    drawButton(210, 330, 170, 50, "FORCAR PARADA", ORANGE, WHITE, ORANGE);
  } else {
    drawButton(30, 330, 170, 50, "LIMPAR CACHE", 0x1082, WHITE, appearanceAccentColor());
    drawButton(210, 330, 170, 50, "DADOS APP", 0x1082, WHITE, appearanceAccentColor());
  }
  
  drawButton(30, 390, 350, 40, "VER LOGS", 0x1082, WHITE, TFT_CYAN);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// WALLPAPERS
// ============================================================================
static int wallpaperSelected = 0;
static int wallpaperCategory = 0;

const char* wallpaperCategories[] = {"Relogio", "Abstrato", "Natureza", "Geometrico", "Minimalista", "Custom"};
const char* wallpaperNames[][6] = {
  {"Analogico Clássico", "Digital Neon", "Hibrido", "Binario", "Minimal", "Esportivo"},
  {"Ondas", "Particulas", "Gradiente", "Neon Grid", "Fluxo", "Aurora"},
  {"Montanhas", "Oceano", "Floresta", "Ceu Estrelado", "Por do Sol", "Nuvens"},
  {"Hexagonos", "Triangulos", "Cubos 3D", "Fractal", "Mosaico", "Low Poly"},
  {"Solido", "Linha Unica", "Ponto Central", "Texto", "Silhueta", "Espaco Negativo"},
  {"Foto 1", "Foto 2", "Foto 3", "Foto 4", "Foto 5", "Foto 6"}
};

void drawWallpapers() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 10);
  gfx->print("Papeis de Parede");
  
  // Categories
  for (int i = 0; i < 6; i++) {
    int x = 5 + i * 65;
    if (i == wallpaperCategory) {
      gfx->fillRoundRect(x, 40, 62, 28, 4, appearanceAccentColor());
      gfx->setTextColor(BLACK, appearanceAccentColor());
    } else {
      gfx->fillRoundRect(x, 40, 62, 28, 4, 0x1082);
      gfx->setTextColor(WHITE, 0x1082);
    }
    gfx->setTextSize(1);
    gfx->setCursor(x + 5, 46);
    gfx->print(wallpaperCategories[i]);
  }
  
  // Wallpaper grid
  for (int row = 0; row < 3; row++) {
    for (int col = 0; col < 2; col++) {
      int idx = row * 2 + col;
      if (idx >= 6) continue;
      
      int x = 20 + col * 195;
      int y = 80 + row * 120;
      bool selected = (idx == wallpaperSelected && wallpaperCategory == 0);
      
      // Preview
      gfx->fillRoundRect(x, y, 185, 110, 10, 0x1082);
      
      // Draw preview pattern
      if (wallpaperCategory == 0) { // Clock faces
        int cx = x + 92, cy = y + 55;
        gfx->drawCircle(cx, cy, 40, appearanceAccentColor());
        if (idx == 0) { // Analog
          gfx->drawLine(cx, cy, cx, cy - 30, WHITE);
          gfx->drawLine(cx, cy, cx + 25, cy, WHITE);
        } else if (idx == 1) { // Digital
          gfx->setTextColor(TFT_GREEN, 0x1082);
          gfx->setTextSize(1);
          gfx->setCursor(cx - 30, cy - 5);
          gfx->print("12:34");
        }
      } else if (wallpaperCategory == 1) { // Abstract
        for (int i = 0; i < 5; i++) {
          gfx->fillRect(x + 10 + i * 35, y + 80 - random(50), 20, random(50), appearanceAccentColor());
        }
      } else if (wallpaperCategory == 2) { // Nature
        gfx->fillRect(x + 10, y + 70, 165, 30, TFT_GREEN);
        gfx->fillTriangle(x + 92, y + 20, x + 30, y + 70, x + 155, y + 70, 0x7C00);
      } else if (wallpaperCategory == 3) { // Geometric
        for (int i = 0; i < 3; i++) {
          gfx->drawRect(x + 30 + i * 40, y + 30 + i * 15, 50 - i * 10, 50 - i * 10, appearanceAccentColor());
        }
      } else if (wallpaperCategory == 4) { // Minimal
        gfx->drawLine(x + 92, y + 20, x + 92, y + 90, appearanceAccentColor());
        gfx->fillCircle(x + 92, y + 55, 10, appearanceAccentColor());
      } else { // Custom
        gfx->setTextColor(LIGHTGREY, 0x1082);
        gfx->setTextSize(1);
        gfx->setCursor(x + 40, y + 50);
        gfx->print("Imagem custom");
      }
      
      // Selection border
      if (selected) {
        gfx->drawRoundRect(x - 2, y - 2, 189, 114, 12, appearanceAccentColor());
        gfx->drawRoundRect(x - 3, y - 3, 191, 116, 13, appearanceAccentColor());
      }
      
      // Name
      gfx->setTextColor(WHITE, BLACK);
      gfx->setTextSize(1);
      gfx->setCursor(x + 5, y + 115);
      gfx->print(wallpaperNames[wallpaperCategory][idx]);
    }
  }
  
  // Apply button
  drawButton(80, 400, 250, 40, "APLICAR COMO WATCHFACE", 0x2104, WHITE, GREEN);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens