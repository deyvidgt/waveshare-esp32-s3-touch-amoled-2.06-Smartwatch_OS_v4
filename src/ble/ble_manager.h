#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include "../core.h"
#include <BLE.h>
#include <server/BLEServer.h>
#include <gatt/BLECharacteristic.h>
#include <gatt/BLEDescriptor.h>
#include <gatt/BLEService.h>
#include <advertising/BLEAdvertising.h>
#include <hid/BLEHIDDevice.h>
#include <BTAddress.h>
#include <BTStatus.h>

// ============================================================================
// BLE MANAGER - Multiple BLE services for smartwatch
// ============================================================================

// Service UUIDs
#define SERVICE_UUID_HID          "1812"  // Standard HID
#define SERVICE_UUID_BATTERY      "180F"  // Standard Battery
#define SERVICE_UUID_DEVICE_INFO  "180A"  // Standard Device Info
#define SERVICE_UUID_COMPANION    "A1B2C3D4-E5F6-7890-ABCD-EF1234567890" // Custom companion
#define SERVICE_UUID_MEDIA_CTRL   "A1B2C3D4-E5F6-7890-ABCD-EF1234567891" // Custom media control
#define SERVICE_UUID_AIR_MOUSE    "A1B2C3D4-E5F6-7890-ABCD-EF1234567892" // Custom air mouse

// Characteristic UUIDs
#define CHAR_UUID_HID_REPORT      "2A4D"
#define CHAR_UUID_HID_REPORT_MAP  "2A4B"
#define CHAR_UUID_HID_CTRL_POINT  "2A4C"
#define CHAR_UUID_HID_PROTOCOL    "2A4E"
#define CHAR_UUID_BATTERY_LEVEL   "2A19"
#define CHAR_UUID_COMPANION_TX    "A1B2C3D4-E5F6-7890-ABCD-EF12345678A0"
#define CHAR_UUID_COMPANION_RX    "A1B2C3D4-E5F6-7890-ABCD-EF12345678A1"
#define CHAR_UUID_MEDIA_PLAY      "A1B2C3D4-E5F6-7890-ABCD-EF12345678B0"
#define CHAR_UUID_MEDIA_VOLUME    "A1B2C3D4-E5F6-7890-ABCD-EF12345678B1"
#define CHAR_UUID_AIR_MOUSE_DATA  "A1B2C3D4-E5F6-7890-ABCD-EF12345678C0"

// BLE State
struct BLEState {
  bool initialized = false;
  bool advertising = false;
  bool connected = false;
  uint16_t connId = 0;
  BLEServer* server = nullptr;
  
  // Services
  BLEService* hidService = nullptr;
  BLEService* batteryService = nullptr;
  BLEService* deviceInfoService = nullptr;
  BLEService* companionService = nullptr;
  BLEService* mediaService = nullptr;
  BLEService* airMouseService = nullptr;
  
  // Characteristics
  BLECharacteristic* hidReportChar = nullptr;
  BLECharacteristic* batteryLevelChar = nullptr;
  BLECharacteristic* companionTxChar = nullptr;
  BLECharacteristic* companionRxChar = nullptr;
  BLECharacteristic* mediaPlayChar = nullptr;
  BLECharacteristic* mediaVolumeChar = nullptr;
  BLECharacteristic* airMouseDataChar = nullptr;
  
  // Connection params
  uint16_t minInterval = 24;  // 30ms
  uint16_t maxInterval = 40;  // 50ms
  uint16_t latency = 0;
  uint16_t timeout = 500;     // 5s
};

BLEState bleState;

// Companion protocol
enum CompanionCommand : uint8_t {
  CMD_PING = 0x01,
  CMD_PONG = 0x02,
  CMD_NOTIFICATION = 0x10,
  CMD_CALENDAR_EVENT = 0x11,
  CMD_WEATHER = 0x12,
  CMD_FIND_PHONE = 0x20,
  CMD_CAMERA_SHUTTER = 0x21,
  CMD_VOICE_ASSISTANT = 0x22,
  CMD_SYNC_TIME = 0x30,
  CMD_SYNC_SETTINGS = 0x31,
  CMD_FIRMWARE_VERSION = 0x32,
  CMD_BATTERY_STATUS = 0x33,
  CMD_HEART_RATE = 0x40,
  CMD_STEPS = 0x41,
  CMD_SLEEP_DATA = 0x42,
  CMD_GPS_LOCATION = 0x43,
};

struct CompanionPacket {
  uint8_t command;
  uint8_t sequence;
  uint16_t length;
  uint8_t data[240]; // Max MTU - 4
};

