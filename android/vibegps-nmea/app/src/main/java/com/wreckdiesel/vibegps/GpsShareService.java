package com.wreckdiesel.vibegps;

import android.Manifest;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothServerSocket;
import android.bluetooth.BluetoothSocket;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.location.GnssStatus;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;

import java.io.IOException;
import java.io.OutputStream;
import java.util.UUID;

public class GpsShareService extends Service {
    static final String ACTION_STOP = "com.wreckdiesel.vibegps.STOP";
    private static final String CHANNEL = "vibegps";
    private static final UUID SPP = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");

    private final Handler handler = new Handler(Looper.getMainLooper());
    private LocationManager locations;
    private BluetoothAdapter adapter;
    private PowerManager.WakeLock wakeLock;
    private BluetoothServerSocket secureServer;
    private BluetoothServerSocket insecureServer;
    private BluetoothSocket client;
    private Thread acceptThread;
    private volatile boolean active;
    private Location lastLocation;
    private int usedSatellites;

    private final LocationListener locationListener = location -> {
        lastLocation = location;
        publishFix();
    };

    private final GnssStatus.Callback gnssCallback = new GnssStatus.Callback() {
        @Override
        public void onSatelliteStatusChanged(GnssStatus status) {
            int used = 0;
            for (int i = 0; i < status.getSatelliteCount(); i++) {
                if (status.usedInFix(i)) {
                    used++;
                }
            }
            usedSatellites = used;
            ShareState.satellites = used;
        }
    };

    private final Runnable tick = new Runnable() {
        @Override
        public void run() {
            if (!active) {
                return;
            }
            sendNmea();
            handler.postDelayed(this, 1000);
        }
    };

