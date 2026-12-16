// Sensor screens implementation
#include "screen_manager.h"
#include "../core.h"
#include "../utils/system_utils.h"
#include "../sensors/sensor_manager.h"

namespace Screens {

// ============================================================================
// HEART RATE / SPO2
// ============================================================================
void drawHeartRateSpO2() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_RED, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(100, 20);
  gfx->print("Cardio & SpO2");
  
  // Heart rate
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(4);
  gfx->setCursor(50, 80);
  gfx->print("BPM: ");
  if (healthData.fingerPresent && healthData.heartRate > 0) {
    gfx->setTextColor(TFT_RED, BLACK);
    gfx->print(healthData.heartRate);
  } else {
    gfx->setTextColor(DARKGREY, BLACK);
    gfx->print("--");
  }
  
  // Heart icon animation
  static bool beat = false;
  if (healthData.fingerPresent && millis() % 1000 < 200) beat = !beat;
  if (beat) {
    gfx->fillCircle(360, 100, 15, TFT_RED);
  } else {
    gfx->drawCircle(360, 100, 15, TFT_RED);
  }
  
  // SpO2
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(4);
  gfx->setCursor(50, 180);
  gfx->print("SpO2: ");
  if (healthData.fingerPresent && healthData.spo2 > 0) {
    gfx->setTextColor(TFT_CYAN, BLACK);
    gfx->print(healthData.spo2);
    gfx->print("%");
  } else {
    gfx->setTextColor(DARKGREY, BLACK);
    gfx->print("--%");
  }
  
  // Status
  gfx->setTextColor(YELLOW, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(50, 260);
  gfx->print(healthData.status);
  
  // Finger detection guide
  if (!healthData.fingerPresent) {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(80, 300);
    gfx->print("Coloque o dedo no sensor");
    gfx->setCursor(80, 320);
    gfx->print("verde na parte traseira");
  }
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// STEP COUNTER
// ============================================================================
void drawStepCounter() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_GREEN, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 20);
  gfx->print("Contador Passos");
  
  // Large step count
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(6);
  String stepsStr = formatNumber(dailyStepCount);
  int16_t tw = stepsStr.length() * 36;
  gfx->setCursor((LCD_WIDTH - tw) / 2, 100);
  gfx->print(stepsStr);
  
  gfx->setTextSize(1);
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor((LCD_WIDTH - 100) / 2, 180);
  gfx->print("passos hoje");
  
  // Progress to goal (10000)
  float progress = (float)dailyStepCount / 10000.0f;
  if (progress > 1.0f) progress = 1.0f;
  
  gfx->drawRoundRect(30, 220, 350, 20, 10, DARKGREY);
  gfx->fillRoundRect(32, 222, 346 * progress, 16, 8, TFT_GREEN);
  
  gfx->setTextSize(1);
  gfx->setCursor(30, 250);
  gfx->print("Meta: 10.000 passos (");
  gfx->print((int)(progress * 100));
  gfx->print("%)");
  
  // Distance estimate
  float km = dailyStepCount * 0.00075; // ~75cm per step
  gfx->setCursor(30, 280);
  gfx->print("Distancia estimada: ");
  gfx->print(km, 2);
  gfx->print(" km");
  
  // Calories
  float cal = dailyStepCount * 0.04; // ~0.04 kcal per step
  gfx->setCursor(30, 310);
  gfx->print("Calorias: ~");
  gfx->print((int)cal);
  gfx->print(" kcal");
  
  // Quick actions
  drawButton(30, 350, 175, 60, "Iniciar Treino", 0x2104, WHITE, TFT_GREEN);
  drawButton(215, 350, 175, 60, "Monitor Sono", 0x1082, WHITE, TFT_BLUE);
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// GPS TRACKER
// ============================================================================
void drawGpsTracker() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 20);
  gfx->print("Rastreador GPS");
  
  // Fix status
  gfx->setTextColor(gpsData.fix ? GREEN : ORANGE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 70);
  gfx->print(gpsData.fix ? "FIX VALIDO" : "Buscando satelites...");
  
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(280, 70);
  gfx->print("Sats: ");
  gfx->print(gpsData.satellites);
  
  if (gpsData.fix) {
    // Coordinates
    gfx->setTextSize(1);
    gfx->setCursor(30, 120);
    gfx->print("Lat: ");
    gfx->print(gpsData.latitude, 6);
    
    gfx->setCursor(30, 155);
    gfx->print("Lon: ");
    gfx->print(gpsData.longitude, 6);
    
    gfx->setCursor(30, 190);
    gfx->print("Vel: ");
    gfx->print(gpsData.speed, 1);
    gfx->print(" km/h");
    
    gfx->setCursor(30, 225);
    gfx->print("Alt: ");
    gfx->print(gpsData.altitude, 1);
    gfx->print(" m");
    
    gfx->setCursor(30, 260);
    gfx->print("HDOP: ");
    gfx->print(gpsData.hdop, 1);
  } else {
    gfx->setTextColor(LIGHTGREY, BLACK);
    gfx->setCursor(30, 150);
    gfx->print("Aguardando fix GPS...");
    gfx->setCursor(30, 180);
    gfx->print("Certifique-se de estar ao ar livre");
    gfx->setCursor(30, 210);
    gfx->print("Satelites visiveis: ");
    gfx->print(gpsData.satellites);
  }
  
  // Sky view (simplified)
  gfx->drawCircle(320, 300, 80, DARKGREY);
  // Would draw satellite positions here
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// GPS VIEWER
// ============================================================================
void drawGpsViewer() {
  drawGpsTracker(); // Same as tracker
}

