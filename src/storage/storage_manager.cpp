#include "storage_manager.h"
#include "../core.h"
#include <ArduinoJson.h>

// ============================================================================
// STORAGE MANAGER IMPLEMENTATION
// ============================================================================

bool initStorageManager() {
  Serial.println("[STORAGE] Initializing...");
  
  // LittleFS already initialized in core.cpp
  if (littleFsReady) {
    // Ensure directories exist
    lfsMkdir(APPS_DIR);
    lfsMkdir(CATALOG_DIR);
    lfsMkdir(INSTALLED_DIR);
    lfsMkdir(FONTS_DIR);
    lfsMkdir(WALLPAPERS_DIR);
    lfsMkdir(LOGS_DIR);
    
    Serial.println("[STORAGE] LittleFS ready");
  }
  
  // SD Card already initialized in core.cpp
  if (sdmmcReady) {
    sdMkdir(SD_APPS_DIR);
    sdMkdir(SD_MEDIA_DIR);
    sdMkdir(SD_LOGS_DIR);
    sdMkdir(SD_BACKUP_DIR);
    
    Serial.println("[STORAGE] SD Card ready");
  }
  
  // Load wallpaper index
  loadWallpaperIndex();
  
  // Load app packages
  loadAppPackages();
  
  return littleFsReady || sdmmcReady;
}

// ============================================================================
// LITTLEFS OPERATIONS
// ============================================================================

bool lfsFormat() {
  Serial.println("[LFS] Formatting...");
  bool result = LittleFS.format();
  if (result) littleFsReady = true;
  return result;
}

bool lfsExists(const char* path) {
  return LittleFS.exists(path);
}

bool lfsMkdir(const char* path) {
  if (LittleFS.exists(path)) return true;
  return LittleFS.mkdir(path);
}

bool lfsRemove(const char* path) {
  return LittleFS.remove(path);
}

bool lfsRename(const char* from, const char* to) {
  return LittleFS.rename(from, to);
}

File lfsOpen(const char* path, const char* mode) {
  return LittleFS.open(path, mode);
}

size_t lfsWriteFile(const char* path, const uint8_t* data, size_t len) {
  File f = LittleFS.open(path, "w");
  if (!f) return 0;
  size_t written = f.write(data, len);
  f.close();
  return written;
}

size_t lfsReadFile(const char* path, uint8_t* buffer, size_t maxLen) {
  File f = LittleFS.open(path, "r");
  if (!f) return 0;
  size_t len = f.read(buffer, maxLen);
  f.close();
  return len;
}

String lfsReadFileString(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return "";
  String content = f.readString();
  f.close();
  return content;
}

bool lfsCopyFile(const char* src, const char* dst) {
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

uint32_t lfsGetFileSize(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return 0;
  uint32_t size = f.size();
  f.close();
  return size;
}

void lfsListDir(const char* path, std::vector<String>& files) {
  File dir = LittleFS.open(path);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      files.push_back(entry.name());
    }
    entry = dir.openNextFile();
  }
  dir.close();
}

uint32_t lfsGetDirSize(const char* path) {
  uint32_t total = 0;
  File dir = LittleFS.open(path);
  if (!dir || !dir.isDirectory()) return 0;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      total += entry.size();
    }
    entry = dir.openNextFile();
  }
  dir.close();
  return total;
}

// ============================================================================
// SD CARD OPERATIONS
// ============================================================================

bool sdInit() {
  if (!SD_MMC.begin("/sdcard", true)) {
    Serial.println("[SD] Failed to mount");
    return false;
  }
  sdmmcReady = true;
  return true;
}

bool sdExists(const char* path) {
  return SD_MMC.exists(path);
}

bool sdMkdir(const char* path) {
  if (SD_MMC.exists(path)) return true;
  return SD_MMC.mkdir(path);
}

bool sdRemove(const char* path) {
  return SD_MMC.remove(path);
}

File sdOpen(const char* path, const char* mode) {
  return SD_MMC.open(path, mode);
}

size_t sdWriteFile(const char* path, const uint8_t* data, size_t len) {
  File f = SD_MMC.open(path, "w");
  if (!f) return 0;
  size_t written = f.write(data, len);
  f.close();
  return written;
}

size_t sdReadFile(const char* path, uint8_t* buffer, size_t maxLen) {
  File f = SD_MMC.open(path, "r");
  if (!f) return 0;
  size_t len = f.read(buffer, maxLen);
  f.close();
  return len;
}

