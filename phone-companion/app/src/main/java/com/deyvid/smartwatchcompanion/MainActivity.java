package com.deyvid.smartwatchcompanion;

import android.Manifest;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.ContentUris;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.CalendarContract;
import android.provider.Settings;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Locale;

public final class MainActivity extends Activity {
    private static final int REQUEST_BLUETOOTH = 1;
    private static final int REQUEST_CALENDAR = 2;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private TextView statusText;
    private EditText wifiSsidInput;
    private EditText wifiPasswordInput;
    private BluetoothLeScanner scanner;
    private boolean scanning;

    private final ScanCallback scanCallback = new ScanCallback() {
        @Override
        public void onScanResult(int callbackType, ScanResult result) {
            BluetoothDevice device = result.getDevice();
            String name = device.getName();
            if (name == null && result.getScanRecord() != null) {
                name = result.getScanRecord().getDeviceName();
            }
            if ("Smartwatch_OS_V4".equals(name)) {
                stopScan();
                Intent intent = new Intent(MainActivity.this, WatchCompanionService.class);
                intent.setAction(WatchCompanionService.ACTION_CONNECT);
                intent.putExtra(WatchCompanionService.EXTRA_DEVICE_ADDRESS, device.getAddress());
                startCompanionService(intent);
                statusText.setText("Conectando ao relogio...");
            }
        }

        @Override
        public void onScanFailed(int errorCode) {
            stopScan();
            statusText.setText("Falha na busca Bluetooth: " + errorCode);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        ScrollView scroll = new ScrollView(this);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(24, 28, 24, 32);
        scroll.addView(content);

        TextView title = new TextView(this);
        title.setText("Smartwatch Companion");
        title.setTextSize(25);
        title.setGravity(Gravity.CENTER);
        content.addView(title, matchWrap());

        TextView intro = new TextView(this);
        intro.setText("Conecte o telefone ao relogio para sincronizar agenda e notificacoes, e habilitar o alerta de localizar telefone.");
        intro.setTextSize(16);
        intro.setPadding(0, 20, 0, 18);
        content.addView(intro, matchWrap());

        statusText = new TextView(this);
        statusText.setTextSize(15);
        statusText.setPadding(0, 8, 0, 14);
        content.addView(statusText, matchWrap());

        addButton(content, "Conectar ao relogio", this::requestBluetoothAndScan);
        TextView wifiTitle = new TextView(this);
        wifiTitle.setText("Wi-Fi para Loja de Apps");
        wifiTitle.setTextSize(17);
        wifiTitle.setPadding(0, 18, 0, 8);
        content.addView(wifiTitle, matchWrap());
        wifiSsidInput = new EditText(this);
        wifiSsidInput.setHint("Nome da rede (SSID)");
        content.addView(wifiSsidInput, matchWrap());
        wifiPasswordInput = new EditText(this);
        wifiPasswordInput.setHint("Senha do Wi-Fi");
        wifiPasswordInput.setInputType(
                android.text.InputType.TYPE_CLASS_TEXT |
                android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        content.addView(wifiPasswordInput, matchWrap());
        addButton(content, "Enviar Wi-Fi ao relogio", this::sendWifiCredentials);
        addButton(content, "Autorizar notificacoes", this::openNotificationAccess);
        addButton(content, "Sincronizar agenda (7 dias)", this::requestCalendarAndSync);
        addButton(content, "Parar alerta do telefone", this::stopPhoneAlarm);

        TextView cameraInfo = new TextView(this);
        cameraInfo.setText("Foto remota: pareie tambem o relogio como dispositivo Bluetooth HID, abra a Camera do telefone e toque em FOTO no relogio. O comando usa Volume+ como obturador.");
        cameraInfo.setTextSize(14);
        cameraInfo.setPadding(0, 22, 0, 8);
        content.addView(cameraInfo, matchWrap());

        setContentView(scroll);
        updateStatus();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (statusText != null) updateStatus();
    }

    private void addButton(LinearLayout parent, String label, Runnable action) {
        Button button = new Button(this);
        button.setText(label);
        button.setOnClickListener(view -> action.run());
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        params.setMargins(0, 7, 0, 7);
        parent.addView(button, params);
    }

    private LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    private void requestBluetoothAndScan() {
        ArrayList<String> missing = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN)
                    != PackageManager.PERMISSION_GRANTED) {
                missing.add(Manifest.permission.BLUETOOTH_SCAN);
            }
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)
                    != PackageManager.PERMISSION_GRANTED) {
                missing.add(Manifest.permission.BLUETOOTH_CONNECT);
            }
        }
        if (Build.VERSION.SDK_INT >= 33 &&
                checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                        != PackageManager.PERMISSION_GRANTED) {
            missing.add(Manifest.permission.POST_NOTIFICATIONS);
        }
        if (!missing.isEmpty()) {
            requestPermissions(missing.toArray(new String[0]), REQUEST_BLUETOOTH);
            return;
        }
        scanForWatch();
    }

    private void scanForWatch() {
        BluetoothManager manager =
                (BluetoothManager) getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter adapter = manager == null ? null : manager.getAdapter();
        scanner = adapter == null ? null : adapter.getBluetoothLeScanner();
        if (scanner == null) {
            statusText.setText("Bluetooth LE indisponivel ou desligado.");
            return;
        }
        try {
            scanner.startScan(null,
                    new ScanSettings.Builder()
                            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
                            .build(),
                    scanCallback);
            scanning = true;
            statusText.setText("Procurando Smartwatch_OS_V4 por ate 15 segundos...");
            handler.postDelayed(() -> {
                if (scanning) {
                    stopScan();
                    statusText.setText("Relogio nao encontrado. Confirme se o Bluetooth esta ativo.");
                }
            }, 15000);
        } catch (SecurityException exception) {
            statusText.setText("Permissao Bluetooth negada: " + exception.getMessage());
        }
    }

    private void stopScan() {
        if (!scanning || scanner == null) return;
        try {
            scanner.stopScan(scanCallback);
        } catch (SecurityException exception) {
            statusText.setText("Nao foi possivel parar a busca: " + exception.getMessage());
        }
        scanning = false;
    }

    private void openNotificationAccess() {
        startActivity(new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS));
    }

    private void requestCalendarAndSync() {
        if (checkSelfPermission(Manifest.permission.READ_CALENDAR)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(
                    new String[]{Manifest.permission.READ_CALENDAR},
                    REQUEST_CALENDAR);
            return;
        }
        syncCalendar();
    }

    private void syncCalendar() {
        long startMillis = System.currentTimeMillis();
        long endMillis = startMillis + 7L * 24L * 60L * 60L * 1000L;
        Uri.Builder builder = CalendarContract.Instances.CONTENT_URI.buildUpon();
        ContentUris.appendId(builder, startMillis);
        ContentUris.appendId(builder, endMillis);

        ArrayList<String> lines = new ArrayList<>();
        lines.add("CAL|CLEAR\n");
        String[] projection = {
                CalendarContract.Instances.BEGIN,
                CalendarContract.Instances.TITLE
        };
        try (Cursor cursor = getContentResolver().query(
                builder.build(),
                projection,
                null,
                null,
                CalendarContract.Instances.BEGIN + " ASC")) {
            if (cursor != null) {
                int beginColumn = cursor.getColumnIndexOrThrow(
                        CalendarContract.Instances.BEGIN);
                int titleColumn = cursor.getColumnIndexOrThrow(
                        CalendarContract.Instances.TITLE);
                while (cursor.moveToNext() && lines.size() <= 5) {
                    String title = cursor.getString(titleColumn);
                    if (title == null || title.trim().isEmpty()) continue;
                    long startSeconds = cursor.getLong(beginColumn) / 1000L;
                    String safeTitle = WatchCompanionService.encodeField(title, 220);
                    lines.add(String.format(Locale.US, "CAL|%d|%s\n",
                            startSeconds, safeTitle));
                }
            }
        } catch (SecurityException exception) {
            statusText.setText("Acesso a agenda negado: " + exception.getMessage());
            return;
        }
        lines.add("CAL|DONE\n");
        Intent intent = new Intent(this, WatchCompanionService.class);
        intent.setAction(WatchCompanionService.ACTION_SEND_LINES);
        intent.putStringArrayListExtra(WatchCompanionService.EXTRA_LINES, lines);
        startCompanionService(intent);
        statusText.setText("Agenda sincronizada: " + (lines.size() - 2) + " evento(s).");
    }

    private void stopPhoneAlarm() {
        Intent intent = new Intent(this, WatchCompanionService.class);
        intent.setAction(WatchCompanionService.ACTION_STOP_ALARM);
        startCompanionService(intent);
    }

    private void sendWifiCredentials() {
        if (wifiSsidInput == null || wifiPasswordInput == null) return;
        String ssid = wifiSsidInput.getText().toString().trim();
        String password = wifiPasswordInput.getText().toString();
        if (ssid.isEmpty()) {
            statusText.setText("Informe o nome da rede Wi-Fi.");
            return;
        }
        if (ssid.length() > 32 || password.length() > 63) {
            statusText.setText("SSID ou senha Wi-Fi excedem o limite.");
            return;
        }
        try {
            String encodedSsid =
                    URLEncoder.encode(ssid, StandardCharsets.UTF_8.name());
            String encodedPassword =
                    URLEncoder.encode(password, StandardCharsets.UTF_8.name());
            Intent intent = new Intent(this, WatchCompanionService.class);
            intent.setAction(WatchCompanionService.ACTION_SEND_LINE);
            intent.putExtra(WatchCompanionService.EXTRA_LINE,
                    "WIFI|" + encodedSsid + "|" + encodedPassword);
            startCompanionService(intent);
            statusText.setText("Credenciais Wi-Fi enviadas ao relogio.");
        } catch (java.io.UnsupportedEncodingException exception) {
            statusText.setText("Falha ao codificar credenciais Wi-Fi.");
        }
    }

    private void startCompanionService(Intent intent) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            startForegroundService(intent);
        } else {
            startService(intent);
        }
    }

    private void updateStatus() {
        boolean listenerEnabled = false;
        String enabledListeners = Settings.Secure.getString(
                getContentResolver(), "enabled_notification_listeners");
        if (enabledListeners != null) {
            listenerEnabled = enabledListeners.contains(getPackageName());
        }
        statusText.setText("Notificacoes: " +
                (listenerEnabled ? "autorizadas" : "precisam de autorizacao") +
                "\nConecte o relogio e mantenha o aviso permanente do Companion ativo.");
    }

    @Override
    public void onRequestPermissionsResult(
            int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        boolean granted = grantResults.length > 0;
        for (int result : grantResults) {
            granted &= result == PackageManager.PERMISSION_GRANTED;
        }
        if (requestCode == REQUEST_BLUETOOTH) {
            if (granted) scanForWatch();
            else statusText.setText("Permissoes Bluetooth/notificacao necessarias para conectar.");
        } else if (requestCode == REQUEST_CALENDAR) {
            if (granted) syncCalendar();
            else statusText.setText("Permissao de agenda negada.");
        }
    }

    @Override
    protected void onDestroy() {
        stopScan();
        super.onDestroy();
    }
}
