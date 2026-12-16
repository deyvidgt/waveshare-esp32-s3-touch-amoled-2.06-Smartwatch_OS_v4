#include "sensor_manager.h"
#include "../core.h"

// ============================================================================
// SENSOR MANAGER IMPLEMENTATION
// ============================================================================

static uint32_t lastIMUUpdate = 0;
static uint32_t lastHRUpdate = 0;
static uint32_t lastGPSUpdate = 0;
static uint32_t lastBatteryUpdate = 0;
static uint32_t lastStepUpdate = 0;

bool initSensorManager() {
  Serial.println("[SENSORS] Initializing...");
  
  // IMU QMI8658
  if (imu && imu->begin()) {
    imu->enableAccel();
    imu->enableGyro();
    imu->setAccelRange(4);   // ±4g
    imu->setGyroRange(500);  // ±500 dps
    imu->setAccelODR(100);   // 100Hz
    imu->setGyroODR(100);    // 100Hz
    airMouseSensorReady = true;
    Serial.println("[SENSORS] QMI8658 OK");
  } else {
    airMouseSensorReady = false;
    Serial.println("[SENSORS] QMI8658 FAILED");
  }
  
  // RTC PCF85063
  if (rtc && rtc->begin()) {
    Serial.println("[SENSORS] PCF85063 OK");
  } else {
    Serial.println("[SENSORS] PCF85063 FAILED");
  }
  
  // MAX30102 (Heart Rate / SpO2)
  // Initialize via I2C directly since SensorLib may not have it
  max30102Ready = initMAX30102();
  
  // GPS
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  gpsServiceStarted = true;
  Serial.println("[SENSORS] GPS UART ready");
  
  // Battery (via PMIC)
  updateBattery();
  
  return true;
}

void updateSensors() {
  uint32_t now = millis();
  
  if (now - lastIMUUpdate >= IMU_UPDATE_INTERVAL_MS) {
    updateIMU();
    lastIMUUpdate = now;
  }
  
  if (now - lastHRUpdate >= HEART_RATE_INTERVAL_MS) {
    updateHeartRate();
    lastHRUpdate = now;
  }
  
  if (now - lastGPSUpdate >= GPS_UPDATE_INTERVAL_MS) {
    updateGPS();
    lastGPSUpdate = now;
  }
  
  if (now - lastBatteryUpdate >= BATTERY_UPDATE_INTERVAL_MS) {
    updateBattery();
    lastBatteryUpdate = now;
  }
  
  if (now - lastStepUpdate >= STEP_DETECT_INTERVAL_MS) {
    updateStepCounter();
    lastStepUpdate = now;
  }
}

void updateIMU() {
  if (!imu || !airMouseSensorReady) return;
  
  if (imu->accelDataReady()) {
    float ax, ay, az;
    imu->readAccel(ax, ay, az);
    imuData.ax = ax;
    imuData.ay = ay;
    imuData.az = az;
  }
  
  if (imu->gyroDataReady()) {
    float gx, gy, gz;
    imu->readGyro(gx, gy, gz);
    imuData.gx = gx;
    imuData.gy = gy;
    imuData.gz = gz;
  }
  
  if (imu->tempDataReady()) {
    imuData.temperature = imu->readTemp();
  }
  
  imuData.lastUpdate = millis();
}

void updateHeartRate() {
  if (!max30102Ready) return;
  
  // Read MAX30102 FIFO
  readMAX30102();
  
  healthData.lastUpdate = millis();
}

void updateGPS() {
  // Parse NMEA sentences from GPS serial
  while (gpsSerial.available()) {
    char c = gpsSerial.read();
    parseNMEA(c);
  }
  
  gpsData.lastUpdate = millis();
}

void updateBattery() {
  if (!pmic) return;
  
  batteryData.level = pmic->getBatteryPercent();
  batteryData.charging = pmic->isCharging();
  batteryData.voltage = pmic->getBatteryVoltage() / 1000.0f;
  batteryData.current = pmic->getBatteryCurrent() / 1000.0f;
  batteryData.temperature = pmic->getTemperature() / 1000.0f;
  batteryData.lastUpdate = millis();
  
  // Update global variables for compatibility
  batteryLevel = batteryData.level;
  batteryCharging = batteryData.charging;
}

