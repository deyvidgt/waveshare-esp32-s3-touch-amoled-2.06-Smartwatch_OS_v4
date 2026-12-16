// Health screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"
#include "../sensors/sensor_manager.h"

namespace Screens {

// ============================================================================
// SLEEP MONITOR
// ============================================================================
struct SleepSession {
  uint32_t startTime;
  uint32_t endTime;
  uint16_t deepMinutes;
  uint16_t lightMinutes;
  uint16_t remMinutes;
  uint16_t awakeMinutes;
  uint8_t score;
  uint16_t avgHR;
  uint8_t avgSpO2;
};

static SleepSession lastSleep = {0};
static SleepSession sleepHistory[7] = {0};
static int sleepHistoryDays = 0;
static bool sleepTracking = false;
static uint32_t sleepStartTime = 0;

void drawSleepMonitor() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_BLUE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(90, 10);
  gfx->print("Monitor Sono");
  
  if (lastSleep.endTime > 0) {
    // Last night summary
    uint32_t totalMin = lastSleep.deepMinutes + lastSleep.lightMinutes + 
                       lastSleep.remMinutes + lastSleep.awakeMinutes;
    
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 50);
    gfx->printf("Ultima noite: %dh%02dm total", totalMin / 60, totalMin % 60);
    
    // Score
    gfx->setTextColor(lastSleep.score >= 80 ? GREEN : (lastSleep.score >= 60 ? YELLOW : RED), BLACK);
    gfx->setTextSize(3);
    gfx->setCursor(300, 45);
    gfx->print(lastSleep.score);
    gfx->setTextSize(1);
    gfx->setCursor(320, 70);
    gfx->print("/100");
    
    // Stages bars
    struct { const char* name; uint16_t min; uint16_t color; } stages[] = {
      {"Profundo", lastSleep.deepMinutes, 0x001F},
      {"Leve", lastSleep.lightMinutes, 0x07E0},
      {"REM", lastSleep.remMinutes, TFT_MAGENTA},
      {"Acordado", lastSleep.awakeMinutes, RED}
    };
    
    for (int i = 0; i < 4; i++) {
      int y = 90 + i * 35;
      int w = totalMin > 0 ? stages[i].min * 350 / totalMin : 0;
      
      gfx->setTextColor(WHITE, BLACK);
      gfx->setCursor(20, y);
      gfx->print(stages[i].name);
      gfx->setCursor(100, y);
      gfx->printf("%dm", stages[i].min);
      
      gfx->fillRect(160, y + 2, 350, 18, DARKGREY);
      gfx->fillRect(160, y + 2, w, 18, stages[i].color);
      
      gfx->setTextColor(stages[i].color, BLACK);
      gfx->setCursor(160 + w + 5, y);
      gfx->printf("%.0f%%", totalMin > 0 ? 100.0 * stages[i].min / totalMin : 0);
    }
    
    // HR/SpO2
    gfx->setTextColor(WHITE, BLACK);
    gfx->setCursor(20, 240);
    gfx->printf("FC media: %d bpm | SpO2 media: %d%%", lastSleep.avgHR, lastSleep.avgSpO2);
    
    // Weekly chart
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(20, 270);
    gfx->print("Ultimos 7 dias:");
    
