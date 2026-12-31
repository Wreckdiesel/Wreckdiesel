package com.wreckdiesel.vibegps;

import android.Manifest;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.Button;
import android.widget.TextView;

import java.util.ArrayList;

public class MainActivity extends Activity {
    private static final int REQ_PERMS = 10;
    private static final int REQ_ENABLE_BT = 11;
    private static final int REQ_DISCOVERABLE = 12;

    private final Handler handler = new Handler(Looper.getMainLooper());
    private TextView phoneName;
    private TextView gpsStatus;
    private TextView btStatus;
    private TextView sendStatus;
    private TextView fixDetail;

    private final Runnable refresh = new Runnable() {
        @Override
        public void run() {
            render();
            handler.postDelayed(this, 500);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);
        phoneName = findViewById(R.id.phoneName);
        gpsStatus = findViewById(R.id.gpsStatus);
        btStatus = findViewById(R.id.btStatus);
        sendStatus = findViewById(R.id.sendStatus);
        fixDetail = findViewById(R.id.fixDetail);
        Button start = findViewById(R.id.startButton);
        Button stop = findViewById(R.id.stopButton);
        start.setOnClickListener(v -> startShare());
        stop.setOnClickListener(v -> stopShare());
        requestNeededPermissions();
    }

    @Override
    protected void onResume() {
        super.onResume();
        handler.post(refresh);
    }

    @Override
    protected void onPause() {
        handler.removeCallbacks(refresh);
        super.onPause();
    }

    private void startShare() {
        if (!hasRequiredPermissions()) {
            requestNeededPermissions();
            return;
        }
        BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
        if (adapter == null) {
            btStatus.setText("Bluetooth: not available");
            return;
        }
        if (!adapter.isEnabled()) {
            startActivityForResult(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE), REQ_ENABLE_BT);
            return;
        }
        Intent discover = new Intent(BluetoothAdapter.ACTION_REQUEST_DISCOVERABLE);
        discover.putExtra(BluetoothAdapter.EXTRA_DISCOVERABLE_DURATION, 300);
        startActivityForResult(discover, REQ_DISCOVERABLE);
    }

    private void beginService() {
        Intent service = new Intent(this, GpsShareService.class);
        if (Build.VERSION.SDK_INT >= 26) {
            startForegroundService(service);
        } else {
            startService(service);
        }
    }

    private void stopShare() {
        stopService(new Intent(this, GpsShareService.class));
    }

    private void render() {
        String name = ShareState.phoneName;
        if (name == null || name.isEmpty()) {
            BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
            if (adapter != null && hasBluetoothConnect()) {
                try {
                    name = adapter.getName();
                } catch (SecurityException ignored) {
                    name = "";
                }
            }
        }
        phoneName.setText(name == null || name.isEmpty()
                ? "This phone's Bluetooth name appears on the CYD scan list."
                : "CYD scan name: " + name);
        gpsStatus.setText(ShareState.haveFix ? "GPS: FIX" : "GPS: NO FIX");
        btStatus.setText("Bluetooth: " + ShareState.bluetooth);
        sendStatus.setText(ShareState.sending ? "Sending: YES" : "Sending: NO");
        fixDetail.setText(ShareState.detail);
    }

    private boolean hasBluetoothConnect() {
        return Build.VERSION.SDK_INT < 31
                || checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED;
    }

    private boolean hasRequiredPermissions() {
        if (checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED) {
            return false;
        }
        if (Build.VERSION.SDK_INT >= 31) {
            return checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED
                    && checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED
                    && checkSelfPermission(Manifest.permission.BLUETOOTH_ADVERTISE) == PackageManager.PERMISSION_GRANTED;
        }
        return true;
    }

    private void requestNeededPermissions() {
        ArrayList<String> needed = new ArrayList<>();
        addIfMissing(needed, Manifest.permission.ACCESS_FINE_LOCATION);
        addIfMissing(needed, Manifest.permission.ACCESS_COARSE_LOCATION);
        if (Build.VERSION.SDK_INT >= 33) {
            addIfMissing(needed, Manifest.permission.POST_NOTIFICATIONS);
        }
        if (Build.VERSION.SDK_INT >= 31) {
            addIfMissing(needed, Manifest.permission.BLUETOOTH_CONNECT);
            addIfMissing(needed, Manifest.permission.BLUETOOTH_SCAN);
            addIfMissing(needed, Manifest.permission.BLUETOOTH_ADVERTISE);
        }
        if (!needed.isEmpty()) {
            requestPermissions(needed.toArray(new String[0]), REQ_PERMS);
        }
    }

    private void addIfMissing(ArrayList<String> needed, String permission) {
        if (checkSelfPermission(permission) != PackageManager.PERMISSION_GRANTED) {
            needed.add(permission);
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if (requestCode != REQ_PERMS) {
            return;
        }
        if (Build.VERSION.SDK_INT >= 29
                && checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
                && checkSelfPermission(Manifest.permission.ACCESS_BACKGROUND_LOCATION) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] {Manifest.permission.ACCESS_BACKGROUND_LOCATION}, REQ_PERMS + 1);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQ_ENABLE_BT && resultCode == RESULT_OK) {
            startShare();
            return;
        }
        if (requestCode == REQ_DISCOVERABLE) {
            beginService();
        }
    }
}