void updateStepCounter() {
  if (!airMouseSensorReady) return;
  
  // Use IMU data for step detection
  if (stepDetector.detectStep(imuData.ax, imuData.ay, imuData.az)) {
    dailyStepCount++;
    
    // Check if date changed
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      char dateKey[16];
      snprintf(dateKey, sizeof(dateKey), "%04d-%02d-%02d", 
               timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
      String newDateKey = String(dateKey);
      
      if (newDateKey != stepDateKey) {
        // New day - reset step count
        dailyStepCount = 1;
        stepDateKey = newDateKey;
        saveSettings();
      }
    }
    
    // Update workout if active
    if (workoutActive) {
      // Workout steps tracked separately
    }
  }
}

// ============================================================================
// MAX30102 HEART RATE / SPO2
// ============================================================================

#define MAX30102_ADDR 0x57

bool initMAX30102() {
  Wire.beginTransmission(MAX30102_ADDR);
  if (Wire.endTransmission() != 0) return false;
  
  // Reset
  writeMAX30102(0x09, 0x40);
  delay(100);
  
  // FIFO config
  writeMAX30102(0x08, 0x4F); // Sample avg = 4, rollover enable
  
  // Mode config - SpO2 mode
  writeMAX30102(0x09, 0x03);
  
  // SpO2 config
  writeMAX30102(0x0A, 0x27); // 100Hz, 411us pulse width
  
  // LED pulse amplitude
  writeMAX30102(0x0C, 0x24); // Red ~7.2mA
  writeMAX30102(0x0D, 0x24); // IR ~7.2mA
  writeMAX30102(0x0E, 0x7F); // Green (not used in SpO2 mode)
  
  return true;
}

