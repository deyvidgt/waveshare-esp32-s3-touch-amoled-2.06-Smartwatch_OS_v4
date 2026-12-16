#include "ble_manager.h"
#include "../core.h"
#include "../power/power_manager.h"

// ============================================================================
// BLE MANAGER IMPLEMENTATION
// ============================================================================

// HID Report IDs
#define HID_REPORT_ID_MOUSE       1
#define HID_REPORT_ID_CONSUMER    2
#define HID_REPORT_ID_KEYBOARD    3

// Companion sequence counter
static uint8_t companionSequence = 0;

bool initBLEManager() {
  Serial.println("[BLE] Initializing...");
  
  // Initialize BLE Device
  BLEDevice::init("Smartwatch_OS_V4");
  BLEDevice::setPower(ESP_PWR_LVL_P9); // +9dBm
  
  // Create server
  bleState.server = BLEDevice::createServer();
  bleState.server->setCallbacks(new BLEServerCallbacksImpl());
  
  // Create services
  createHIDService();
  createBatteryService();
  createDeviceInfoService();
  createCompanionService();
  createMediaControlService();
  createAirMouseService();
  
  // Start services
  bleState.hidService->start();
  bleState.batteryService->start();
  bleState.deviceInfoService->start();
  bleState.companionService->start();
  bleState.mediaService->start();
  bleState.airMouseService->start();
  
  // Configure advertising
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_HID));
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_BATTERY));
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_DEVICE_INFO));
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_COMPANION));
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_MEDIA_CTRL));
  advertising->addServiceUUID(BLEUUID(SERVICE_UUID_AIR_MOUSE));
  
  advertising->setScanResponse(true);
  advertising->setMinPreferred(0x06);
  advertising->setMaxPreferred(0x12);
  
  // Set device name and appearance
  BLEDevice::setDeviceName("Smartwatch_OS_V4");
  // Appearance: Generic Watch (0x0300)
  
  bleState.initialized = true;
  bleServiceStarted = true;
  
  Serial.println("[BLE] Services created");
  return true;
}