String sdReadFileString(const char* path) {
  File f = SD_MMC.open(path, "r");
  if (!f) return "";
  String content = f.readString();
  f.close();
  return content;
}

bool sdCopyFile(const char* src, const char* dst) {
  File srcFile = SD_MMC.open(src, "r");
  if (!srcFile) return false;
  
  File dstFile = SD_MMC.open(dst, "w");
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

uint64_t sdGetFileSize(const char* path) {
  File f = SD_MMC.open(path, "r");
  if (!f) return 0;
  uint64_t size = f.size();
  f.close();
  return size;
}

void sdListDir(const char* path, std::vector<String>& files) {
  File dir = SD_MMC.open(path);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      files.push_back(entry.name());
    }
    entry = dir.openNextFile();
  }
  dir.close();
}

// ============================================================================
// APP PACKAGE MANAGEMENT
// ============================================================================

bool installAppPackage(const String& packagePath) {
  // Extract .swapp package (ZIP format)
  // For now, just copy to installed dir
  String fileName = packagePath.substring(packagePath.lastIndexOf('/') + 1);
  String appId = fileName.substring(0, fileName.lastIndexOf('.'));
  
  String destPath = INSTALLED_DIR + "/" + appId;
  lfsMkdir(destPath.c_str());
  
  // Copy package file
  if (!lfsCopyFile(packagePath.c_str(), (destPath + "/" + fileName).c_str())) {
    return false;
  }
  
  // Extract metadata (simplified)
  AppPackage pkg;
  pkg.id = appId;
  pkg.name = appId;
  pkg.installed = true;
  pkg.installPath = destPath;
  pkg.installTime = millis() / 1000;
  
  // Save to catalog
  saveAppPackage(pkg);
  
  return true;
}

bool uninstallAppPackage(const String& appId) {
  String appPath = INSTALLED_DIR + "/" + appId;
  
  // Remove recursively
  removeDirRecursive(appPath.c_str());
  
  // Remove from catalog
  removeAppPackage(appId);
  
  return true;
}

bool launchApp(const String& appId) {
  AppPackage* pkg = getAppPackage(appId);
  if (!pkg || !pkg->installed) return false;
  
  // Launch logic would go here
  // For now, just return true
  return true;
}

void listInstalledApps(std::vector<AppPackage>& apps) {
  File dir = LittleFS.open(INSTALLED_DIR);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (entry.isDirectory()) {
      AppPackage pkg;
      pkg.id = entry.name();
      pkg.name = entry.name();
      pkg.installed = true;
      pkg.installPath = INSTALLED_DIR + "/" + entry.name();
      apps.push_back(pkg);
    }
    entry = dir.openNextFile();
  }
  dir.close();
}

void listAvailableApps(std::vector<AppPackage>& apps) {
  File dir = LittleFS.open(CATALOG_DIR);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory() && entry.name().endsWith(".swapp")) {
      AppPackage pkg;
      pkg.id = entry.name().substring(0, entry.name().lastIndexOf('.'));
      pkg.name = pkg.id;
      pkg.size = entry.size();
      pkg.installed = false;
      apps.push_back(pkg);
    }
    entry = dir.openNextFile();
  }
  dir.close();
}

AppPackage* getAppPackage(const String& appId) {
  // Search in global appPackages array
  for (int i = 0; i < appPackageCount; i++) {
    if (appPackages[i].id == appId) {
      return &appPackages[i];
    }
  }
  return nullptr;
}

void saveAppPackage(const AppPackage& pkg) {
  if (appPackageCount < 20) {
    appPackages[appPackageCount] = pkg;
    appPackageCount++;
    saveAppPackages();
  }
}

void removeAppPackage(const String& appId) {
  for (int i = 0; i < appPackageCount; i++) {
    if (appPackages[i].id == appId) {
      for (int j = i; j < appPackageCount - 1; j++) {
        appPackages[j] = appPackages[j + 1];
      }
      appPackageCount--;
      saveAppPackages();
      break;
    }
  }
}