// HID Report Map for Mouse + Keyboard + Consumer
static const uint8_t hidReportMap[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x02,        // Usage (Mouse)
  0xA1, 0x01,        // Collection (Application)
  0x09, 0x01,        //   Usage (Pointer)
  0xA1, 0x00,        //   Collection (Physical)
  0x05, 0x09,        //     Usage Page (Button)
  0x19, 0x01,        //     Usage Minimum (1)
  0x29, 0x03,        //     Usage Maximum (3)
  0x15, 0x00,        //     Logical Minimum (0)
  0x25, 0x01,        //     Logical Maximum (1)
  0x95, 0x03,        //     Report Count (3)
  0x75, 0x01,        //     Report Size (1)
  0x81, 0x02,        //     Input (Data,Var,Abs)
  0x95, 0x01,        //     Report Count (1)
  0x75, 0x05,        //     Report Size (5)
  0x81, 0x03,        //     Input (Const,Var,Abs)
  0x05, 0x01,        //     Usage Page (Generic Desktop)
  0x09, 0x30,        //     Usage (X)
  0x09, 0x31,        //     Usage (Y)
  0x09, 0x38,        //     Usage (Wheel)
  0x15, 0x81,        //     Logical Minimum (-127)
  0x25, 0x7F,        //     Logical Maximum (127)
  0x75, 0x08,        //     Report Size (8)
  0x95, 0x03,        //     Report Count (3)
  0x81, 0x06,        //     Input (Data,Var,Rel)
  0xC0,              //   End Collection
  0xC0,              // End Collection
  
  0x05, 0x0C,        // Usage Page (Consumer)
  0x09, 0x01,        // Usage (Consumer Control)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x02,        //   Report ID (2)
  0x15, 0x00,        //   Logical Minimum (0)
  0x25, 0x01,        //   Logical Maximum (1)
  0x75, 0x01,        //   Report Size (1)
  0x95, 0x01,        //   Report Count (1)
  0x09, 0xCD,        //   Usage (Play/Pause)
  0x81, 0x06,        //   Input (Data,Var,Rel)
  0x09, 0xB5,        //   Usage (Scan Next Track)
  0x81, 0x06,        //   Input (Data,Var,Rel)
  0x09, 0xB6,        //   Usage (Scan Previous Track)
  0x81, 0x06,        //   Input (Data,Var,Rel)
  0x09, 0xE9,        //   Usage (Volume Up)
  0x81, 0x06,        //   Input (Data,Var,Rel)
  0x09, 0xEA,        //   Usage (Volume Down)
  0x81, 0x06,        //   Input (Data,Var,Rel)
  0x95, 0x0B,        //   Report Count (11)
  0x81, 0x03,        //   Input (Const,Var,Abs)
  0xC0,              // End Collection
};

// ============================================================================
// BLE MANAGER FUNCTIONS
// ============================================================================

// Initialize BLE stack and services
bool initBLEManager();

// Start/stop advertising
void startBLEAdvertising();
void stopBLEAdvertising();

// Update BLE (call from main loop)
void updateBLE();

// HID Functions
void sendHIDMouseReport(int8_t x, int8_t y, int8_t wheel, uint8_t buttons);
void sendHIDConsumerReport(uint16_t usageCode);
void sendHIDKeyboardReport(uint8_t modifiers, uint8_t keyCode);

// Companion Functions
void sendCompanionPacket(const CompanionPacket& packet);
void sendNotificationToPhone(const String& app, const String& title, const String& body);
void sendCalendarEventToPhone(const String& title, const String& time, const String& location);
void sendWeatherToPhone(float temp, uint8_t humidity, uint8_t code);
void sendHealthDataToPhone(int hr, int spo2, uint32_t steps);
void sendGPSToPhone(double lat, double lon, float speed);
void sendBatteryStatusToPhone(uint8_t level, bool charging);
void sendFirmwareVersionToPhone(const String& version);
void requestPhoneTimeSync();
void requestFindPhone();

// Media Control
void sendMediaPlayPause();
void sendMediaNext();
void sendMediaPrevious();
void sendMediaVolumeUp();
void sendMediaVolumeDown();

// Air Mouse
void sendAirMouseReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel);

// Callbacks
void onBLEConnect(BLEServer* server, esp_ble_gatts_cb_param_t* param);
void onBLEDisconnect(BLEServer* server, esp_ble_gatts_cb_param_t* param);
void onBLEWrite(BLECharacteristic* chr, esp_ble_gatts_cb_param_t* param);
void onBLERead(BLECharacteristic* chr, esp_ble_gatts_cb_param_t* param);

// Helpers
void updateBatteryCharacteristic();
void setBLEConnectionParams(uint16_t minInt, uint16_t maxInt, uint16_t latency, uint16_t timeout);

#endif // BLE_MANAGER_H