#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include "../core.h"
#include <LittleFS.h>
#include <SD_MMC.h>

// ============================================================================
// STORAGE MANAGER - LittleFS + TF Card (SDMMC)
// ============================================================================

// Storage paths
#define LITTLEFS_ROOT       "/"
#define APPS_DIR            "/apps"
#define CATALOG_DIR         "/apps/catalog"
#define INSTALLED_DIR       "/apps/installed"
#define FONTS_DIR           "/fonts"
#define WALLPAPERS_DIR      "/wallpapers"
#define LOGS_DIR            "/logs"
#define SETTINGS_FILE       "/settings.json"
#define WALLPAPER_INDEX_FILE "/wallpaper_idx.dat"

#define SD_ROOT             "/sdcard"
#define SD_APPS_DIR         "/sdcard/apps"
#define SD_MEDIA_DIR        "/sdcard/media"
#define SD_LOGS_DIR         "/sdcard/logs"
#define SD_BACKUP_DIR       "/sdcard/backup"

// File types
enum class FileType : uint8_t {
  UNKNOWN = 0,
  APP_PACKAGE = 1,      // .swapp
  WALLPAPER = 2,        // .bin (raw RGB565)
  FONT = 3,             // .bin (font data)
  LOG = 4,              // .log
  SETTINGS = 5,         // .json
  IMAGE = 6,            // .jpg/.png
  AUDIO = 7,            // .wav/.mp3
  DATA = 8              // .dat
};

// App package structure
struct AppPackage {
  String id;
  String name;
  String version;
  String author;
  String description;
  String entryPoint;    // main file
  String iconPath;      // icon file
  uint32_t size = 0;
  bool installed = false;
  String installPath;
  uint32_t installTime = 0;
};

// Wallpaper entry
struct WallpaperEntry {
  String name;
  String path;          // LittleFS or SD path
  uint16_t previewColor; // Dominant color for preview
  uint32_t size = 0;
  bool isCustom = false;
};

// Storage info
struct StorageInfo {
  // LittleFS
  uint32_t lfsTotal = 0;
  uint32_t lfsUsed = 0;
  uint32_t lfsFree = 0;
  bool lfsReady = false;
  
  // SD Card
  uint64_t sdTotal = 0;
  uint64_t sdUsed = 0;
  uint64_t sdFree = 0;
  bool sdReady = false;
  String sdType = "Unknown";
};

// Log entry
struct LogEntry {
  uint32_t timestamp;
  String level;   // INFO, WARN, ERROR
  String tag;
  String message;
};

// ============================================================================
// STORAGE MANAGER FUNCTIONS
// ============================================================================

// Initialize storage systems
bool initStorageManager();

// LittleFS operations
bool lfsFormat();
bool lfsExists(const char* path);
bool lfsMkdir(const char* path);
bool lfsRemove(const char* path);
bool lfsRename(const char* from, const char* to);
File lfsOpen(const char* path, const char* mode = "r");
size_t lfsWriteFile(const char* path, const uint8_t* data, size_t len);
size_t lfsReadFile(const char* path, uint8_t* buffer, size_t maxLen);
String lfsReadFileString(const char* path);
bool lfsCopyFile(const char* src, const char* dst);
uint32_t lfsGetFileSize(const char* path);
void lfsListDir(const char* path, std::vector<String>& files);
uint32_t lfsGetDirSize(const char* path);

// SD Card operations
bool sdInit();
bool sdExists(const char* path);
bool sdMkdir(const char* path);
bool sdRemove(const char* path);
File sdOpen(const char* path, const char* mode = "r");
size_t sdWriteFile(const char* path, const uint8_t* data, size_t len);
size_t sdReadFile(const char* path, uint8_t* buffer, size_t maxLen);
String sdReadFileString(const char* path);
bool sdCopyFile(const char* src, const char* dst);
uint64_t sdGetFileSize(const char* path);
void sdListDir(const char* path, std::vector<String>& files);

// App package management
bool installAppPackage(const String& packagePath);
bool uninstallAppPackage(const String& appId);
bool launchApp(const String& appId);
void listInstalledApps(std::vector<AppPackage>& apps);
void listAvailableApps(std::vector<AppPackage>& apps);
AppPackage* getAppPackage(const String& appId);

// Wallpaper management
bool installWallpaper(const String& name, const String& sourcePath);
bool removeWallpaper(const String& name);
void listWallpapers(std::vector<WallpaperEntry>& wallpapers);
bool setActiveWallpaper(const String& name);
String getActiveWallpaperPath();

// Font management
bool installFont(const String& name, const String& sourcePath);
bool removeFont(const String& name);
void listFonts(std::vector<String>& fonts);

// Settings persistence (JSON)
bool saveSettingsJSON(const String& json);
String loadSettingsJSON();
bool saveSetting(const String& key, const String& value);
String loadSetting(const String& key, const String& defaultValue = "");
bool saveSettingInt(const String& key, int value);
int loadSettingInt(const String& key, int defaultValue = 0);
bool saveSettingBool(const String& key, bool value);
bool loadSettingBool(const String& key, bool defaultValue = false);

// Logging
void logMessage(const String& level, const String& tag, const String& message);
void logInfo(const String& tag, const String& message);
void logWarn(const String& tag, const String& message);
void logError(const String& tag, const String& message);
void getLogs(uint32_t since, std::vector<LogEntry>& logs);
void clearLogs();

// Backup/Restore
bool backupToSD();
bool restoreFromSD();
bool exportSettings(const String& path);
bool importSettings(const String& path);

// Storage info
StorageInfo getStorageInfo();
void printStorageInfo();

// File utilities
FileType getFileType(const String& path);
String getFileExtension(const String& path);
bool isValidAppPackage(const String& path);
bool verifyFileIntegrity(const String& path, const String& expectedHash);

// Missing load/save functions (called from main.ino)
void loadTamagotchi();
void saveTamagotchi();
void loadNotes();
void saveNotes();
void loadWallpapers();
void loadAppPackages();

#endif // STORAGE_MANAGER_H