void createHIDService() {
  bleState.hidService = bleState.server->createService(SERVICE_UUID_HID);
  
  // HID Information
  BLECharacteristic* hidInfo = bleState.hidService->createCharacteristic(
    "2A4A", // HID Information
    BLECharacteristic::PROPERTY_READ
  );
  uint8_t hidInfoData[4] = {0x11, 0x01, 0x00, 0x02}; // Version 1.11, no country, flags
  hidInfo->setValue(hidInfoData, 4);
  
  // Report Map
  bleState.hidService->createCharacteristic(
    CHAR_UUID_HID_REPORT_MAP,
    BLECharacteristic::PROPERTY_READ
  )->setValue(hidReportMap, sizeof(hidReportMap));
  
  // HID Control Point
  bleState.hidService->createCharacteristic(
    CHAR_UUID_HID_CTRL_POINT,
    BLECharacteristic::PROPERTY_WRITE_NR
  )->setCallbacks(new HIDControlPointCallbacks());
  
  // Protocol Mode
  bleState.hidService->createCharacteristic(
    CHAR_UUID_HID_PROTOCOL,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE_NR
  )->setValue((uint8_t)1); // Report protocol
  
  // Mouse Report (Report ID 1)
  BLECharacteristic* mouseReport = bleState.hidService->createCharacteristic(
    CHAR_UUID_HID_REPORT,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  mouseReport->addDescriptor(new BLE2902());
  // Report Reference Descriptor
  BLEDescriptor* mouseRef = new BLEDescriptor("2908");
  uint8_t mouseRefData[2] = {HID_REPORT_ID_MOUSE, 0x01}; // ID 1, Input
  mouseRef->setValue(mouseRefData, 2);
  mouseReport->addDescriptor(mouseRef);
  
  // Consumer Report (Report ID 2)
  BLECharacteristic* consumerReport = bleState.hidService->createCharacteristic(
    "2A4D", // Another Report characteristic
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  consumerReport->addDescriptor(new BLE2902());
  BLEDescriptor* consumerRef = new BLEDescriptor("2908");
  uint8_t consumerRefData[2] = {HID_REPORT_ID_CONSUMER, 0x01}; // ID 2, Input
  consumerRef->setValue(consumerRefData, 2);
  consumerReport->addDescriptor(consumerRef);
}

void createBatteryService() {
  bleState.batteryService = bleState.server->createService(SERVICE_UUID_BATTERY);
  
  bleState.batteryLevelChar = bleState.batteryService->createCharacteristic(
    CHAR_UUID_BATTERY_LEVEL,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  bleState.batteryLevelChar->addDescriptor(new BLE2902());
  bleState.batteryLevelChar->setValue((uint8_t)batteryLevel);
  
  // Battery Level Report Reference
  BLEDescriptor* battRef = new BLEDescriptor("2908");
  uint8_t battRefData[2] = {0, 0x01}; // Report ID 0, Input
  battRef->setValue(battRefData, 2);
  bleState.batteryLevelChar->addDescriptor(battRef);
}

void createDeviceInfoService() {
  bleState.deviceInfoService = bleState.server->createService(SERVICE_UUID_DEVICE_INFO);
  
  // Manufacturer Name
  bleState.deviceInfoService->createCharacteristic("2A29", BLECharacteristic::PROPERTY_READ)
    ->setValue("Waveshare");
  
  // Model Number
  bleState.deviceInfoService->createCharacteristic("2A24", BLECharacteristic::PROPERTY_READ)
    ->setValue("ESP32-S3-Touch-AMOLED-2.06");
  
  // Serial Number
  bleState.deviceInfoService->createCharacteristic("2A25", BLECharacteristic::PROPERTY_READ)
    ->setValue("31957");
  
  // Firmware Revision
  bleState.deviceInfoService->createCharacteristic("2A26", BLECharacteristic::PROPERTY_READ)
    ->setValue(FIRMWARE_VERSION);
  
  // Hardware Revision
  bleState.deviceInfoService->createCharacteristic("2A27", BLECharacteristic::PROPERTY_READ)
    ->setValue("1.0");
  
  // Software Revision
  bleState.deviceInfoService->createCharacteristic("2A28", BLECharacteristic::PROPERTY_READ)
    ->setValue(FIRMWARE_VERSION);
}

void createCompanionService() {
  bleState.companionService = bleState.server->createService(SERVICE_UUID_COMPANION);
  
  // TX (Notify to phone)
  bleState.companionTxChar = bleState.companionService->createCharacteristic(
    CHAR_UUID_COMPANION_TX,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  bleState.companionTxChar->addDescriptor(new BLE2902());
  
  // RX (Write from phone)
  bleState.companionRxChar = bleState.companionService->createCharacteristic(
    CHAR_UUID_COMPANION_RX,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  bleState.companionRxChar->setCallbacks(new CompanionRXCallbacks());
}

void createMediaControlService() {
  bleState.mediaService = bleState.server->createService(SERVICE_UUID_MEDIA_CTRL);
  
  // Play/Pause/Next/Prev
  bleState.mediaPlayChar = bleState.mediaService->createCharacteristic(
    CHAR_UUID_MEDIA_PLAY,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  bleState.mediaPlayChar->setCallbacks(new MediaControlCallbacks());
  
  // Volume
  bleState.mediaVolumeChar = bleState.mediaService->createCharacteristic(
    CHAR_UUID_MEDIA_VOLUME,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY
  );
  bleState.mediaVolumeChar->addDescriptor(new BLE2902());
  bleState.mediaVolumeChar->setValue((uint8_t)soundLevel);
}

void createAirMouseService() {
  bleState.airMouseService = bleState.server->createService(SERVICE_UUID_AIR_MOUSE);
  
  // Air Mouse Data (Notify)
  bleState.airMouseDataChar = bleState.airMouseService->createCharacteristic(
    CHAR_UUID_AIR_MOUSE_DATA,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  bleState.airMouseDataChar->addDescriptor(new BLE2902());
}

void startBLEAdvertising() {
  if (!bleState.initialized) return;
  
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->start();
  bleState.advertising = true;
  Serial.println("[BLE] Advertising started");
}

void stopBLEAdvertising() {
  if (!bleState.initialized) return;
  
  BLEDevice::getAdvertising()->stop();
  bleState.advertising = false;
  Serial.println("[BLE] Advertising stopped");
}

void updateBLE() {
  if (!bleState.initialized) return;
  
  // Update battery level periodically
  static uint32_t lastBattUpdate = 0;
  if (millis() - lastBattUpdate > 30000) { // Every 30s
    updateBatteryCharacteristic();
    lastBattUpdate = millis();
  }
  
  // Send air mouse data if enabled and connected
  if (airMouseEnabled && airMouseClientConnected && bleState.connected) {
    sendAirMouseData();
  }
  
  // Process companion queue
  processCompanionQueue();
}

// ============================================================================
// HID REPORTS
// ============================================================================

void sendHIDMouseReport(int8_t x, int8_t y, int8_t wheel, uint8_t buttons) {
  if (!bleState.connected) return;
  
  uint8_t report[4] = {
    HID_REPORT_ID_MOUSE,
    buttons,
    x,
    y
  };
  
  // Find mouse report characteristic and notify
  // This is a simplified version - in reality you'd cache the characteristic
}

void sendHIDConsumerReport(uint16_t usageCode) {
  if (!bleState.connected) return;
  
  uint8_t report[3] = {
    HID_REPORT_ID_CONSUMER,
    usageCode & 0xFF,
    (usageCode >> 8) & 0xFF
  };
  
  // Notify consumer report characteristic
}

void sendHIDKeyboardReport(uint8_t modifiers, uint8_t keyCode) {
  if (!bleState.connected) return;
  
  uint8_t report[9] = {
    HID_REPORT_ID_KEYBOARD,
    modifiers,
    0, // Reserved
    keyCode, 0, 0, 0, 0, 0
  };
  
  // Notify keyboard report characteristic
}

// ============================================================================
// COMPANION PROTOCOL
// ============================================================================

struct QueuedPacket {
  CompanionPacket packet;
  uint32_t timestamp;
  uint8_t retries;
};

static QueuedPacket companionQueue[10];
static uint8_t queueHead = 0, queueTail = 0;

void sendCompanionPacket(const CompanionPacket& packet) {
  if (!bleState.connected || !bleState.companionTxChar) return;
  
  // Add to queue for reliable delivery
  uint8_t nextTail = (queueTail + 1) % 10;
  if (nextTail != queueHead) {
    companionQueue[queueTail].packet = packet;
    companionQueue[queueTail].timestamp = millis();
    companionQueue[queueTail].retries = 0;
    queueTail = nextTail;
  }
}

void processCompanionQueue() {
  if (queueHead == queueTail) return;
  if (!bleState.connected) return;
  
  QueuedPacket& pkt = companionQueue[queueHead];
  
  // Build packet buffer
  uint8_t buffer[256];
  buffer[0] = pkt.packet.command;
  buffer[1] = pkt.packet.sequence;
  buffer[2] = pkt.packet.length & 0xFF;
  buffer[3] = (pkt.packet.length >> 8) & 0xFF;
  memcpy(&buffer[4], pkt.packet.data, pkt.packet.length);
  
  // Send via notify
  bleState.companionTxChar->setValue(buffer, 4 + pkt.packet.length);
  bleState.companionTxChar->notify();
  
  pkt.retries++;
  pkt.timestamp = millis();
  
  // Move to next (simple - in reality wait for ack)
  queueHead = (queueHead + 1) % 10;
}

void sendNotificationToPhone(const String& app, const String& title, const String& body) {
  CompanionPacket pkt = {};
  pkt.command = CMD_NOTIFICATION;
  pkt.sequence = companionSequence++;
  
  // Pack data: app\0title\0body\0
  String data = app + "\0" + title + "\0" + body + "\0";
  pkt.length = data.length();
  data.getBytes(pkt.data, min((size_t)240, data.length() + 1));
  
  sendCompanionPacket(pkt);
}

void sendCalendarEventToPhone(const String& title, const String& time, const String& location) {
  CompanionPacket pkt = {};
  pkt.command = CMD_CALENDAR_EVENT;
  pkt.sequence = companionSequence++;
  
  String data = title + "\0" + time + "\0" + location + "\0";
  pkt.length = data.length();
  data.getBytes(pkt.data, min((size_t)240, data.length() + 1));
  
  sendCompanionPacket(pkt);
}

void sendWeatherToPhone(float temp, uint8_t humidity, uint8_t code) {
  CompanionPacket pkt = {};
  pkt.command = CMD_WEATHER;
  pkt.sequence = companionSequence++;
  
  uint8_t* d = pkt.data;
  memcpy(d, &temp, 4); d += 4;
  *d++ = humidity;
  *d++ = code;
  pkt.length = d - pkt.data;
  
  sendCompanionPacket(pkt);
}

void sendHealthDataToPhone(int hr, int spo2, uint32_t steps) {
  CompanionPacket pkt = {};
  pkt.command = CMD_HEART_RATE;
  pkt.sequence = companionSequence++;
  
  uint8_t* d = pkt.data;
  memcpy(d, &hr, 2); d += 2;
  memcpy(d, &spo2, 2); d += 2;
  memcpy(d, &steps, 4); d += 4;
  pkt.length = d - pkt.data;
  
  sendCompanionPacket(pkt);
}

void sendGPSToPhone(double lat, double lon, float speed) {
  CompanionPacket pkt = {};
  pkt.command = CMD_GPS_LOCATION;
  pkt.sequence = companionSequence++;
  
  uint8_t* d = pkt.data;
  memcpy(d, &lat, 8); d += 8;
  memcpy(d, &lon, 8); d += 8;
  memcpy(d, &speed, 4); d += 4;
  pkt.length = d - pkt.data;
  
  sendCompanionPacket(pkt);
}

void sendBatteryStatusToPhone(uint8_t level, bool charging) {
  CompanionPacket pkt = {};
  pkt.command = CMD_BATTERY_STATUS;
  pkt.sequence = companionSequence++;
  
  pkt.data[0] = level;
  pkt.data[1] = charging ? 1 : 0;
  pkt.length = 2;
  
  sendCompanionPacket(pkt);
}

void sendFirmwareVersionToPhone(const String& version) {
  CompanionPacket pkt = {};
  pkt.command = CMD_FIRMWARE_VERSION;
  pkt.sequence = companionSequence++;
  
  version.getBytes(pkt.data, min((size_t)240, version.length() + 1));
  pkt.length = version.length();
  
  sendCompanionPacket(pkt);
}

void requestPhoneTimeSync() {
  CompanionPacket pkt = {};
  pkt.command = CMD_SYNC_TIME;
  pkt.sequence = companionSequence++;
  pkt.length = 0;
  
  sendCompanionPacket(pkt);
}

void requestFindPhone() {
  CompanionPacket pkt = {};
  pkt.command = CMD_FIND_PHONE;
  pkt.sequence = companionSequence++;
  pkt.length = 0;
  
  sendCompanionPacket(pkt);
}

// ============================================================================
// MEDIA CONTROL
// ============================================================================

void sendMediaPlayPause() {
  sendHIDConsumerReport(0x00CD); // Play/Pause
}

void sendMediaNext() {
  sendHIDConsumerReport(0x00B5); // Next Track
}

void sendMediaPrevious() {
  sendHIDConsumerReport(0x00B6); // Previous Track
}

void sendMediaVolumeUp() {
  sendHIDConsumerReport(0x00E9); // Volume Up
}

void sendMediaVolumeDown() {
  sendHIDConsumerReport(0x00EA); // Volume Down
}

// ============================================================================
// AIR MOUSE
// ============================================================================

void sendAirMouseReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
  if (!bleState.connected) return;
  
  uint8_t report[5] = {
    buttons,
    x, y, wheel,
    0 // Reserved
  };
  
  if (bleState.airMouseDataChar) {
    bleState.airMouseDataChar->setValue(report, 5);
    bleState.airMouseDataChar->notify();
  }
  
  // Also send as HID mouse
  sendHIDMouseReport(x, y, wheel, buttons);
}

void sendAirMouseData() {
  // Read IMU and send processed data
  if (airMouseSensorReady && imu) {
    float gx, gy, gz;
    imu->readGyro(gx, gy, gz);
    
    // Convert gyro to mouse movement
    int8_t x = constrain(gx * airMouseSensitivity * 0.1, -127, 127);
    int8_t y = constrain(gy * airMouseSensitivity * 0.1, -127, 127);
    
    sendAirMouseReport(airMouseButtons, x, y, 0);
    airMouseButtons = 0; // Clear after send
  }
}

// ============================================================================
// CALLBACKS
// ============================================================================

class BLEServerCallbacksImpl : public BLEServerCallbacks {
  void onConnect(BLEServer* server, esp_ble_gatts_cb_param_t* param) override {
    bleState.connected = true;
    bleState.connId = param->connect.conn_id;
    bleState.advertising = false;
    phoneCompanionConnected = true;
    airMouseClientConnected = true;
    
    Serial.printf("[BLE] Client connected: %d\n", bleState.connId);
    
    // Update connection parameters
    esp_ble_conn_update_params_t connParams = {
      .bda = {0},
      .min_int = bleState.minInterval,
      .max_int = bleState.maxInterval,
      .latency = bleState.latency,
      .timeout = bleState.timeout
    };
    memcpy(connParams.bda, param->connect.remote_bda, 6);
    esp_ble_gap_update_conn_params(&connParams);
    
    // Send initial data
    sendBatteryStatusToPhone(batteryLevel, batteryCharging);
    sendFirmwareVersionToPhone(FIRMWARE_VERSION);
    requestPhoneTimeSync();
  }
  
  void onDisconnect(BLEServer* server, esp_ble_gatts_cb_param_t* param) override {
    bleState.connected = false;
    phoneCompanionConnected = false;
    airMouseClientConnected = false;
    airMouseEnabled = false;
    
    Serial.println("[BLE] Client disconnected");
    
    // Restart advertising
    startBLEAdvertising();
  }
};

class HIDControlPointCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* chr, esp_ble_gatts_cb_param_t* param) override {
    uint8_t value = chr->getValue()[0];
    if (value == 0x00) {
      // Suspend
    } else if (value == 0x01) {
      // Exit suspend
    }
  }
};

class CompanionRXCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* chr, esp_ble_gatts_cb_param_t* param) override {
    std::string value = chr->getValue();
    if (value.length() < 4) return;
    
    uint8_t cmd = value[0];
    uint8_t seq = value[1];
    uint16_t len = value[2] | (value[3] << 8);
    
    if (value.length() < 4 + len) return;
    
    const uint8_t* data = (const uint8_t*)value.data() + 4;
    
    handleCompanionCommand(cmd, seq, data, len);
  }
};

class MediaControlCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* chr, esp_ble_gatts_cb_param_t* param) override {
    std::string value = chr->getValue();
    if (value.length() < 1) return;
    
    uint8_t cmd = value[0];
    switch (cmd) {
      case 0x01: sendMediaPlayPause(); break;
      case 0x02: sendMediaNext(); break;
      case 0x03: sendMediaPrevious(); break;
      case 0x04: sendMediaVolumeUp(); break;
      case 0x05: sendMediaVolumeDown(); break;
    }
  }
};

