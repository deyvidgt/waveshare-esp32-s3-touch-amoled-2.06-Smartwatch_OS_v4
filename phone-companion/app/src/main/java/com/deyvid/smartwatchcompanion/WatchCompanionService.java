package com.deyvid.smartwatchcompanion;

import android.Manifest;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothStatusCodes;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.media.AudioManager;
import android.media.ToneGenerator;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.speech.RecognizerIntent;
import android.speech.SpeechRecognizer;
import android.speech.RecognitionListener;

import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Locale;
import java.util.Queue;
import java.util.UUID;

public final class WatchCompanionService extends Service {
    public static final String ACTION_CONNECT = "com.deyvid.smartwatchcompanion.CONNECT";
    public static final String ACTION_SEND_LINES = "com.deyvid.smartwatchcompanion.SEND_LINES";
    public static final String ACTION_SEND_LINE = "com.deyvid.smartwatchcompanion.SEND_LINE";
    public static final String ACTION_STOP_ALARM = "com.deyvid.smartwatchcompanion.STOP_ALARM";
    public static final String ACTION_DISCONNECT = "com.deyvid.smartwatchcompanion.DISCONNECT";
    public static final String EXTRA_DEVICE_ADDRESS = "device_address";
    public static final String EXTRA_LINES = "lines";
    public static final String EXTRA_LINE = "line";

    private static final String CHANNEL_ID = "watch_connection";
    private static final int NOTIFICATION_ID = 41;
    private static final UUID UART_SERVICE =
            UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID UART_RX =
            UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID UART_TX =
            UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e");
    private static final UUID CCCD =
            UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Queue<String> pendingLines = new ArrayDeque<>();
    private final Queue<byte[]> writeQueue = new ArrayDeque<>();
    private final StringBuilder incomingLine = new StringBuilder();
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic rxCharacteristic;
    private BluetoothGattCharacteristic txCharacteristic;
    private String deviceAddress;
    private boolean writeInFlight;
    private boolean notificationsEnabled;
    private ToneGenerator toneGenerator;
    private Vibrator vibrator;
    private Runnable alarmRunnable;

    @Override
    public void onCreate() {
        super.onCreate();
        createNotificationChannel();
        vibrator = (Vibrator) getSystemService(VIBRATOR_SERVICE);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        startForeground(NOTIFICATION_ID, buildNotification("Aguardando relogio"));
        if (intent == null || intent.getAction() == null) return START_STICKY;

        switch (intent.getAction()) {
            case ACTION_CONNECT:
                deviceAddress = intent.getStringExtra(EXTRA_DEVICE_ADDRESS);
                connectToWatch();
                break;
            case ACTION_SEND_LINES:
                ArrayList<String> lines =
                        intent.getStringArrayListExtra(EXTRA_LINES);
                if (lines != null) {
                    for (String line : lines) sendLine(line);
                }
                break;
            case ACTION_SEND_LINE:
                sendLine(intent.getStringExtra(EXTRA_LINE));
                break;
            case ACTION_STOP_ALARM:
                stopFindPhoneAlarm();
                break;
            case ACTION_DISCONNECT:
                disconnectFromWatch();
                stopFindPhoneAlarm();
                stopForeground(STOP_FOREGROUND_REMOVE);
                stopSelf();
                break;
            default:
                break;
        }
        return START_STICKY;
    }

