# Smartwatch OS v4

Firmware for the Waveshare ESP32-S3 Touch AMOLED 2.06 with CO5300 QSPI display.

## Build

Install Arduino CLI, ESP32 core 4.0.0 from Espressif's package index, and these libraries:

- GFX Library for Arduino
- OpenFontRender
- ArduinoJson

```powershell
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@4.0.0 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

Compile using the 32 MB OTA partition:

```powershell
arduino-cli compile --fqbn "esp32:esp32:waveshare_esp32_s3_touch_amoled_206:PartitionScheme=default_32MB,PSRAM=enabled,FlashMode=qio" --build-property upload.maximum_size=13107200 Smartwatch_OS_v4_Hardware_CO5300_QSPI
```

The board package's default upload-size limit is too small for this firmware, so the build command explicitly sets the 12.5 MiB OTA application limit. Keep the matching 32 MB OTA partition selected when flashing.

## GitHub OTA releases

Push a version tag such as `v4.1.8`. GitHub Actions builds the firmware and attaches `Smartwatch_OS_v4_Hardware_CO5300_QSPI.bin`, `littlefs.bin`, `roboto.ttf`, and the Roboto license to the Release. The watch checks the latest Release from Settings.

If publishing under another GitHub owner or repository, update `GITHUB_OWNER` and `GITHUB_REPOSITORY` in the sketch.

### Fontes TTF

Em Configuracoes, toque no lado esquerdo/direito da linha **Fonte** para escolher. O firmware procura os arquivos abaixo no LittleFS:

| Fonte | Caminho |
| --- | --- |
| Roboto | `/fonts/roboto.ttf` |
| Segoe UI | `/fonts/segoeui.ttf` |
| Comic Sans MS | `/fonts/comic_sans_ms.ttf` |
| Arial | `/fonts/arial.ttf` |
| Times New Roman | `/fonts/times_new_roman.ttf` |
| Elephant | `/fonts/elephant.ttf` |
| MiSans | `/fonts/misans.ttf` |

Roboto esta incluido em `data/fonts/roboto.ttf` sob SIL Open Font License 1.1; veja `licenses/Roboto-OFL.txt`. A Release tambem inclui o TTF e uma imagem LittleFS (`littlefs.bin`) com a fonte. Para gravar a imagem via USB no esquema `default_32MB`, use o offset LittleFS da particao:

```powershell
esptool --chip esp32s3 --port COMx write-flash 0x1910000 littlefs.bin
```

Isso substitui os dados existentes no LittleFS. Para usar as outras fontes, adicione os TTF licenciados correspondentes em `data/fonts/` e gere/grave novamente a imagem. A fonte selecionada e aplicada a todo o texto enviado pelo canvas; se o TTF estiver ausente ou invalido, o firmware usa a fonte GFX padrao e mostra o estado nas Configuracoes. Arial, Segoe UI, Comic Sans MS, Times New Roman e Elephant sao proprietarias; obtenha-as de uma instalacao licenciada e respeite os termos de uso. Verifique tambem a licenca de redistribuicao de MiSans antes de incluir o arquivo.