    for (int i = 0; i < 7; i++) {
      if (sleepHistory[i].endTime == 0) continue;
      
      int x = 30 + i * 55;
      int total = sleepHistory[i].deepMinutes + sleepHistory[i].lightMinutes + 
                  sleepHistory[i].remMinutes + sleepHistory[i].awakeMinutes;
      int h = total > 0 ? total * 80 / 480 : 0; // Max 8h
      int y = 380 - h;
      
      gfx->fillRect(x, y, 40, h, sleepHistory[i].score >= 80 ? GREEN : 
                   (sleepHistory[i].score >= 60 ? YELLOW : RED));
      
      gfx->setTextColor(WHITE, BLACK);
      gfx->setCursor(x + 5, 385);
      const char* days[] = {"D", "S", "T", "Q", "Q", "S", "S"};
      gfx->print(days[i]);
      
      gfx->setCursor(x + 2, y - 15);
      gfx->setTextSize(1);
      gfx->printf("%dh", total / 60);
    }
    
  } else if (sleepTracking) {
    // Currently tracking
    gfx->setTextColor(TFT_BLUE, BLACK);
    gfx->setTextSize(3);
    gfx->setCursor(100, 150);
    gfx->print("RASTREANDO");
    
    uint32_t elapsed = (millis() - sleepStartTime) / 1000;
    gfx->setTextSize(2);
    gfx->setCursor(140, 200);
    gfx->printf("%02d:%02d:%02d", elapsed / 3600, (elapsed % 3600) / 60, elapsed % 60);
    
    drawButton(100, 280, 210, 60, "PARAR", RED, WHITE, RED);
  } else {
    // Not tracking
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(40, 200);
    gfx->print("Use o sensor de movimento (QMI8658)");
    gfx->setCursor(40, 230);
    gfx->print("para detectar ciclos de sono automaticamente");
    gfx->setCursor(40, 260);
    gfx->print("Coloque o relogio no pulso ao dormir");
    
    drawButton(100, 320, 210, 60, "INICIAR SONO", 0x2104, WHITE, TFT_BLUE);
  }
  
  // Nap button
  drawButton(30, 400, 120, 40, "COCHILO", 0x1082, WHITE, TFT_CYAN);
  drawButton(160, 400, 120, 40, "HISTORICO", 0x1082, WHITE, appearanceAccentColor());
  drawButton(290, 400, 120, 40, "EXPORTAR", 0x1082, WHITE, TFT_GREEN);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// WORKOUT
// ============================================================================
#define MAX_WORKOUTS 10
struct WorkoutType {
  const char* name;
  const char* icon;
  uint16_t color;
  uint16_t metValue; // MET * 10
};

static WorkoutType workoutTypes[] = {
  {"Corrida", "🏃", TFT_RED, 80},
  {"Caminhada", "🚶", TFT_GREEN, 35},
  {"Ciclismo", "🚴", TFT_BLUE, 60},
  {"Natacao", "🏊", TFT_CYAN, 70},
  {"Musculacao", "💪", TFT_ORANGE, 50},
  {"Yoga", "🧘", TFT_MAGENTA, 25},
  {"HIIT", "⚡", RED, 90},
  {"Elíptico", "🏃", TFT_BLUE, 55},
  {"Remo", "🚣", TFT_GREEN, 70},
  {"Outros", "...", DARKGREY, 40}
};

static int workoutSelected = 0;
static bool workoutActive = false;
static uint32_t workoutStartTime = 0;
static uint32_t workoutPausedTime = 0;
static uint32_t workoutTotalPaused = 0;
static float workoutCalories = 0;
static float workoutDistance = 0;
static uint16_t workoutAvgHR = 0;
static uint16_t workoutMaxHR = 0;
static bool workoutGPS = false;

