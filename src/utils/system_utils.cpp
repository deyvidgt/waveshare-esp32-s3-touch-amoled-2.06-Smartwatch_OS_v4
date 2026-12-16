#include "system_utils.h"
#include "../core.h"
#include <ArduinoJson.h>
#include <esp_chip_info.h>
#include <esp_flash.h>

// ============================================================================
// SYSTEM UTILITIES IMPLEMENTATION
// ============================================================================

// String utilities
String formatTime(uint32_t seconds) {
  uint32_t h = seconds / 3600;
  uint32_t m = (seconds % 3600) / 60;
  uint32_t s = seconds % 60;
  
  if (h > 0) {
    return String(h) + "h " + String(m) + "m";
  } else if (m > 0) {
    return String(m) + "m " + String(s) + "s";
  } else {
    return String(s) + "s";
  }
}

String formatDate(const struct tm& timeinfo) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", 
           timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
  return String(buf);
}

String formatDateTime(const struct tm& timeinfo) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", 
           timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
           timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  return String(buf);
}

String formatDuration(uint32_t ms) {
  if (ms < 1000) return String(ms) + "ms";
  uint32_t s = ms / 1000;
  if (s < 60) return String(s) + "s";
  uint32_t m = s / 60;
  s = s % 60;
  if (m < 60) return String(m) + "m " + String(s) + "s";
  uint32_t h = m / 60;
  m = m % 60;
  return String(h) + "h " + String(m) + "m";
}

String formatBytes(uint32_t bytes) {
  if (bytes < 1024) return String(bytes) + " B";
  if (bytes < 1024 * 1024) return String(bytes / 1024.0, 1) + " KB";
  return String(bytes / (1024.0 * 1024.0), 1) + " MB";
}

String formatNumber(uint32_t num, uint8_t decimals) {
  if (num < 1000) return String(num);
  if (num < 1000000) return String(num / 1000.0, decimals) + "K";
  if (num < 1000000000) return String(num / 1000000.0, decimals) + "M";
  return String(num / 1000000000.0, decimals) + "B";
}

// Time utilities
bool isSameDay(const struct tm& a, const struct tm& b) {
  return a.tm_year == b.tm_year && a.tm_mon == b.tm_mon && a.tm_mday == b.tm_mday;
}

uint32_t daysSinceEpoch(const struct tm& timeinfo) {
  time_t t = mktime(const_cast<struct tm*>(&timeinfo));
  return t / 86400;
}

time_t getUnixTime() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    return mktime(&timeinfo);
  }
  return 0;
}

bool setSystemTime(time_t epoch) {
  struct timeval tv = {epoch, 0};
  return settimeofday(&tv, nullptr) == 0;
}

void syncNTPTime() {
  configTime(timezoneOffsetSeconds, 0, "pool.ntp.org", "time.nist.gov");
  // Wait for sync
  struct tm timeinfo;
  for (int i = 0; i < 10; i++) {
    if (getLocalTime(&timeinfo, 1000)) {
      return;
    }
    delay(500);
  }
}

// Math utilities
float lerp(float a, float b, float t) {
  return a + (b - a) * clamp(t, 0.0f, 1.0f);
}

float clamp(float val, float min, float max) {
  return val < min ? min : (val > max ? max : val);
}

float mapFloat(float x, float inMin, float inMax, float outMin, float outMax) {
  return (x - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
}

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int j = 0; j < 8; j++) {
      crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
    }
  }
  return ~crc;
}

uint16_t crc16(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int j = 0; j < 8; j++) {
      crc = (crc >> 1) ^ (0xA001 & -(crc & 1));
    }
  }
  return crc;
}

// Color utilities (RGB565)
uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

uint16_t rgb888To565(uint32_t rgb888) {
  uint8_t r = (rgb888 >> 16) & 0xFF;
  uint8_t g = (rgb888 >> 8) & 0xFF;
  uint8_t b = rgb888 & 0xFF;
  return rgb565(r, g, b);
}

void rgb565To888(uint16_t rgb565, uint8_t& r, uint8_t& g, uint8_t& b) {
  r = (rgb565 >> 8) & 0xF8;
  g = (rgb565 >> 3) & 0xFC;
  b = (rgb565 << 3) & 0xF8;
}

uint16_t blendColors(uint16_t fg, uint16_t bg, uint8_t alpha) {
  // Alpha blending: result = fg * alpha/255 + bg * (255-alpha)/255
  uint8_t fr, fg_val, fb, br, bg_val, bb;
  rgb565To888(fg, fr, fg_val, fb);
  rgb565To888(bg, br, bg_val, bb);
  
  uint8_t r = (fr * alpha + br * (255 - alpha)) >> 8;
  uint8_t g = (fg_val * alpha + bg_val * (255 - alpha)) >> 8;
  uint8_t b = (fb * alpha + bb * (255 - alpha)) >> 8;
  
  return rgb565(r, g, b);
}