    private void connectToWatch() {
        if (deviceAddress == null || deviceAddress.isEmpty()) {
            updateNotification("Endereco do relogio ausente");
            return;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S &&
                checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)
                        != PackageManager.PERMISSION_GRANTED) {
            updateNotification("Permissao Bluetooth necessaria");
            return;
        }
        BluetoothManager manager =
                (BluetoothManager) getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter adapter = manager == null ? null : manager.getAdapter();
        if (adapter == null) {
            updateNotification("Bluetooth indisponivel");
            return;
        }
        try {
            BluetoothDevice device = adapter.getRemoteDevice(deviceAddress);
            if (gatt != null) {
                gatt.close();
                gatt = null;
            }
            notificationsEnabled = false;
            rxCharacteristic = null;
            txCharacteristic = null;
            updateNotification("Conectando ao relogio");
            gatt = device.connectGatt(this, false, gattCallback,
                    BluetoothDevice.TRANSPORT_LE);
        } catch (IllegalArgumentException | SecurityException exception) {
            updateNotification("Falha Bluetooth: " + exception.getMessage());
        }
    }

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override
        public void onConnectionStateChange(
                BluetoothGatt callbackGatt, int status, int newState) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                updateNotification("Conectado; localizando servicos");
                callbackGatt.discoverServices();
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                synchronized (WatchCompanionService.this) {
                    if (gatt == callbackGatt) {
                        gatt = null;
                        rxCharacteristic = null;
                        txCharacteristic = null;
                        notificationsEnabled = false;
                        writeInFlight = false;
                        writeQueue.clear();
                    }
                }
                callbackGatt.close();
                updateNotification("Relogio desconectado; tentando reconectar");
                handler.postDelayed(() -> {
                    if (deviceAddress != null && gatt == null) connectToWatch();
                }, 3000);
            }
        }

        @Override
        public void onServicesDiscovered(BluetoothGatt callbackGatt, int status) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                updateNotification("Falha ao localizar o servico BLE");
                return;
            }
            BluetoothGattService service = callbackGatt.getService(UART_SERVICE);
            if (service == null) {
                updateNotification("Firmware sem servico Companion");
                return;
            }
            rxCharacteristic = service.getCharacteristic(UART_RX);
            txCharacteristic = service.getCharacteristic(UART_TX);
            if (rxCharacteristic == null || txCharacteristic == null) {
                updateNotification("Caracteristicas BLE incompletas");
                return;
            }
            if (!callbackGatt.setCharacteristicNotification(txCharacteristic, true)) {
                updateNotification("Falha ao habilitar notificacoes BLE");
                return;
            }
            BluetoothGattDescriptor descriptor = txCharacteristic.getDescriptor(CCCD);
            if (descriptor == null) {
                updateNotification("Descriptor de notificacao ausente");
                return;
            }
            if (Build.VERSION.SDK_INT >= 33) {
                int result = callbackGatt.writeDescriptor(
                        descriptor, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                if (result != BluetoothStatusCodes.SUCCESS) {
                    updateNotification("Falha ao configurar notificacoes BLE");
                }
            } else {
                descriptor.setValue(BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                if (!callbackGatt.writeDescriptor(descriptor)) {
                    updateNotification("Falha ao configurar notificacoes BLE");
                }
            }
        }

        @Override
        public void onDescriptorWrite(
                BluetoothGatt callbackGatt,
                BluetoothGattDescriptor descriptor,
                int status) {
            if (!CCCD.equals(descriptor.getUuid())) return;
            if (status == BluetoothGatt.GATT_SUCCESS) {
                notificationsEnabled = true;
                updateNotification("Conectado ao Smartwatch OS");
                sendLine("APP|HELLO\n");
                flushPendingLines();
            } else {
                updateNotification("Nao foi possivel ativar notificacoes BLE");
            }
        }

        @Override
        public void onCharacteristicWrite(
                BluetoothGatt callbackGatt,
                BluetoothGattCharacteristic characteristic,
                int status) {
            synchronized (WatchCompanionService.this) {
                writeInFlight = false;
                if (status != BluetoothGatt.GATT_SUCCESS) {
                    updateNotification("Erro ao enviar dados ao relogio");
                }
                writeNextLocked();
            }
        }

        @Override
        public void onCharacteristicChanged(
                BluetoothGatt callbackGatt,
                BluetoothGattCharacteristic characteristic,
                byte[] value) {
            if (UART_TX.equals(characteristic.getUuid())) handleIncoming(value);
        }

        @Override
        @SuppressWarnings("deprecation")
        public void onCharacteristicChanged(
                BluetoothGatt callbackGatt,
                BluetoothGattCharacteristic characteristic) {
            byte[] value = characteristic.getValue();
            if (value != null) onCharacteristicChanged(callbackGatt, characteristic, value);
        }
    };

    private void handleIncoming(byte[] value) {
        for (byte item : value) {
            char character = (char) (item & 0xff);
            if (character == '\r') continue;
            if (character == '\n') {
                String line;
                synchronized (incomingLine) {
                    line = incomingLine.toString();
                    incomingLine.setLength(0);
                }
                handleCommand(line);
            } else {
                synchronized (incomingLine) {
                    if (incomingLine.length() < 280) incomingLine.append(character);
                    else incomingLine.setLength(0);
                }
            }
        }
    }

    private void handleCommand(String line) {
        if ("CMD|FIND".equals(line)) {
            startFindPhoneAlarm();
        } else if ("CMD|STOP_FIND".equals(line)) {
            stopFindPhoneAlarm();
        } else if ("CMD|VOICE".equals(line)) {
            startVoiceRecognition();
        } else if (line.startsWith("CMD|TUNE|")) {
            String freqStr = line.substring(9).trim();
            try {
                float freq = Float.parseFloat(freqStr);
                playTunerTone(freq);
            } catch (NumberFormatException ignored) {}
        }
    }

    private void sendLine(String line) {
        if (line == null || line.isEmpty()) return;
        synchronized (this) {
            if (!notificationsEnabled || rxCharacteristic == null || gatt == null) {
                if (pendingLines.size() >= 80) pendingLines.poll();
                pendingLines.offer(line.endsWith("\n") ? line : line + "\n");
                return;
            }
            byte[] bytes = line.getBytes(StandardCharsets.UTF_8);
            for (int offset = 0; offset < bytes.length; offset += 20) {
                int length = Math.min(20, bytes.length - offset);
                byte[] packet = new byte[length];
                System.arraycopy(bytes, offset, packet, 0, length);
                writeQueue.offer(packet);
            }
            writeNextLocked();
        }
    }

    private void flushPendingLines() {
        synchronized (this) {
            while (!pendingLines.isEmpty()) {
                String line = pendingLines.poll();
                if (line != null) {
                    byte[] bytes = line.getBytes(StandardCharsets.UTF_8);
                    for (int offset = 0; offset < bytes.length; offset += 20) {
                        int length = Math.min(20, bytes.length - offset);
                        byte[] packet = new byte[length];
                        System.arraycopy(bytes, offset, packet, 0, length);
                        writeQueue.offer(packet);
                    }
                }
            }
            writeNextLocked();
        }
    }

    private void writeNextLocked() {
        if (writeInFlight || writeQueue.isEmpty() ||
                rxCharacteristic == null || gatt == null) return;
        byte[] packet = writeQueue.poll();
        writeInFlight = true;
        boolean accepted;
        if (Build.VERSION.SDK_INT >= 33) {
            int result = gatt.writeCharacteristic(
                    rxCharacteristic,
                    packet,
                    BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
            accepted = result == BluetoothStatusCodes.SUCCESS;
        } else {
            rxCharacteristic.setWriteType(
                    BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
            rxCharacteristic.setValue(packet);
            accepted = gatt.writeCharacteristic(rxCharacteristic);
        }
        if (!accepted) {
            writeInFlight = false;
            writeQueue.add(packet);
            handler.postDelayed(() -> {
                synchronized (WatchCompanionService.this) {
                    writeNextLocked();
                }
            }, 100);
        }
    }

    public static String encodeField(String value, int maxEncodedLength) {
        if (value == null) return "";
        byte[] bytes = value.getBytes(StandardCharsets.UTF_8);
        StringBuilder encoded = new StringBuilder();
        for (byte raw : bytes) {
            int current = raw & 0xff;
            boolean safe = (current >= 'a' && current <= 'z') ||
                    (current >= 'A' && current <= 'Z') ||
                    (current >= '0' && current <= '9') ||
                    current == '-' || current == '_' ||
                    current == '.' || current == '~';
            int encodedLength = safe ? 1 : 3;
            if (encoded.length() + encodedLength > maxEncodedLength) break;
            if (safe) encoded.append((char) current);
            else encoded.append(String.format(Locale.US, "%%%02X", current));
        }
        return encoded.toString();
    }

    private SpeechRecognizer speechRecognizer;
    private android.media.AudioTrack audioTrack;
    private Runnable tunerRunnable;

    private void startVoiceRecognition() {
        handler.post(() -> {
            if (speechRecognizer != null) {
                try {
                    speechRecognizer.destroy();
                } catch (Exception ignored) {}
                speechRecognizer = null;
            }
            if (!SpeechRecognizer.isRecognitionAvailable(this)) {
                sendLine("VOICE|Reconhecimento indisponivel\n");
                return;
            }
            speechRecognizer = SpeechRecognizer.createSpeechRecognizer(this);
            speechRecognizer.setRecognitionListener(new RecognitionListener() {
                @Override public void onReadyForSpeech(Bundle params) {
                    updateNotification("Ouvindo comando de voz...");
                    sendLine("VOICE|Ouvindo...\n");
                }
                @Override public void onBeginningOfSpeech() {}
                @Override public void onRmsChanged(float rmsdB) {}
                @Override public void onBufferReceived(byte[] buffer) {}
                @Override public void onEndOfSpeech() {}
                @Override public void onError(int error) {
                    updateNotification("Erro no reconhecimento de voz");
                    sendLine("VOICE|Erro no reconhecimento\n");
                }
                @Override public void onResults(Bundle results) {
                    ArrayList<String> matches = results.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION);
                    if (matches != null && !matches.isEmpty()) {
                        String text = matches.get(0);
                        updateNotification("Comando: " + text);
                        sendLine("VOICE|" + text + "\n");
                    } else {
                        sendLine("VOICE|Nao compreendido\n");
                    }
                }
                @Override public void onPartialResults(Bundle partialResults) {}
                @Override public void onEvent(int eventType, Bundle params) {}
            });
            Intent intent = new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);
            intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);
            intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE, "pt_BR");
            speechRecognizer.startListening(intent);
        });
    }

    private void playTunerTone(float freqHz) {
        if (freqHz < 50.0f) freqHz = 50.0f;
        if (freqHz > 2000.0f) freqHz = 2000.0f;
        final float freq = freqHz;
        handler.post(() -> {
            if (audioTrack != null) {
                try {
                    audioTrack.stop();
                    audioTrack.release();
                } catch (Exception ignored) {}
                audioTrack = null;
            }
            int sampleRate = 8000;
            int numSamples = sampleRate; // 1 second buffer, looping
            double[] sample = new double[numSamples];
            byte[] generatedSnd = new byte[2 * numSamples];

            for (int i = 0; i < numSamples; ++i) {
                sample[i] = Math.sin(2 * Math.PI * i / (sampleRate / freq));
                short val = (short) (sample[i] * 32767);
                generatedSnd[2 * i] = (byte) (val & 0x00ff);
                generatedSnd[2 * i + 1] = (byte) ((val & 0xff00) >>> 8);
            }

            audioTrack = new android.media.AudioTrack(
                    android.media.AudioManager.STREAM_MUSIC,
                    sampleRate,
                    android.media.AudioFormat.CHANNEL_OUT_MONO,
                    android.media.AudioFormat.ENCODING_PCM_16BIT,
                    generatedSnd.length,
                    android.media.AudioTrack.MODE_STATIC
            );
            audioTrack.write(generatedSnd, 0, generatedSnd.length);
            audioTrack.setLoopPoints(0, numSamples, -1);
            audioTrack.play();
            updateNotification("Afinador tocando: " + String.format(Locale.US, "%.1f Hz", freq));
        });
    }
        stopFindPhoneAlarm();
        try {
            toneGenerator = new ToneGenerator(AudioManager.STREAM_ALARM, 90);
        } catch (RuntimeException exception) {
            toneGenerator = null;
        }
        alarmRunnable = new Runnable() {
            @Override
            public void run() {
                if (toneGenerator != null) {
                    toneGenerator.startTone(ToneGenerator.TONE_PROP_BEEP2, 400);
                }
                if (vibrator != null && vibrator.hasVibrator()) {
                    vibrator.vibrate(VibrationEffect.createOneShot(
                            350, VibrationEffect.DEFAULT_AMPLITUDE));
                }
                handler.postDelayed(this, 900);
            }
        };
        alarmRunnable.run();
        updateNotification("Alerta Localizar Telefone ativo");
    }

    private void stopFindPhoneAlarm() {
        if (alarmRunnable != null) {
            handler.removeCallbacks(alarmRunnable);
            alarmRunnable = null;
        }
        if (toneGenerator != null) {
            toneGenerator.stopTone();
            toneGenerator.release();
            toneGenerator = null;
        }
        if (vibrator != null) vibrator.cancel();
    }

    private void disconnectFromWatch() {
        synchronized (this) {
            if (gatt != null) {
                try {
                    gatt.disconnect();
                    gatt.close();
                } catch (SecurityException exception) {
                    updateNotification("Falha ao desconectar: " + exception.getMessage());
                }
            }
            gatt = null;
            rxCharacteristic = null;
            txCharacteristic = null;
            notificationsEnabled = false;
            writeInFlight = false;
            writeQueue.clear();
        }
    }

    private void createNotificationChannel() {
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID, "Conexao do smartwatch",
                NotificationManager.IMPORTANCE_LOW);
        NotificationManager manager =
                (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        if (manager != null) manager.createNotificationChannel(channel);
    }

    private Notification buildNotification(String status) {
        Intent activityIntent = new Intent(this, MainActivity.class);
        PendingIntent contentIntent = PendingIntent.getActivity(
                this, 1, activityIntent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        Intent stopIntent = new Intent(this, WatchCompanionService.class);
        stopIntent.setAction(ACTION_STOP_ALARM);
        PendingIntent stopPendingIntent = PendingIntent.getService(
                this, 2, stopIntent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        return new Notification.Builder(this, CHANNEL_ID)
                .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
                .setContentTitle("Smartwatch Companion")
                .setContentText(status)
                .setContentIntent(contentIntent)
                .setOngoing(true)
                .addAction(android.R.drawable.ic_media_pause,
                        "Parar alerta", stopPendingIntent)
                .build();
    }

    private void updateNotification(String status) {
        NotificationManager manager =
                (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        if (manager != null) {
            manager.notify(NOTIFICATION_ID, buildNotification(status));
        }
    }

    @Override
    public void onDestroy() {
        stopFindPhoneAlarm();
        disconnectFromWatch();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