void saveAppPackages() {
  DynamicJsonDocument doc(4096);
  JsonArray arr = doc.to<JsonArray>();
  
  for (int i = 0; i < appPackageCount; i++) {
    JsonObject obj = arr.createNestedObject();
    obj["id"] = appPackages[i].id;
    obj["name"] = appPackages[i].name;
    obj["description"] = appPackages[i].description;
    obj["version"] = appPackages[i].version;
    obj["author"] = appPackages[i].author;
    obj["installed"] = appPackages[i].installed;
    obj["size"] = appPackages[i].installSize;
  }
  
  File f = LittleFS.open("/apps/packages.json", "w");
  if (f) {
    serializeJson(doc, f);
    f.close();
  }
}

void loadAppPackages() {
  File f = LittleFS.open("/apps/packages.json", "r");
  if (!f) return;
  
  DynamicJsonDocument doc(4096);
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  
  if (err) return;
  
  JsonArray arr = doc.as<JsonArray>();
  appPackageCount = 0;
  
  for (JsonObject obj : arr) {
    if (appPackageCount >= 20) break;
    
    appPackages[appPackageCount].id = obj["id"].as<String>();
    appPackages[appPackageCount].name = obj["name"].as<String>();
    appPackages[appPackageCount].description = obj["description"].as<String>();
    appPackages[appPackageCount].version = obj["version"].as<String>();
    appPackages[appPackageCount].author = obj["author"].as<String>();
    appPackages[appPackageCount].installed = obj["installed"].as<bool>();
    appPackages[appPackageCount].installSize = obj["size"].as<uint32_t>();
    appPackageCount++;
  }
}

void removeDirRecursive(const char* path) {
  File dir = LittleFS.open(path);
  if (!dir || !dir.isDirectory()) {
    LittleFS.remove(path);
    return;
  }
  
  File entry = dir.openNextFile();
  while (entry) {
    String fullPath = String(path) + "/" + entry.name();
    if (entry.isDirectory()) {
      removeDirRecursive(fullPath.c_str());
    } else {
      LittleFS.remove(fullPath.c_str());
    }
    entry = dir.openNextFile();
  }
  dir.close();
  LittleFS.rmdir(path);
}

// ============================================================================
// WALLPAPER MANAGEMENT
// ============================================================================

bool installWallpaper(const String& name, const String& sourcePath) {
  String destPath = WALLPAPERS_DIR + "/" + name + ".bin";
  
  // Copy file
  if (sourcePath.startsWith("/sdcard")) {
    // From SD
    if (!sdCopyFile(sourcePath.c_str(), destPath.c_str())) return false;
  } else {
    // From LittleFS
    if (!lfsCopyFile(sourcePath.c_str(), destPath.c_str())) return false;
  }
  
  // Add to wallpaper list
  WallpaperEntry entry;
  entry.name = name;
  entry.path = destPath;
  entry.previewColor = getDominantColor(destPath);
  entry.size = lfsGetFileSize(destPath.c_str());
  entry.isCustom = true;
  
  wallpapers[WALLPAPER_COUNT - 1] = entry; // Last slot for custom
  saveWallpaperIndex();
  
  return true;
}

bool removeWallpaper(const String& name) {
  String path = WALLPAPERS_DIR + "/" + name + ".bin";
  if (!LittleFS.exists(path)) return false;
  
  LittleFS.remove(path);
  
  // Remove from list
  for (int i = 0; i < WALLPAPER_COUNT; i++) {
    if (wallpapers[i].name == name && wallpapers[i].isCustom) {
      wallpapers[i] = {"", "", 0};
      saveWallpaperIndex();
      break;
    }
  }
  
  return true;
}

void listWallpapers(std::vector<WallpaperEntry>& wallpapersOut) {
  for (int i = 0; i < WALLPAPER_COUNT; i++) {
    if (wallpapers[i].name.length() > 0) {
      wallpapersOut.push_back(wallpapers[i]);
    }
  }
}

bool setActiveWallpaper(const String& name) {
  for (int i = 0; i < WALLPAPER_COUNT; i++) {
    if (wallpapers[i].name == name) {
      wallpaperIndex = i;
      saveWallpaperIndex();
      saveSettings();
      return true;
    }
  }
  return false;
}

String getActiveWallpaperPath() {
  return wallpapers[wallpaperIndex].path;
}

uint16_t getDominantColor(const String& path) {
  // Simplified - read first few pixels
  File f = LittleFS.open(path, "r");
  if (!f) return 0xFFFF;
  
  uint16_t color = 0;
  if (f.size() >= 2) {
    uint8_t msb = f.read();
    uint8_t lsb = f.read();
    color = (msb << 8) | lsb;
  }
  f.close();
  return color;
}

