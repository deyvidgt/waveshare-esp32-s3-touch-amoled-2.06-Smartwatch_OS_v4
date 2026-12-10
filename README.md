# Smartwatch OS v4

Firmware for the Waveshare ESP32-S3 Touch AMOLED 2.06 with CO5300 QSPI display.

## Build

Install Arduino CLI, the `esp32:esp32` core, and these libraries:

- GFX Library for Arduino
- OpenFontRender
- ArduinoJson

Compile using the 32 MB OTA partition:

```powershell
arduino-cli compile --fqbn "esp32:esp32:waveshare_esp32_s3_touch_amoled_206:PartitionScheme=default_32MB,PSRAM=enabled,FlashMode=qio" --build-property upload.maximum_size=13107200 Smartwatch_OS_v4_Hardware_CO5300_QSPI
```

The board package's default upload-size limit is too small for this firmware, so the build command explicitly sets the 12.5 MiB OTA application limit. Keep the matching 32 MB OTA partition selected when flashing.

## GitHub OTA releases

Push a version tag such as `v4.1.2`. GitHub Actions builds the firmware and attaches `Smartwatch_OS_v4_Hardware_CO5300_QSPI.bin` to the Release. The watch checks the latest Release from Settings.

If publishing under another GitHub owner or repository, update `GITHUB_OWNER` and `GITHUB_REPOSITORY` in the sketch.

Optional TrueType fonts can be stored in LittleFS at `/fonts/roboto.ttf`.
