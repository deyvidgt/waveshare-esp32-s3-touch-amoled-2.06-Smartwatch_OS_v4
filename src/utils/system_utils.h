#ifndef SYSTEM_UTILS_H
#define SYSTEM_UTILS_H

#include "../core.h"

// ============================================================================
// SYSTEM UTILITIES - Common helper functions
// ============================================================================

// String utilities
String formatTime(uint32_t seconds);
String formatDate(const struct tm& timeinfo);
String formatDateTime(const struct tm& timeinfo);
String formatDuration(uint32_t ms);
String formatBytes(uint32_t bytes);
String formatNumber(uint32_t num, uint8_t decimals = 0);

// Time utilities
bool isSameDay(const struct tm& a, const struct tm& b);
uint32_t daysSinceEpoch(const struct tm& timeinfo);
time_t getUnixTime();
bool setSystemTime(time_t epoch);
void syncNTPTime();

// Math utilities
float lerp(float a, float b, float t);
float clamp(float val, float min, float max);
float mapFloat(float x, float inMin, float inMax, float outMin, float outMax);
uint32_t crc32(const uint8_t* data, size_t len);
uint16_t crc16(const uint8_t* data, size_t len);

// Color utilities (RGB565)
uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b);
uint16_t rgb888To565(uint32_t rgb888);
void rgb565To888(uint16_t rgb565, uint8_t& r, uint8_t& g, uint8_t& b);
uint16_t blendColors(uint16_t fg, uint16_t bg, uint8_t alpha);
uint16_t darkenColor(uint16_t color, uint8_t amount);
uint16_t lightenColor(uint16_t color, uint8_t amount);
uint16_t hsvToRgb565(float h, float s, float v);

// Drawing utilities
void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
void drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color);
void fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color);
void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);

// Text utilities
void drawCenteredText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bg = BLACK, uint8_t size = 1);
void drawRightAlignedText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bg = BLACK, uint8_t size = 1);
void drawTextWithWrap(const char* text, int16_t x, int16_t y, int16_t maxWidth, uint16_t color, uint16_t bg = BLACK, uint8_t size = 1);
int16_t getTextWidth(const char* text, uint8_t size = 1);
int16_t getTextHeight(uint8_t size = 1);

// Button drawing
void drawButton(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, uint16_t bgColor, uint16_t textColor = WHITE, uint16_t borderColor = 0, uint8_t radius = 8);
bool isPointInRect(uint16_t x, uint16_t y, int16_t rx, int16_t ry, int16_t rw, int16_t rh);

// Vibration/haptic
void vibrate(uint16_t durationMs = 50);
void vibratePattern(const uint16_t* pattern, uint8_t count);

// Battery utilities
String getBatteryIcon(uint8_t level, bool charging);
uint16_t getBatteryColor(uint8_t level);

// Network utilities
String ipToString(uint32_t ip);
uint32_t stringToIp(const String& ipStr);
String macToString(const uint8_t* mac);
bool isValidIp(const String& ip);

// JSON utilities (using ArduinoJson)
template<typename T>
bool jsonGet(const JsonDocument& doc, const char* key, T& out, const T& defaultValue = T()) {
  if (doc.containsKey(key)) {
    out = doc[key].as<T>();
    return true;
  }
  out = defaultValue;
  return false;
}

template<typename T>
bool jsonGet(const JsonObject& obj, const char* key, T& out, const T& defaultValue = T()) {
  if (obj.containsKey(key)) {
    out = obj[key].as<T>();
    return true;
  }
  out = defaultValue;
  return false;
}

// Memory utilities
uint32_t getFreeHeap();
uint32_t getFreePsram();
uint32_t getMinFreeHeap();
void printMemoryInfo();

// Debug utilities
void debugPrint(const char* tag, const char* format, ...);
void debugPrintHex(const char* tag, const uint8_t* data, size_t len);
void assertFail(const char* file, int line, const char* expr);

#define ASSERT(expr) do { if (!(expr)) assertFail(__FILE__, __LINE__, #expr); } while(0)

// System info
String getChipModel();
String getChipRevision();
uint32_t getCpuFrequency();
String getFlashSize();
String getSdkVersion();
String getResetReason();

// File system utilities
bool ensureDir(const char* path);
bool copyFile(const char* src, const char* dst);
bool moveFile(const char* src, const char* dst);
uint32_t getDirSize(const char* path);
void listDir(const char* path, uint8_t levels = 0);

#endif // SYSTEM_UTILS_H