void saveWallpaperIndex() {
  File f = LittleFS.open(WALLPAPER_INDEX_FILE, "w");
  if (f) {
    f.write((uint8_t)wallpaperIndex);
    f.close();
  }
}

void loadWallpaperIndex() {
  File f = LittleFS.open(WALLPAPER_INDEX_FILE, "r");
  if (f) {
    wallpaperIndex = f.read();
    f.close();
  }
}

// ============================================================================
// FONT MANAGEMENT
// ============================================================================

bool installFont(const String& name, const String& sourcePath) {
  String destPath = FONTS_DIR + "/" + name + ".bin";
  
  if (sourcePath.startsWith("/sdcard")) {
    if (!sdCopyFile(sourcePath.c_str(), destPath.c_str())) return false;
  } else {
    if (!lfsCopyFile(sourcePath.c_str(), destPath.c_str())) return false;
  }
  
  return true;
}

bool removeFont(const String& name) {
  String path = FONTS_DIR + "/" + name + ".bin";
  return LittleFS.remove(path);
}

void listFonts(std::vector<String>& fonts) {
  File dir = LittleFS.open(FONTS_DIR);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory() && entry.name().endsWith(".bin")) {
      fonts.push_back(entry.name().substring(0, entry.name().lastIndexOf('.')));
    }
    entry = dir.openNextFile();
  }
  dir.close();
}

// ============================================================================
// SETTINGS PERSISTENCE (JSON)
// ============================================================================

bool saveSettingsJSON(const String& json) {
  File f = LittleFS.open(SETTINGS_FILE, "w");
  if (!f) return false;
  f.print(json);
  f.close();
  return true;
}

String loadSettingsJSON() {
  File f = LittleFS.open(SETTINGS_FILE, "r");
  if (!f) return "{}";
  String json = f.readString();
  f.close();
  return json;
}

bool saveSetting(const String& key, const String& value) {
  DynamicJsonDocument doc(2048);
  String current = loadSettingsJSON();
  DeserializationError err = deserializeJson(doc, current);
  if (!err) {
    doc[key] = value;
    return saveSettingsJSON(doc.as<String>());
  }
  return false;
}

String loadSetting(const String& key, const String& defaultValue) {
  DynamicJsonDocument doc(2048);
  String current = loadSettingsJSON();
  DeserializationError err = deserializeJson(doc, current);
  if (!err && doc.containsKey(key)) {
    return doc[key].as<String>();
  }
  return defaultValue;
}

bool saveSettingInt(const String& key, int value) {
  return saveSetting(key, String(value));
}

int loadSettingInt(const String& key, int defaultValue) {
  String val = loadSetting(key, "");
  return val.length() > 0 ? val.toInt() : defaultValue;
}

bool saveSettingBool(const String& key, bool value) {
  return saveSetting(key, value ? "true" : "false");
}

bool loadSettingBool(const String& key, bool defaultValue) {
  String val = loadSetting(key, "");
  if (val == "true") return true;
  if (val == "false") return false;
  return defaultValue;
}

// ============================================================================
// LOGGING
// ============================================================================

void logMessage(const String& level, const String& tag, const String& message) {
  String logFile = LOGS_DIR + "/log_" + getDateString() + ".log";
  
  File f = LittleFS.open(logFile.c_str(), "a");
  if (!f) return;
  
  struct tm timeinfo;
  getLocalTime(&timeinfo);
  
  char timestamp[32];
  snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02d %02d:%02d:%02d",
           timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
           timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  
  f.printf("[%s] [%s] [%s] %s\n", timestamp, level.c_str(), tag.c_str(), message.c_str());
  f.close();
}

void logInfo(const String& tag, const String& message) {
  logMessage("INFO", tag, message);
}

void logWarn(const String& tag, const String& message) {
  logMessage("WARN", tag, message);
}

void logError(const String& tag, const String& message) {
  logMessage("ERROR", tag, message);
}

void getLogs(uint32_t since, std::vector<LogEntry>& logs) {
  // Implementation would parse log files
}

void clearLogs() {
  File dir = LittleFS.open(LOGS_DIR);
  if (!dir || !dir.isDirectory()) return;
  
  File entry = dir.openNextFile();
  while (entry) {
    String path = LOGS_DIR + "/" + entry.name();
    LittleFS.remove(path.c_str());
    entry = dir.openNextFile();
  }
  dir.close();
}