void handleCompanionCommand(uint8_t cmd, uint8_t seq, const uint8_t* data, uint16_t len) {
  switch (cmd) {
    case CMD_PING:
      // Respond with PONG
      {
        CompanionPacket pkt = {};
        pkt.command = CMD_PONG;
        pkt.sequence = seq;
        pkt.length = 0;
        sendCompanionPacket(pkt);
      }
      break;
      
    case CMD_SYNC_TIME:
      // data: unix timestamp (4 bytes) + timezone offset (4 bytes)
      if (len >= 8) {
        time_t newTime;
        int32_t tzOffset;
        memcpy(&newTime, data, 4);
        memcpy(&tzOffset, data + 4, 4);
        
        struct timeval tv = {newTime, 0};
        settimeofday(&tv, nullptr);
        configTimezone(tzOffset);
      }
      break;
      
    case CMD_SYNC_SETTINGS:
      // Handle settings sync from phone
      break;
      
    case CMD_FIND_PHONE:
      // Trigger find phone on watch
      // Play sound/vibrate
      break;
      
    case CMD_CAMERA_SHUTTER:
      // Trigger camera on phone
      break;
      
    case CMD_VOICE_ASSISTANT:
      // Start voice assistant on phone
      break;
  }
}

// ============================================================================
// HELPERS
// ============================================================================

void updateBatteryCharacteristic() {
  if (bleState.batteryLevelChar && bleState.connected) {
    bleState.batteryLevelChar->setValue((uint8_t)batteryLevel);
    bleState.batteryLevelChar->notify();
  }
}

void setBLEConnectionParams(uint16_t minInt, uint16_t maxInt, uint16_t latency, uint16_t timeout) {
  bleState.minInterval = minInt;
  bleState.maxInterval = maxInt;
  bleState.latency = latency;
  bleState.timeout = timeout;
  
  if (bleState.connected) {
    esp_ble_conn_update_params_t params = {
      .min_int = minInt,
      .max_int = maxInt,
      .latency = latency,
      .timeout = timeout
    };
    // Note: need connected device BDA
  }
}