void drawWorkout() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_ORANGE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 10);
  gfx->print("Treino");
  
  if (!workoutActive) {
    // Selection screen
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 50);
    gfx->print("Selecione o tipo:");
    
    for (int i = 0; i < 10; i++) {
      int row = i / 2;
      int col = i % 2;
      int x = 20 + col * 195;
      int y = 75 + row * 65;
      bool sel = (i == workoutSelected);
      
      if (sel) {
        gfx->fillRoundRect(x, y, 185, 60, 10, 0x2104);
      } else {
        gfx->fillRoundRect(x, y, 185, 60, 10, 0x1082);
      }
      
      gfx->setTextColor(sel ? WHITE : LIGHTGREY, sel ? 0x2104 : 0x1082);
      gfx->setTextSize(2);
      gfx->setCursor(x + 15, y + 10);
      gfx->print(workoutTypes[i].icon);
      gfx->setCursor(x + 55, y + 12);
      gfx->print(workoutTypes[i].name);
    }
    
    // GPS toggle
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(20, 390);
    gfx->printf("GPS: %s (distancia/pace)", workoutGPS ? "ON" : "OFF");
    
    drawButton(100, 400, 210, 50, "INICIAR", 0x2104, WHITE, GREEN);
    
  } else {
    // Active workout
    uint32_t elapsed = (millis() - workoutStartTime - workoutTotalPaused) / 1000;
    
    // Big timer
    gfx->setTextColor(WHITE, BLACK);
    gfx->setTextSize(4);
    gfx->setCursor(80, 50);
    gfx->printf("%02d:%02d:%02d", elapsed / 3600, (elapsed % 3600) / 60, elapsed % 60);
    
    // Type
    gfx->setTextColor(workoutTypes[workoutSelected].color, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(150, 110);
    gfx->printf("%s %s", workoutTypes[workoutSelected].icon, workoutTypes[workoutSelected].name);
    
    // Metrics row
    int y = 140;
    gfx->setTextColor(TFT_RED, BLACK);
    gfx->setTextSize(2);
    gfx->setCursor(30, y);
    gfx->print("FC: ");
    gfx->setTextColor(WHITE, BLACK);
    gfx->print(workoutAvgHR > 0 ? workoutAvgHR : heartRate);
    gfx->print(" bpm");
    
    gfx->setTextColor(TFT_CYAN, BLACK);
    gfx->setCursor(220, y);
    gfx->print("Kcal: ");
    gfx->setTextColor(WHITE, BLACK);
    gfx->printf("%.0f", workoutCalories);
    
    y += 35;
    if (workoutGPS) {
      gfx->setTextColor(TFT_GREEN, BLACK);
      gfx->setCursor(30, y);
      gfx->print("Dist: ");
      gfx->setTextColor(WHITE, BLACK);
      gfx->printf("%.2f km", workoutDistance);
      
      gfx->setTextColor(TFT_YELLOW, BLACK);
      gfx->setCursor(220, y);
      gfx->print("Pace: ");
      gfx->setTextColor(WHITE, BLACK);
      if (workoutDistance > 0 && elapsed > 0) {
        float pace = elapsed / 60.0 / workoutDistance; // min/km
        gfx->printf("%.1f min/km", pace);
      } else {
        gfx->print("--:--");
      }
    } else {
      gfx->setTextColor(TFT_ORANGE, BLACK);
      gfx->setCursor(30, y);
      gfx->print("Passos: ");
      gfx->setTextColor(WHITE, BLACK);
      gfx->print(stepCount);
    }
    
    // HR zones bar
    y += 40;
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(30, y);
    gfx->print("Zonas FC:");
    y += 20;
    
    const char* zones[] = {"Aquec", "Queima", "Aerob", "Limiar", "Max"};
    uint16_t zoneColors[] = {TFT_BLUE, TFT_GREEN, TFT_YELLOW, TFT_ORANGE, RED};
    int zonePerc[] = {20, 30, 30, 15, 5}; // Simulated distribution
    
    int x = 30;
    for (int i = 0; i < 5; i++) {
      int w = zonePerc[i] * 350 / 100;
      gfx->fillRect(x, y, w, 15, zoneColors[i]);
      x += w;
    }
    
    // Controls
    drawButton(30, 350, 110, 60, "PAUSAR", 0x1082, WHITE, ORANGE);
    drawButton(150, 350, 110, 60, "VOLTA", 0x1082, WHITE, TFT_CYAN);
    drawButton(270, 350, 110, 60, "FIM", RED, WHITE, RED);
    
    // Simulate HR updates
    static uint32_t lastHRUpdate = 0;
    if (millis() - lastHRUpdate > 5000) {
      workoutAvgHR = heartRate;
      workoutMaxHR = max(workoutMaxHR, (uint16_t)heartRate);
      
      // Calories estimation
      float met = workoutTypes[workoutSelected].metValue / 10.0f;
      float weight = 70; // kg - should come from profile
      workoutCalories += met * weight * (5.0f / 3600.0f); // per 5 seconds
      
      // Distance estimation (if GPS off, use steps)
      if (!workoutGPS) {
        workoutDistance = stepCount * 0.00075f; // approx
      }
      
      lastHRUpdate = millis();
    }
  }
  
  // Back (only when not active, or small in corner)
  if (!workoutActive) {
    drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
  } else {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setTextSize(1);
    gfx->setCursor(350, 5);
    gfx->print("X");
  }
}

} // namespace Screens