String getDateString() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", 
             timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
    return String(buf);
  }
  return "unknown";
}

// ============================================================================
// BACKUP/RESTORE
// ============================================================================

bool backupToSD() {
  if (!sdmmcReady) return false;
  
  String backupDir = SD_BACKUP_DIR + "/backup_" + getDateString();
  sdMkdir(backupDir.c_str());
  
  // Backup settings
  String settings = loadSettingsJSON();
  sdWriteFile((backupDir + "/settings.json").c_str(), (uint8_t*)settings.c_str(), settings.length());
  
  // Backup apps catalog
  File srcDir = LittleFS.open(CATALOG_DIR);
  if (srcDir && srcDir.isDirectory()) {
    File entry = srcDir.openNextFile();
    while (entry) {
      if (!entry.isDirectory()) {
        String srcPath = CATALOG_DIR + "/" + entry.name();
        String dstPath = backupDir + "/apps/" + entry.name();
        sdMkdir((backupDir + "/apps").c_str());
        // Copy file (simplified)
      }
      entry = srcDir.openNextFile();
    }
  }
  
  return true;
}

bool restoreFromSD() {
  // Find latest backup and restore
  return false; // Not implemented
}

bool exportSettings(const String& path) {
  String json = loadSettingsJSON();
  if (path.startsWith("/sdcard")) {
    return sdWriteFile(path.c_str(), (uint8_t*)json.c_str(), json.length()) > 0;
  } else {
    return lfsWriteFile(path.c_str(), (uint8_t*)json.c_str(), json.length()) > 0;
  }
}

bool importSettings(const String& path) {
  String json;
  if (path.startsWith("/sdcard")) {
    json = sdReadFileString(path.c_str());
  } else {
    json = lfsReadFileString(path.c_str());
  }
  return saveSettingsJSON(json);
}

// ============================================================================
// STORAGE INFO
// ============================================================================

StorageInfo getStorageInfo() {
  StorageInfo info;
  
  if (littleFsReady) {
    info.lfsTotal = LittleFS.totalBytes();
    info.lfsUsed = LittleFS.usedBytes();
    info.lfsFree = info.lfsTotal - info.lfsUsed;
    info.lfsReady = true;
  }
  
  if (sdmmcReady) {
    info.sdTotal = SD_MMC.totalBytes();
    info.sdUsed = SD_MMC.usedBytes();
    info.sdFree = info.sdTotal - info.sdUsed;
    info.sdReady = true;
    info.sdType = SD_MMC.cardType() == CARD_MMC ? "MMC" : 
                  SD_MMC.cardType() == CARD_SD ? "SD" :
                  SD_MMC.cardType() == CARD_SDHC ? "SDHC" : "Unknown";
  }
  
  return info;
}

void printStorageInfo() {
  StorageInfo info = getStorageInfo();
  
  Serial.println("=== STORAGE INFO ===");
  if (info.lfsReady) {
    Serial.printf("LittleFS: %u KB / %u KB (Free: %u KB)\n", 
                  info.lfsUsed / 1024, info.lfsTotal / 1024, info.lfsFree / 1024);
  }
  if (info.sdReady) {
    Serial.printf("SD Card: %llu MB / %llu MB (Free: %llu MB) Type: %s\n",
                  info.sdUsed / (1024*1024), info.sdTotal / (1024*1024), 
                  info.sdFree / (1024*1024), info.sdType.c_str());
  }
}

// ============================================================================
// FILE UTILITIES
// ============================================================================

FileType getFileType(const String& path) {
  String ext = getFileExtension(path);
  if (ext == "swapp") return FileType::APP_PACKAGE;
  if (ext == "bin" && path.indexOf(WALLPAPERS_DIR) >= 0) return FileType::WALLPAPER;
  if (ext == "bin" && path.indexOf(FONTS_DIR) >= 0) return FileType::FONT;
  if (ext == "log") return FileType::LOG;
  if (ext == "json") return FileType::SETTINGS;
  if (ext == "jpg" || ext == "png" || ext == "bmp") return FileType::IMAGE;
  if (ext == "wav" || ext == "mp3") return FileType::AUDIO;
  if (ext == "dat") return FileType::DATA;
  return FileType::UNKNOWN;
}