uint16_t darkenColor(uint16_t color, uint8_t amount) {
  uint8_t r, g, b;
  rgb565To888(color, r, g, b);
  r = (r * (255 - amount)) >> 8;
  g = (g * (255 - amount)) >> 8;
  b = (b * (255 - amount)) >> 8;
  return rgb565(r, g, b);
}

uint16_t lightenColor(uint16_t color, uint8_t amount) {
  uint8_t r, g, b;
  rgb565To888(color, r, g, b);
  r = min(255, r + amount);
  g = min(255, g + amount);
  b = min(255, b + amount);
  return rgb565(r, g, b);
}

uint16_t hsvToRgb565(float h, float s, float v) {
  h = fmod(h, 360.0f);
  s = clamp(s, 0.0f, 1.0f);
  v = clamp(v, 0.0f, 1.0f);
  
  float c = v * s;
  float x = c * (1 - fabs(fmod(h / 60.0f, 2) - 1));
  float m = v - c;
  
  float r, g, b;
  if (h < 60) { r = c; g = x; b = 0; }
  else if (h < 120) { r = x; g = c; b = 0; }
  else if (h < 180) { r = 0; g = c; b = x; }
  else if (h < 240) { r = 0; g = x; b = c; }
  else if (h < 300) { r = x; g = 0; b = c; }
  else { r = c; g = 0; b = x; }
  
  return rgb565((r + m) * 255, (g + m) * 255, (b + m) * 255);
}

// Drawing utilities (wrappers for Arduino_GFX)
void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  gfx->drawRect(x, y, w, h, color);
}

void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  gfx->fillRect(x, y, w, h, color);
}

void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
  gfx->drawRoundRect(x, y, w, h, r, color);
}

void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
  gfx->fillRoundRect(x, y, w, h, r, color);
}

void drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
  gfx->drawCircle(x, y, r, color);
}

void fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
  gfx->fillCircle(x, y, r, color);
}

void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
  gfx->drawLine(x0, y0, x1, y1, color);
}

void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
  gfx->drawTriangle(x0, y0, x1, y1, x2, y2, color);
}

void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
  gfx->fillTriangle(x0, y0, x1, y1, x2, y2, color);
}

// Text utilities
void drawCenteredText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bg, uint8_t size) {
  gfx->setTextSize(size);
  gfx->setTextColor(color, bg);
  int16_t w = strlen(text) * 6 * size;
  gfx->setCursor(x - w / 2, y);
  gfx->print(text);
}

void drawRightAlignedText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bg, uint8_t size) {
  gfx->setTextSize(size);
  gfx->setTextColor(color, bg);
  int16_t w = strlen(text) * 6 * size;
  gfx->setCursor(x - w, y);
  gfx->print(text);
}

void drawTextWithWrap(const char* text, int16_t x, int16_t y, int16_t maxWidth, uint16_t color, uint16_t bg, uint8_t size) {
  gfx->setTextSize(size);
  gfx->setTextColor(color, bg);
  gfx->setTextWrap(true);
  gfx->setCursor(x, y);
  gfx->print(text);
}

int16_t getTextWidth(const char* text, uint8_t size) {
  return strlen(text) * 6 * size;
}

int16_t getTextHeight(uint8_t size) {
  return 8 * size;
}

// Button drawing
void drawButton(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, 
                uint16_t bgColor, uint16_t textColor, uint16_t borderColor, uint8_t radius) {
  fillRoundRect(x, y, w, h, radius, bgColor);
  if (borderColor) {
    drawRoundRect(x, y, w, h, radius, borderColor);
  }
  
  gfx->setTextSize(1);
  gfx->setTextColor(textColor, bgColor);
  int16_t tw = strlen(label) * 6;
  int16_t th = 8;
  gfx->setCursor(x + (w - tw) / 2, y + (h - th) / 2);
  gfx->print(label);
}

bool isPointInRect(uint16_t x, uint16_t y, int16_t rx, int16_t ry, int16_t rw, int16_t rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

// Vibration/haptic
void vibrate(uint16_t durationMs) {
  // Trigger vibration motor via PMIC or GPIO
  // AXP2101 has vibration control
  if (pmic) {
    pmic->enableVibration(true);
    delay(durationMs);
    pmic->enableVibration(false);
  }
}

void vibratePattern(const uint16_t* pattern, uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    vibrate(pattern[i]);
    if (i < count - 1) delay(pattern[i]); // Gap between vibrations
  }
}

// Battery utilities
String getBatteryIcon(uint8_t level, bool charging) {
  if (charging) return "\uE001"; // Charging icon
  if (level >= 90) return "\uE002"; // Full
  if (level >= 70) return "\uE003"; // High
  if (level >= 40) return "\uE004"; // Medium
  if (level >= 15) return "\uE005"; // Low
  return "\uE006"; // Critical
}

uint16_t getBatteryColor(uint8_t level) {
  if (level >= 50) return GREEN;
  if (level >= 20) return YELLOW;
  return RED;
}

// Network utilities
String ipToString(uint32_t ip) {
  return String((ip >> 0) & 0xFF) + "." + String((ip >> 8) & 0xFF) + "." + 
         String((ip >> 16) & 0xFF) + "." + String((ip >> 24) & 0xFF);
}