// ============================================================================
// REAL COMPASS
// ============================================================================
void drawRealCompass() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(140, 30);
  gfx->print("Bussola");
  
  // Compass circle
  int16_t cx = LCD_WIDTH / 2;
  int16_t cy = 220;
  int16_t r = 100;
  
  gfx->drawCircle(cx, cy, r, WHITE);
  gfx->drawCircle(cx, cy, r - 5, DARKGREY);
  
  // Cardinal directions
  static const char* dirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  for (int i = 0; i < 8; i++) {
    float angle = (i * 45 - 90) * DEG_TO_RAD;
    int16_t x = cx + cos(angle) * (r - 20);
    int16_t y = cy + sin(angle) * (r - 20);
    gfx->setTextColor(i == 0 ? TFT_RED : WHITE, BLACK);
    gfx->setTextSize(1);
    int16_t tw = strlen(dirs[i]) * 6;
    gfx->setCursor(x - tw / 2, y - 4);
    gfx->print(dirs[i]);
  }
  
  // Heading from IMU
  float heading = 0;
  if (airMouseSensorReady && imu) {
    // Calculate heading from magnetometer (if available) or gyro integration
    // For now use a placeholder
    heading = fmod(millis() / 100.0, 360.0);
  }
  
  // Needle
  float needleAngle = (heading - 90) * DEG_TO_RAD;
  int16_t nx = cx + cos(needleAngle) * (r - 15);
  int16_t ny = cy + sin(needleAngle) * (r - 15);
  gfx->drawLine(cx, cy, nx, ny, TFT_RED);
  gfx->drawLine(cx, cy, cx - cos(needleAngle) * 20, cy - sin(needleAngle) * 20, WHITE);
  
  // Center
  gfx->fillCircle(cx, cy, 6, WHITE);
  gfx->fillCircle(cx, cy, 3, TFT_RED);
  
  // Digital heading
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(cx - 40, cy + r + 30);
  gfx->print((int)heading);
  gfx->print((char)247); // degree symbol
  
  // Calibration status
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 400);
  gfx->print("Calibracao: ");
  gfx->print(airMouseSensorReady ? "OK" : "Necessaria");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// AIR MOUSE
// ============================================================================
void drawAirMouse() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(130, 20);
  gfx->print("Air Mouse");
  
  // Status
  gfx->setTextColor(airMouseClientConnected ? GREEN : ORANGE, BLACK);
  gfx->setTextSize(1);
  gfx->setCursor(30, 60);
  gfx->print("Bluetooth: ");
  gfx->print(airMouseClientConnected ? "Conectado" : "Aguardando pareamento");
  
  gfx->setCursor(30, 85);
  gfx->print("Sensor IMU: ");
  gfx->print(airMouseSensorReady ? "Pronto" : "Indisponivel");
  
  // Toggle
  drawButton(60, 120, 290, 70, 
             airMouseEnabled ? "PAUSAR" : "INICIAR",
             airMouseEnabled ? RED : 0x1082, WHITE, 
             airMouseEnabled ? RED : GREEN);
  
  // Sensitivity
  gfx->setTextColor(WHITE, BLACK);
  gfx->setCursor(30, 215);
  gfx->print("Sensibilidade: ");
  gfx->print(airMouseSensitivity, 1);
  
  drawButton(30, 235, 80, 45, "-", 0x1082, WHITE, appearanceAccentColor());
  drawButton(300, 235, 80, 45, "+", 0x1082, WHITE, appearanceAccentColor());
  
  // Mouse buttons
  drawButton(20, 300, 175, 60, "CLIQUE ESQ.", 0x1082, WHITE, GREEN);
  drawButton(215, 300, 175, 60, "CLIQUE DIR.", 0x1082, WHITE, ORANGE);
  
  // Scroll
  drawButton(20, 375, 175, 50, "SCROLL UP", 0x1082, WHITE, appearanceAccentColor());
  drawButton(215, 375, 175, 50, "SCROLL DOWN", 0x1082, WHITE, appearanceAccentColor());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// I2C SCANNER