void writeMAX30102(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

uint8_t readMAX30102Reg(uint8_t reg) {
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(MAX30102_ADDR, (uint8_t)1);
  return Wire.read();
}

void readMAX30102() {
  // Read FIFO
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(0x07); // FIFO data register
  Wire.endTransmission(false);
  
  if (Wire.requestFrom(MAX30102_ADDR, (uint8_t)6) >= 6) {
    uint32_t red = ((Wire.read() & 0x03) << 16) | (Wire.read() << 8) | Wire.read();
    uint32_t ir  = ((Wire.read() & 0x03) << 16) | (Wire.read() << 8) | Wire.read();
    
    // Simple peak detection for heart rate
    static uint32_t lastIR = 0;
    static uint32_t peakCount = 0;
    static uint32_t lastPeakTime = 0;
    
    if (ir > 50000) { // Finger present threshold
      healthData.fingerPresent = true;
      
      if (ir > lastIR && ir > 60000) {
        uint32_t now = millis();
        if (now - lastPeakTime > 300) { // Min 200 BPM
          peakCount++;
          lastPeakTime = now;
        }
      }
      lastIR = ir;
      
      // Calculate HR every 10 peaks
      if (peakCount >= 10) {
        uint32_t elapsed = millis() - lastPeakTime;
        if (elapsed > 0) {
          healthData.heartRate = (peakCount * 60000) / elapsed;
          peakCount = 0;
        }
      }
      
      // Estimate SpO2 (simplified)
      if (red > 0 && ir > 0) {
        float ratio = (float)red / (float)ir;
        // Simplified SpO2 estimation
        healthData.spo2 = constrain(110 - 25 * ratio, 70, 100);
      }
      
      healthData.status = "Medindo...";
    } else {
      healthData.fingerPresent = false;
      healthData.heartRate = 0;
      healthData.spo2 = 0;
      healthData.status = "Coloque o dedo";
    }
  }
  
  // Update globals
  measuredHeartRate = healthData.heartRate;
  estimatedSpO2 = healthData.spo2;
  max30102FingerPresent = healthData.fingerPresent;
  max30102Status = healthData.status;
}

// ============================================================================
// GPS NMEA PARSER
// ============================================================================

static String nmeaBuffer = "";
static uint8_t nmeaField = 0;
static String nmeaFields[15];

void parseNMEA(char c) {
  if (c == '$') {
    nmeaBuffer = "";
    nmeaField = 0;
    // Clear fields for new sentence
    for (int i = 0; i < 15; i++) nmeaFields[i] = "";
    return;
  }
  
  if (c == '\n' || c == '\r') {
    if (nmeaBuffer.length() > 0) {
      processNMEASentence(nmeaBuffer);
    }
    nmeaBuffer = "";
    nmeaField = 0;
    return;
  }
  
  nmeaBuffer += c;
  
  if (c == ',') {
    nmeaField++;
  } else if (nmeaField < 15) {
    nmeaFields[nmeaField] += c;
  }
}

void processNMEASentence(const String& sentence) {
  if (sentence.startsWith("GPGGA") || sentence.startsWith("GNGGA")) {
    // Global Positioning System Fix Data
    if (nmeaFields[6].toInt() > 0) { // Fix quality
      gpsData.fix = true;
      gpsData.latitude = parseCoordinate(nmeaFields[2], nmeaFields[3]);
      gpsData.longitude = parseCoordinate(nmeaFields[4], nmeaFields[5]);
      gpsData.altitude = nmeaFields[9].toFloat();
      gpsData.satellites = nmeaFields[7].toInt();
      gpsData.hdop = nmeaFields[8].toFloat();
    } else {
      gpsData.fix = false;
    }
  } else if (sentence.startsWith("GPRMC") || sentence.startsWith("GNRMC")) {
    // Recommended Minimum Navigation Information
    if (nmeaFields[2] == "A") { // Valid
      gpsData.speed = nmeaFields[7].toFloat() * 1.852; // knots to km/h
    }
  } else if (sentence.startsWith("GPGSV") || sentence.startsWith("GNGSV")) {
    // Satellites in View
    gpsData.satellites = nmeaFields[3].toInt();
  }
  
  // Update globals
  gpsFix = gpsData.fix;
  gpsLatitude = gpsData.latitude;
  gpsLongitude = gpsData.longitude;
  gpsSpeed = gpsData.speed;
  gpsSatelliteCount = gpsData.satellites;
  gpsSatellites = gpsData.satellites;
}

double parseCoordinate(const String& coord, const String& dir) {
  if (coord.length() == 0) return 0;
  
  // Format: DDMM.MMMMM
  int degEnd = (coord.indexOf('.') > 2) ? 2 : 3;
  double degrees = coord.substring(0, degEnd).toDouble();
  double minutes = coord.substring(degEnd).toDouble();
  double result = degrees + minutes / 60.0;
  
  if (dir == "S" || dir == "W") result = -result;
  return result;
}

// ============================================================================
// GETTERS
// ============================================================================

const IMUData& getIMUData() { return imuData; }
const GPSData& getGPSData() { return gpsData; }
const HealthData& getHealthData() { return healthData; }
const BatteryData& getBatteryData() { return batteryData; }

void calibrateIMU() {
  if (!imu) return;
  // Collect samples and compute offsets
  float axSum = 0, aySum = 0, azSum = 0;
  float gxSum = 0, gySum = 0, gzSum = 0;
  const int samples = 100;
  
  for (int i = 0; i < samples; i++) {
    float ax, ay, az, gx, gy, gz;
    imu->readAccel(ax, ay, az);
    imu->readGyro(gx, gy, gz);
    axSum += ax; aySum += ay; azSum += az;
    gxSum += gx; gySum += gy; gzSum += gz;
    delay(10);
  }
  
  // Store calibration offsets (would need persistent storage)
  Serial.printf("[IMU] Cal: ax=%.2f ay=%.2f az=%.2f gx=%.2f gy=%.2f gz=%.2f\n",
                axSum/samples, aySum/samples, azSum/samples,
                gxSum/samples, gySum/samples, gzSum/samples);
}

void calibrateHeartRate() {
  // Trigger MAX30102 recalibration
  if (max30102Ready) {
    writeMAX30102(0x09, 0x40); // Reset
    delay(100);
    initMAX30102();
  }
}

void sleepSensors() {
  if (imu) {
    imu->disableAccel();
    imu->disableGyro();
  }
  airMouseSensorReady = false;
  max30102Ready = false;
}

void wakeSensors() {
  if (imu) {
    imu->enableAccel();
    imu->enableGyro();
  }
  airMouseSensorReady = true;
  max30102Ready = initMAX30102();
}