uint32_t stringToIp(const String& ipStr) {
  uint32_t ip = 0;
  int parts[4] = {0, 0, 0, 0};
  int part = 0;
  
  for (char c : ipStr) {
    if (c == '.') {
      part++;
    } else if (c >= '0' && c <= '9') {
      parts[part] = parts[part] * 10 + (c - '0');
    }
  }
  
  ip = parts[0] | (parts[1] << 8) | (parts[2] << 16) | (parts[3] << 24);
  return ip;
}

String macToString(const uint8_t* mac) {
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(buf);
}

bool isValidIp(const String& ip) {
  // Simple validation
  int dots = 0;
  for (char c : ip) {
    if (c == '.') dots++;
    else if (c < '0' || c > '9') return false;
  }
  return dots == 3;
}

// Memory utilities
uint32_t getFreeHeap() {
  return esp_get_free_heap_size();
}

uint32_t getFreePsram() {
  return ESP.getFreePsram();
}

uint32_t getMinFreeHeap() {
  return esp_get_minimum_free_heap_size();
}

void printMemoryInfo() {
  Serial.println("=== MEMORY INFO ===");
  Serial.printf("Free Heap: %u KB\n", getFreeHeap() / 1024);
  Serial.printf("Min Free Heap: %u KB\n", getMinFreeHeap() / 1024);
  Serial.printf("Free PSRAM: %u KB\n", getFreePsram() / 1024);
  Serial.printf("PSRAM Size: %u KB\n", ESP.getPsramSize() / 1024);
}

// Debug utilities
void debugPrint(const char* tag, const char* format, ...) {
  char buffer[256];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  
  Serial.printf("[%s] %s\n", tag, buffer);
}

void debugPrintHex(const char* tag, const uint8_t* data, size_t len) {
  Serial.printf("[%s] ", tag);
  for (size_t i = 0; i < len; i++) {
    Serial.printf("%02X ", data[i]);
    if ((i + 1) % 16 == 0) Serial.println();
  }
  Serial.println();
}

void assertFail(const char* file, int line, const char* expr) {
  Serial.printf("ASSERT FAILED: %s:%d: %s\n", file, line, expr);
  while (1) delay(1000);
}

// System info
String getChipModel() {
  return "ESP32-S3";
}

String getChipRevision() {
  esp_chip_info_t info;
  esp_chip_info(&info);
  return String(info.revision);
}

uint32_t getCpuFrequency() {
  return getCpuFrequencyMhz();
}

String getFlashSize() {
  uint32_t size;
  esp_flash_get_size(nullptr, &size);
  return formatBytes(size);
}

String getSdkVersion() {
  return ESP.getSdkVersion();
}

String getResetReason() {
  esp_reset_reason_t reason = esp_reset_reason();
  switch (reason) {
    case ESP_RST_POWERON: return "Power On";
    case ESP_RST_EXT: return "External";
    case ESP_RST_SW: return "Software";
    case ESP_RST_PANIC: return "Panic";
    case ESP_RST_INT_WDT: return "Int WDT";
    case ESP_RST_TASK_WDT: return "Task WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "Deep Sleep";
    case ESP_RST_BROWNOUT: return "Brownout";
    case ESP_RST_SDIO: return "SDIO";
    default: return "Unknown";
  }
}

// File system utilities
bool ensureDir(const char* path) {
  if (LittleFS.exists(path)) return true;
  return LittleFS.mkdir(path);
}

bool copyFile(const char* src, const char* dst) {
  File srcFile = LittleFS.open(src, "r");
  if (!srcFile) return false;
  
  File dstFile = LittleFS.open(dst, "w");
  if (!dstFile) {
    srcFile.close();
    return false;
  }
  
  uint8_t buffer[512];
  size_t bytesRead;
  while ((bytesRead = srcFile.read(buffer, sizeof(buffer))) > 0) {
    dstFile.write(buffer, bytesRead);
  }
  
  srcFile.close();
  dstFile.close();
  return true;
}

bool moveFile(const char* src, const char* dst) {
  if (copyFile(src, dst)) {
    return LittleFS.remove(src);
  }
  return false;
}

uint32_t getDirSize(const char* path) {
  return lfsGetDirSize(path);
}

void listDir(const char* path, uint8_t levels) {
  File dir = LittleFS.open(path);
  if (!dir || !dir.isDirectory()) {
    Serial.printf("Failed to open %s\n", path);
    return;
  }
  
  File entry = dir.openNextFile();
  while (entry) {
    for (int i = 0; i < levels; i++) Serial.print("  ");
    if (entry.isDirectory()) {
      Serial.printf("[DIR] %s\n", entry.name());
      if (levels > 0) {
        String subPath = String(path) + "/" + entry.name();
        listDir(subPath.c_str(), levels - 1);
      }
    } else {
      Serial.printf("[FILE] %s (%u bytes)\n", entry.name(), entry.size());
    }
    entry = dir.openNextFile();
  }
  dir.close();
}