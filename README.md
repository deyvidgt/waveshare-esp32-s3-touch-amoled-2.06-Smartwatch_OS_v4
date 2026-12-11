# Smartwatch OS v4

Firmware for the Waveshare ESP32-S3 Touch AMOLED 2.06 with CO5300 QSPI display.

## Build

Install Arduino CLI, ESP32 core 4.0.0 from Espressif's package index, and these libraries:

- GFX Library for Arduino
- OpenFontRender
- ArduinoJson
- SensorLib 0.3.1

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

Push a version tag such as `v4.1.18`. GitHub Actions builds the firmware and Android Companion APK and attaches them with `littlefs.bin`, `roboto.ttf`, and the Roboto license to the Release. The watch checks the latest Release from Settings.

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

## Boas-vindas, audio e sensores

Na primeira inicializacao, o relogio abre a tela de boas-vindas e pede um nome. Ele fica salvo em Preferences/NVS e pode ser alterado em **Configuracoes**. Com um nome salvo, a tela oferece os botoes para editar ou abrir o mostrador.

Na terceira pagina do menu:

- **Bleep Mixer** usa o codec ES8311 e o I2S integrado para tocar quatro tons. O volume acompanha a configuracao de som.
- **GPS Viewer** le sentencas NMEA a 9600 baud de um receptor GPS externo: conecte o TX do receptor ao GPIO44 e compartilhe o GND. A tela mostra a ausencia de fix em vez de coordenadas simuladas.
- **Satelites** mostra os satelites recebidos em sentencas NMEA GSV, com identificador, elevacao, azimute e intensidade do sinal; permite paginar a lista. Precisa de um receptor GPS que envie GSV. Alimente o receptor conforme as especificacoes dele.
- **Scanner I2C** procura dispositivos nos enderecos `0x08` a `0x77` pelo barramento da placa (SDA GPIO15, SCL GPIO14); toque em **REESCANEAR** para repetir.

Em **Configuracoes**, use o atalho **ENERG** para ajustar o brilho, ativar Economia (limita o brilho sem alterar o valor salvo), ligar/desligar AOD e configurar o timeout da tela entre 5 e 60 segundos. **VISUAL** permite escolher entre seis cores de destaque, tres estilos de mostrador (painel, minimalista e analogico) e as fontes instaladas; as escolhas ficam salvas. Os atalhos **SOM**, **HORA** e **ALERT** abrem os controles de audio, relogio e notificacoes; **Sobre** mostra a versao instalada do firmware. Em **Hora**, a data, hora e fuso podem ser ajustados manualmente; a sincronizacao NTP requer Wi-Fi conectado. Sem um RTC com bateria, o ajuste manual nao sobrevive a uma perda completa de energia.

## Loja de aplicativos (primeira etapa)

A quarta pagina do menu abre **Loja de Apps** e **Apps Instalados**. Os pacotes locais ficam em `data/apps/catalog/`; instalar copia o manifesto para `/apps/installed/` no LittleFS e desinstalar remove essa copia. O firmware valida a API e o identificador antes da instalacao. Pacotes `builtin` aceitam somente alvos explicitamente permitidos; pacotes `card` exibem texto sem executar codigo.

O catalogo remoto usa `data/apps/catalog/index.json` no GitHub. Ao abrir a Loja com Wi-Fi conectado, o firmware baixa os manifestos HTTPS permitidos para `/apps/catalog/` e valida API 1, identificador e tipo antes de usar. O app Companion pode enviar SSID e senha ao relogio por BLE; as credenciais ficam salvas no NVS. Os tres pacotes atuais continuam como `builtin` seguros e chamam funcionalidades ja presentes no firmware; o sistema nao baixa nem executa binarios arbitrarios. Regravar `littlefs.bin` substitui os dados existentes, incluindo os pacotes instalados.

Em **Visual** existem oito variaçoes de mostrador digital e analogico. A tela **Wallpapers** oferece nove temas gerados no firmware e aplica o tema selecionado ao mostrador.