    @Override
    public void onCreate() {
        super.onCreate();
        locations = (LocationManager) getSystemService(LOCATION_SERVICE);
        BluetoothManager manager = (BluetoothManager) getSystemService(BLUETOOTH_SERVICE);
        adapter = manager != null ? manager.getAdapter() : BluetoothAdapter.getDefaultAdapter();
        PowerManager power = (PowerManager) getSystemService(POWER_SERVICE);
        wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "vibegps:share");
        wakeLock.setReferenceCounted(false);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && ACTION_STOP.equals(intent.getAction())) {
            stopSelf();
            return START_NOT_STICKY;
        }
        startInForeground();
        if (!active) {
            active = true;
            ShareState.running = true;
            wakeLock.acquire();
            startGps();
            startBluetooth();
            handler.post(tick);
        }
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        active = false;
        ShareState.running = false;
        ShareState.listening = false;
        ShareState.connected = false;
        ShareState.sending = false;
        handler.removeCallbacks(tick);
        stopGps();
        closeBluetooth();
        if (wakeLock.isHeld()) {
            wakeLock.release();
        }
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void startInForeground() {
        NotificationManager notifications = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        if (Build.VERSION.SDK_INT >= 26) {
            notifications.createNotificationChannel(
                    new NotificationChannel(CHANNEL, "VibeGPS", NotificationManager.IMPORTANCE_LOW));
        }
        Intent open = new Intent(this, MainActivity.class);
        PendingIntent pending = PendingIntent.getActivity(
                this, 0, open, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        Notification.Builder builder = Build.VERSION.SDK_INT >= 26
                ? new Notification.Builder(this, CHANNEL)
                : new Notification.Builder(this);
        Notification notification = builder
                .setContentTitle("VibeGPS")
                .setContentText("Sharing phone GPS with the CYD")
                .setSmallIcon(android.R.drawable.ic_menu_mylocation)
                .setContentIntent(pending)
                .setOngoing(true)
                .build();
        if (Build.VERSION.SDK_INT >= 29) {
            startForeground(1, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION
                            | ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        } else {
            startForeground(1, notification);
        }
    }

    private void startGps() {
        if (checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED) {
            ShareState.detail = "Location permission missing";
            return;
        }
        try {
            locations.requestLocationUpdates(LocationManager.GPS_PROVIDER, 1000, 0, locationListener);
            locations.registerGnssStatusCallback(gnssCallback, handler);
            Location last = locations.getLastKnownLocation(LocationManager.GPS_PROVIDER);
            if (last != null) {
                lastLocation = last;
            }
            publishFix();
        } catch (SecurityException e) {
            ShareState.detail = "Location permission missing";
        }
    }

    private void stopGps() {
        try {
            locations.removeUpdates(locationListener);
            locations.unregisterGnssStatusCallback(gnssCallback);
        } catch (RuntimeException ignored) {
        }
    }

    private void publishFix() {
        boolean fix = lastLocation != null
                && lastLocation.getProvider() != null
                && System.currentTimeMillis() - lastLocation.getTime() < 10000;
        ShareState.haveFix = fix;
        if (fix) {
            ShareState.detail = String.format(
                    java.util.Locale.US,
                    "%.6f, %.6f   sats %d",
                    lastLocation.getLatitude(),
                    lastLocation.getLongitude(),
                    usedSatellites);
        } else {
            ShareState.detail = "Waiting for GPS fix";
        }
    }

    private void startBluetooth() {
        if (adapter == null || !adapter.isEnabled()) {
            ShareState.bluetooth = "Turn Bluetooth on";
            return;
        }
        if (Build.VERSION.SDK_INT >= 31
                && checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
            ShareState.bluetooth = "Bluetooth permission missing";
            return;
        }
        try {
            ShareState.phoneName = adapter.getName() == null ? "" : adapter.getName();
        } catch (SecurityException e) {
            ShareState.phoneName = "";
        }
        acceptThread = new Thread(this::acceptLoop, "vibegps-spp");
        acceptThread.start();
    }

    private void acceptLoop() {
        try {
            secureServer = adapter.listenUsingRfcommWithServiceRecord("VibeGPS", SPP);
            insecureServer = adapter.listenUsingInsecureRfcommWithServiceRecord("VibeGPS", SPP);
        } catch (IOException | SecurityException e) {
            ShareState.bluetooth = "Could not listen for the CYD";
            ShareState.listening = false;
            return;
        }
        ShareState.listening = true;
        ShareState.bluetooth = "Listening for the CYD";
        Thread insecure = new Thread(() -> acceptOne(insecureServer), "vibegps-spp-insecure");
        insecure.start();
        acceptOne(secureServer);
    }

    private void acceptOne(BluetoothServerSocket server) {
        while (active && server != null) {
            try {
                BluetoothSocket socket = server.accept();
                if (!active) {
                    socket.close();
                    return;
                }
                synchronized (this) {
                    if (client != null) {
                        try {
                            client.close();
                        } catch (IOException ignored) {
                        }
                    }
                    client = socket;
                }
                ShareState.connected = true;
                ShareState.bluetooth = "CYD connected";
            } catch (IOException e) {
                if (active) {
                    ShareState.connected = client != null && client.isConnected();
                    if (!ShareState.connected) {
                        ShareState.bluetooth = "Listening for the CYD";
                    }
                }
                return;
            }
        }
    }

    private void sendNmea() {
        BluetoothSocket socket;
        synchronized (this) {
            socket = client;
        }
        if (socket == null || !socket.isConnected()) {
            ShareState.sending = false;
            ShareState.connected = false;
            if (ShareState.listening) {
                ShareState.bluetooth = "Listening for the CYD";
            }
            return;
        }
        boolean fix = ShareState.haveFix;
        String payload = Nmea.sentences(lastLocation, usedSatellites, fix);
        try {
            OutputStream out = socket.getOutputStream();
            out.write(payload.getBytes(java.nio.charset.StandardCharsets.US_ASCII));
            out.flush();
            ShareState.sending = true;
            ShareState.connected = true;
            ShareState.bluetooth = "CYD connected";
        } catch (IOException e) {
            ShareState.sending = false;
            ShareState.connected = false;
            ShareState.bluetooth = "Listening for the CYD";
            try {
                socket.close();
            } catch (IOException ignored) {
            }
            synchronized (this) {
                if (client == socket) {
                    client = null;
                }
            }
        }
    }

    private void closeBluetooth() {
        try {
            if (secureServer != null) {
                secureServer.close();
            }
        } catch (IOException ignored) {
        }
        try {
            if (insecureServer != null) {
                insecureServer.close();
            }
        } catch (IOException ignored) {
        }
        synchronized (this) {
            if (client != null) {
                try {
                    client.close();
                } catch (IOException ignored) {
                }
                client = null;
            }
        }
    }
}
