#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include "../core.h"

// ============================================================================
// SENSOR MANAGER - Unified sensor handling
// ============================================================================

// Sensor update intervals
#define IMU_UPDATE_INTERVAL_MS      20   // 50Hz
#define HEART_RATE_INTERVAL_MS      100  // 10Hz
#define GPS_UPDATE_INTERVAL_MS      1000 // 1Hz
#define BATTERY_UPDATE_INTERVAL_MS  30000 // 30s
#define STEP_DETECT_INTERVAL_MS     50   // 20Hz

// Step detection
struct StepDetector {
  float lastAccelMagnitude = 0;
  uint32_t lastStepTime = 0;
  uint16_t stepThreshold = 1500; // mG
  uint32_t minStepInterval = 300; // ms
  
  bool detectStep(float ax, float ay, float az) {
    float magnitude = sqrt(ax*ax + ay*ay + az*az);
    float delta = magnitude - lastAccelMagnitude;
    lastAccelMagnitude = magnitude;
    
    uint32_t now = millis();
    if (delta > stepThreshold && (now - lastStepTime) > minStepInterval) {
      lastStepTime = now;
      return true;
    }
    return false;
  }
  
  void reset() {
    lastAccelMagnitude = 0;
    lastStepTime = 0;
  }
};

StepDetector stepDetector;

// GPS data
struct GPSData {
  bool fix = false;
  double latitude = 0, longitude = 0;
  float speed = 0; // km/h
  float altitude = 0;
  uint8_t satellites = 0;
  float hdop = 0;
  uint32_t lastUpdate = 0;
};

GPSData gpsData;

// Heart rate / SpO2 data
struct HealthData {
  int heartRate = 0;
  int spo2 = 0;
  bool fingerPresent = false;
  uint32_t lastUpdate = 0;
  String status = "Aguardando...";
};

HealthData healthData;

// IMU data
struct IMUData {
  float ax = 0, ay = 0, az = 0; // m/s²
  float gx = 0, gy = 0, gz = 0; // dps
  float temperature = 0;
  uint32_t lastUpdate = 0;
};

IMUData imuData;

// Battery data
struct BatteryData {
  uint8_t level = 100;
  bool charging = false;
  float voltage = 0; // V
  float current = 0; // A (positive = charging)
  float temperature = 0; // °C
  uint32_t lastUpdate = 0;
};

BatteryData batteryData;

// ============================================================================
// SENSOR MANAGER FUNCTIONS
// ============================================================================

// Initialize all sensors
bool initSensorManager();

// Update all sensors (called from main loop)
void updateSensors();

// Individual sensor updates
void updateIMU();
void updateHeartRate();
void updateGPS();
void updateBattery();
void updateStepCounter();

// Getters
const IMUData& getIMUData();
const GPSData& getGPSData();
const HealthData& getHealthData();
const BatteryData& getBatteryData();

// Sensor calibration
void calibrateIMU();
void calibrateHeartRate();

// Sleep/wake sensors
void sleepSensors();
void wakeSensors();

#endif // SENSOR_MANAGER_H