A Loja tambem aceita pacotes `theme` e `font`. Temas usam uma cor de destaque e um wallpaper definidos no manifesto; fontes baixam apenas um arquivo `.ttf` HTTPS validado (limite de 2 MiB) para `/fonts/downloaded-font.ttf`. O catalogo inclui exemplos de Tema Neon, Tema Oceano e Fonte Roboto. Ao desinstalar uma fonte, o firmware volta a usar a fonte GFX padrao se estiver usando o pacote removido.

## Bloco de notas

O app **Notas** permite criar e editar ate oito notas de texto (120 caracteres cada), com teclado na tela, acentos, exclusao e salvamento no NVS do relogio. As notas permanecem apos reiniciar o firmware.

## Jogos

A quinta pagina do menu inclui **Snake**, **2048** e **Tamagochi**. Snake usa as setas na tela; 2048 usa os botoes direcionais. Ambos permitem reiniciar e guardam o recorde. No Tamagochi, os botoes alimentam, brincam, colocam para dormir ou limpam o bichinho; os quatro indicadores e o estado atual ficam salvos. As necessidades diminuem gradualmente enquanto o firmware esta ligado.

A oitava pagina adiciona **Dados D6/D12/D20**, **Breakout** e **Gerador de Senhas**. Breakout tem raquete controlada por toque, pausa, reinicio, pontuacao e vidas. O gerador permite senhas de 6 a 32 caracteres e selecionar maiusculas, minusculas, numeros e simbolos; usa o gerador criptografico do ESP32 e nao salva a senha gerada.

A nona pagina, **Sistema**, inclui um gerenciador GPIO somente para consulta, o monitor de tarefas FreeRTOS, o estado dos servicos (BLE, Wi-Fi, OTA, LittleFS, I2C/IMU, GPS e audio) e um visualizador da placa. O mapa mostra GPIO 4-8 e 11-12 para o display QSPI, GPIO 14/15 para I2C, GPIO 43/44 para GPS e GPIO 16/40-42/45-46 para audio. Os GPIOs nao sao reconfigurados nem acionados pela tela; os niveis eletricos dos sinais QSPI/I2C nao sao medidos. O visualizador pode executar a varredura I2C sob demanda.

## Controle e sincronizacao com Android

A sétima pagina do menu contém **Agenda** e **Notificacoes**; a sexta contém o **Air Mouse**. O app Android em `phone-companion/` conecta ao serviço BLE do relógio e precisa permanecer ativo (aviso permanente) para sincronizar a agenda, encaminhar notificações e receber o comando **LOCALIZAR TELEFONE**. No Android, conceda acesso a notificações nas configurações do sistema e a agenda no app; a sincronização manual envia os próximos cinco eventos dos sete dias seguintes. Notificações podem conter texto privado e são transmitidas ao relógio por Bluetooth.

Na tela **Player BT / Midia**, o relógio envia comandos Bluetooth HID de volume, faixa anterior/próxima e reproduzir/pausar. Para controlar o telefone, pareie também **Smartwatch_OS_V4** nas configurações Bluetooth como dispositivo HID. **FOTO / OBTURADOR** envia Volume+; deixe o app Camera aberto, pois o suporte a esse atalho depende do telefone e do app de câmera. **LOCALIZAR TELEFONE** faz o app Companion tocar e vibrar; mantenha o relógio conectado e use **Parar alerta do telefone** no app para silenciar. A integração complementar é Android; o iOS pode aceitar comandos HID, mas não recebe agenda/notificações nem o alerta do Companion.

O **Air Mouse** usa o giroscópio QMI8658 integrado e Bluetooth HID. Use **INICIAR** para controlar o cursor com o movimento do pulso; **-** e **+** ajustam a sensibilidade e os botões na tela enviam cliques. O pareamento HID e a calibração dos eixos devem ser verificados no dispositivo host.