// ============================================================================
void drawI2CScanner() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(appearanceAccentColor(), BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(120, 20);
  gfx->print("Scanner I2C");
  
  // Found devices
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(1);
  
  if (i2cAddressCount > 0) {
    gfx->setCursor(30, 70);
    gfx->print("Dispositivos encontrados: ");
    gfx->print(i2cAddressCount);
    
    for (int i = 0; i < i2cAddressCount; i++) {
      int16_t x = 50 + (i % 4) * 85;
      int16_t y = 110 + (i / 4) * 40;
      
      gfx->fillRoundRect(x, y, 75, 32, 8, 0x1082);
      gfx->drawRoundRect(x, y, 75, 32, 8, appearanceAccentColor());
      gfx->setCursor(x + 10, y + 10);
      gfx->printf("0x%02X", i2cAddresses[i]);
      
      // Known device names
      const char* name = "";
      switch (i2cAddresses[i]) {
        case 0x34: name = "AXP2101"; break;
        case 0x38: name = "FT3168"; break;
        case 0x51: name = "PCF85063"; break;
        case 0x6B: name = "QMI8658"; break;
        case 0x57: name = "MAX30102"; break;
        case 0x10: name = "ES8311"; break;
      }
      
      if (strlen(name) > 0) {
        gfx->setCursor(x + 10, y + 35);
        gfx->setTextColor(LIGHTGREY, BLACK);
        gfx->print(name);
      }
    }
  } else {
    gfx->setCursor(80, 180);
    gfx->print("Nenhum dispositivo I2C encontrado");
  }
  
  // Rescan button
  drawButton(100, 380, 210, 50, "REESCANEAR", 0x1082, WHITE, appearanceAccentColor());
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

// ============================================================================
// RPM TACHOMETER
// ============================================================================
void drawRpmTachometer() {
  gfx->fillScreen(BLACK);
  
  gfx->setTextColor(TFT_ORANGE, BLACK);
  gfx->setTextSize(2);
  gfx->setCursor(110, 20);
  gfx->print("Tacometro IMU");
  
  // RPM display (from vibration analysis)
  static float rpm = 0;
  static uint32_t lastUpdate = 0;
  
  if (millis() - lastUpdate > 500 && airMouseSensorReady && imu) {
    // Analyze vibration frequency from accelerometer
    float ax, ay, az;
    imu->readAccel(ax, ay, az);
    float magnitude = sqrt(ax*ax + ay*ay + az*az);
    
    // Simple peak detection for RPM estimation
    static float lastMag = 0;
    static int peakCount = 0;
    static uint32_t peakStart = 0;
    
    if (magnitude > lastMag && magnitude > 1.2) {
      if (peakStart == 0) peakStart = millis();
      peakCount++;
    }
    lastMag = magnitude;
    
    if (millis() - peakStart > 1000) {
      rpm = peakCount * 60.0;
      peakCount = 0;
      peakStart = 0;
    }
    
    lastUpdate = millis();
  }
  
  // Large RPM display
  gfx->setTextColor(WHITE, BLACK);
  gfx->setTextSize(5);
  gfx->setCursor(100, 120);
  gfx->print((int)rpm);
  gfx->setTextSize(2);
  gfx->print(" RPM");
  
  // Gauge
  int16_t cx = LCD_WIDTH / 2, cy = 280, r = 80;
  gfx->drawCircle(cx, cy, r, DARKGREY);
  
  // Needle
  float needleAngle = (rpm / 3000.0 * 270 - 135) * DEG_TO_RAD; // 0-3000 RPM
  if (needleAngle < -135 * DEG_TO_RAD) needleAngle = -135 * DEG_TO_RAD;
  if (needleAngle > 135 * DEG_TO_RAD) needleAngle = 135 * DEG_TO_RAD;
  
  int16_t nx = cx + cos(needleAngle) * (r - 10);
  int16_t ny = cy + sin(needleAngle) * (r - 10);
  gfx->drawLine(cx, cy, nx, ny, TFT_ORANGE);
  
  // Scale
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setTextSize(1);
  for (int i = 0; i <= 6; i++) {
    float a = (i * 45 - 135) * DEG_TO_RAD;
    int16_t x1 = cx + cos(a) * (r + 5);
    int16_t y1 = cy + sin(a) * (r + 5);
    int16_t x2 = cx + cos(a) * (r + 15);
    int16_t y2 = cy + sin(a) * (r + 15);
    gfx->drawLine(x1, y1, x2, y2, LIGHTGREY);
    
    int16_t xl = cx + cos(a) * (r + 22);
    int16_t yl = cy + sin(a) * (r + 22);
    gfx->setCursor(xl - 10, yl - 4);
    gfx->print(i * 500);
  }
  
  // Instructions
  gfx->setTextColor(LIGHTGREY, BLACK);
  gfx->setCursor(30, 400);
  gfx->print("Segure o relogio perto de motor/vibracao");
  
  // Back
  drawButton(20, 430, 120, 50, "Voltar", 0x1082, WHITE, appearanceAccentColor());
}

} // namespace Screens