String getFileExtension(const String& path) {
  int dot = path.lastIndexOf('.');
  if (dot >= 0) return path.substring(dot + 1);
  return "";
}

bool isValidAppPackage(const String& path) {
  // Check if it's a valid .swapp file
  return getFileType(path) == FileType::APP_PACKAGE;
}

bool verifyFileIntegrity(const String& path, const String& expectedHash) {
  // Calculate SHA256 and compare
  // Not implemented
  return true;
}

// ============================================================================
// MISSING LOAD FUNCTIONS (called from main.ino)
// ============================================================================

void loadTamagotchi() {
  // Load tamagotchi state from LittleFS
  String json = loadSetting("tamagotchi", "{}");
  DynamicJsonDocument doc(512);
  DeserializationError err = deserializeJson(doc, json);
  if (!err) {
    petHunger = doc["hunger"] | 75;
    petHappiness = doc["happiness"] | 75;
    petEnergy = doc["energy"] | 80;
    petCleanliness = doc["cleanliness"] | 80;
    lastPetUpdate = doc["lastUpdate"] | 0;
  }
  Serial.println("[STORAGE] Tamagotchi state loaded");
}

void saveTamagotchi() {
  // Save tamagotchi state to LittleFS
  DynamicJsonDocument doc(512);
  doc["hunger"] = petHunger;
  doc["happiness"] = petHappiness;
  doc["energy"] = petEnergy;
  doc["cleanliness"] = petCleanliness;
  doc["lastUpdate"] = lastPetUpdate;
  String json;
  serializeJson(doc, json);
  saveSetting("tamagotchi", json);
}

void loadNotes() {
  // Load user notes from LittleFS
  String json = loadSetting("notes", "[]");
  DynamicJsonDocument doc(2048);
  DeserializationError err = deserializeJson(doc, json);
  if (!err) {
    JsonArray arr = doc.as<JsonArray>();
    for (size_t i = 0; i < arr.size() && i < NOTE_COUNT; i++) {
      userNotes[i] = arr[i].as<String>();
    }
  }
  Serial.println("[STORAGE] Notes loaded");
}

void saveNotes() {
  // Save user notes to LittleFS
  DynamicJsonDocument doc(2048);
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < NOTE_COUNT; i++) {
    arr.add(userNotes[i]);
  }
  String json;
  serializeJson(doc, json);
  saveSetting("notes", json);
}

void loadWallpapers() {
  // Load custom wallpapers from LittleFS
  // The built-in wallpapers are already defined in core.cpp
  // This would scan for custom wallpapers in /wallpapers directory
  std::vector<String> files;
  lfsListDir(WALLPAPERS_DIR, files);
  
  int customStart = 8; // Built-in wallpapers use indices 0-8
  for (const String& file : files) {
    if (file.endsWith(".bin") && customStart < WALLPAPER_COUNT) {
      String name = file.substring(0, file.lastIndexOf('.'));
      wallpapers[customStart].name = name;
      wallpapers[customStart].path = WALLPAPERS_DIR + "/" + file;
      wallpapers[customStart].previewColor = getDominantColor(wallpapers[customStart].path);
      wallpapers[customStart].isCustom = true;
      customStart++;
    }
  }
  Serial.println("[STORAGE] Wallpapers loaded");
}

void loadAppPackages() {
  // Already implemented - loads from /apps/packages.json
  File f = LittleFS.open("/apps/packages.json", "r");
  if (!f) return;
  
  DynamicJsonDocument doc(4096);
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  
  if (err) return;
  
  JsonArray arr = doc.as<JsonArray>();
  appPackageCount = 0;
  
  for (JsonObject obj : arr) {
    if (appPackageCount >= 20) break;
    
    appPackages[appPackageCount].id = obj["id"].as<String>();
    appPackages[appPackageCount].name = obj["name"].as<String>();
    appPackages[appPackageCount].description = obj["description"].as<String>();
    appPackages[appPackageCount].version = obj["version"].as<String>();
    appPackages[appPackageCount].author = obj["author"].as<String>();
    appPackages[appPackageCount].entryPoint = obj["entryPoint"].as<String>();
    appPackages[appPackageCount].size = obj["size"] | 0;
    appPackages[appPackageCount].installed = obj["installed"] | false;
    appPackageCount++;
  }
  Serial.println("[STORAGE] App packages loaded");
}