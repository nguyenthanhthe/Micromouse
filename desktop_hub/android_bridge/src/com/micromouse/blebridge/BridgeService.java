package com.micromouse.blebridge;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.bluetooth.*;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.util.Log;

import java.io.InputStream;
import java.io.OutputStream;
import java.net.ServerSocket;
import java.net.Socket;
import java.util.ArrayList;
import java.util.List;
import java.util.Queue;
import java.util.UUID;
import java.util.concurrent.ConcurrentLinkedQueue;

public class BridgeService extends Service {
    private static final String TAG = "BleBridge";
    private static final String CHANNEL_ID = "ble_bridge_channel";
    private static final String MAC = "D9:B1:C3:D6:3F:DA";
    private static final int TCP_PORT = 8889;

    private static final UUID SERVICE_UUID = UUID.fromString("0000ffe0-0000-1000-8000-00805f9b34fb");
    private static final UUID CHAR_UUID = UUID.fromString("0000ffe1-0000-1000-8000-00805f9b34fb");
    private static final UUID CCCD_UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");

    private BluetoothAdapter mAdapter;
    private BluetoothGatt mGatt;
    private BluetoothGattCharacteristic mChar;
    private BluetoothGattCharacteristic mChar2;
    private final Queue<byte[]> mWriteQueue = new ConcurrentLinkedQueue<>();
    private boolean mWriting = false;
    private boolean mReady = false;
    private ServerSocket mServerSocket;
    private final List<Socket> mClients = new ArrayList<>();
    private final Object mLock = new Object();
    private Handler mHandler;
    private boolean mRunning = false;

    private final Runnable mWriteTimeout = new Runnable() {
        @Override
        public void run() {
            synchronized (BridgeService.this) {
                if (mWriting) {
                    Log.w(TAG, "Write callback timeout (250ms), unlocking queue");
                    mWriting = false;
                    processNextWrite();
                }
            }
        }
    };

    private final BroadcastReceiver mPairReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (BluetoothDevice.ACTION_PAIRING_REQUEST.equals(intent.getAction())) {
                BluetoothDevice dev = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
                Log.i(TAG, "Pairing request for " + dev + ", setting PIN 1234...");
                try {
                    dev.setPin("1234".getBytes());
                } catch (Exception e) {
                    Log.e(TAG, "setPin failed: " + e);
                }
            }
        }
    };

    @Override
    public void onCreate() {
        super.onCreate();
        mHandler = new Handler(Looper.getMainLooper());
        createNotificationChannel();
        Notification notification = new Notification.Builder(this, CHANNEL_ID)
                .setContentTitle("Micromouse BLE Bridge")
                .setContentText("Piping HM-10 to TCP port " + TCP_PORT)
                .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
                .build();
        startForeground(1, notification);

        IntentFilter filter = new IntentFilter(BluetoothDevice.ACTION_PAIRING_REQUEST);
        filter.setPriority(IntentFilter.SYSTEM_HIGH_PRIORITY);
        registerReceiver(mPairReceiver, filter);

        BluetoothManager bm = (BluetoothManager) getSystemService(Context.BLUETOOTH_SERVICE);
        if (bm != null) {
            mAdapter = bm.getAdapter();
        }
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (!mRunning) {
            mRunning = true;
            startTcpServer();
            connectBle();
        }
        return START_STICKY;
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationChannel channel = new NotificationChannel(
                    CHANNEL_ID,
                    "BLE Bridge Foreground Service",
                    NotificationManager.IMPORTANCE_LOW
            );
            NotificationManager nm = getSystemService(NotificationManager.class);
            if (nm != null) {
                nm.createNotificationChannel(channel);
            }
        }
    }

    private void startTcpServer() {
        new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    mServerSocket = new ServerSocket(TCP_PORT);
                    Log.i(TAG, "TCP Server listening on port " + TCP_PORT);
                    while (mRunning) {
                        Socket socket = mServerSocket.accept();
                        socket.setTcpNoDelay(true);
                        Log.i(TAG, "TCP Client connected: " + socket.getRemoteSocketAddress());
                        synchronized (mLock) {
                            mClients.add(socket);
                        }
                        handleClientInput(socket);
                    }
                } catch (Exception e) {
                    Log.e(TAG, "TCP Server exception: " + e);
                }
            }
        }).start();
    }

    private void handleClientInput(final Socket socket) {
        new Thread(new Runnable() {
            @Override
            public void run() {
                byte[] buf = new byte[256];
                try {
                    InputStream in = socket.getInputStream();
                    while (mRunning) {
                        int n = in.read(buf);
                        if (n < 0) break;
                        byte[] data = new byte[n];
                        System.arraycopy(buf, 0, data, 0, n);
                        writeToBle(data);
                    }
                } catch (Exception e) {
                    Log.w(TAG, "Client disconnected: " + e);
                } finally {
                    synchronized (mLock) {
                        mClients.remove(socket);
                    }
                    try { socket.close(); } catch (Exception ignored) {}
                }
            }
        }).start();
    }

    private void broadcastToClients(byte[] data) {
        synchronized (mLock) {
            List<Socket> dead = new ArrayList<>();
            for (Socket s : mClients) {
                try {
                    OutputStream out = s.getOutputStream();
                    out.write(data);
                    out.flush();
                } catch (Exception e) {
                    dead.add(s);
                }
            }
            mClients.removeAll(dead);
        }
    }

    private static boolean isDriveFrame(byte[] d) {
        return d != null && d.length == 8 && (d[0] & 0xFF) == 0xAA && (d[1] & 0xFF) == 0x55 && d[2] == 0x01;
    }

    private synchronized void writeToBle(byte[] data) {
        if (data == null || data.length == 0) return;
        // Keep queue small for low latency: when backed up, a new DRIVE frame
        // replaces the oldest queued DRIVE frame. MODE/BRAKE/ASCII are never
        // dropped here (the hub only retries MODE until it is acknowledged).
        if (mWriteQueue.size() >= 2 && isDriveFrame(data)) {
            for (java.util.Iterator<byte[]> it = mWriteQueue.iterator(); it.hasNext(); ) {
                if (isDriveFrame(it.next())) {
                    it.remove();
                    break;
                }
            }
        }
        mWriteQueue.offer(data);
        mHandler.post(new Runnable() {
            @Override
            public void run() {
                synchronized (BridgeService.this) {
                    processNextWrite();
                }
            }
        });
    }

    private synchronized void processNextWrite() {
        if (!mReady || mWriting || mWriteQueue.isEmpty() || mGatt == null) {
            return;
        }
        BluetoothGattCharacteristic target = null;
        if (mChar != null && ((mChar.getProperties() & (BluetoothGattCharacteristic.PROPERTY_WRITE | BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0)) {
            target = mChar;
        } else if (mChar2 != null && ((mChar2.getProperties() & (BluetoothGattCharacteristic.PROPERTY_WRITE | BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0)) {
            target = mChar2;
        }
        if (target == null) {
            Log.w(TAG, "No writable characteristic found in FFE0!");
            return;
        }

        byte[] data = mWriteQueue.poll();
        if (data == null) return;

        target.setValue(data);
        int props = target.getProperties();
        int writeType = ((props & BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0)
                ? BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                : BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT;
        target.setWriteType(writeType);
        mWriting = true;
        boolean ok = mGatt.writeCharacteristic(target);
        Log.i(TAG, "writeCharacteristic (" + target.getUuid() + ", writeType=" + writeType + ", len=" + data.length + ") -> " + ok);
        if (ok) {
            mHandler.removeCallbacks(mWriteTimeout);
            mHandler.postDelayed(mWriteTimeout, 250);
        } else {
            Log.w(TAG, "mGatt.writeCharacteristic (" + target.getUuid() + ", writeType=" + writeType + ") returned false");
            mWriting = false;
            // Retry next tick
            mHandler.postDelayed(new Runnable() {
                @Override
                public void run() {
                    synchronized (BridgeService.this) {
                        processNextWrite();
                    }
                }
            }, 20);
        }
    }

    private void connectBle() {
        if (mAdapter == null || !mAdapter.isEnabled()) {
            Log.e(TAG, "Bluetooth not enabled, retry in 3s");
            scheduleReconnect();
            return;
        }

        BluetoothDevice dev = mAdapter.getRemoteDevice(MAC);
        Log.i(TAG, "Connecting to " + MAC + "...");

        mGatt = dev.connectGatt(this, false, new BluetoothGattCallback() {
            @Override
            public void onConnectionStateChange(BluetoothGatt gatt, int status, int newState) {
                Log.i(TAG, "GATT state change status=" + status + " newState=" + newState);
                if (newState == BluetoothProfile.STATE_CONNECTED) {
                    Log.i(TAG, "Connected to HM-10! Discovering services...");
                    gatt.discoverServices();
                } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                    Log.w(TAG, "Disconnected from HM-10, scheduling reconnect...");
                    cleanupGatt();
                    scheduleReconnect();
                }
            }

            @Override
            public void onServicesDiscovered(BluetoothGatt gatt, int status) {
                if (status == BluetoothGatt.GATT_SUCCESS) {
                    BluetoothGattService svc = gatt.getService(SERVICE_UUID);
                    if (svc != null) {
                        for (BluetoothGattCharacteristic c : svc.getCharacteristics()) {
                            Log.i(TAG, "FFE0 Characteristic " + c.getUuid() + " props=0x" + Integer.toHexString(c.getProperties()) + " permissions=0x" + Integer.toHexString(c.getPermissions()));
                        }
                        mChar = svc.getCharacteristic(CHAR_UUID);
                        mChar2 = svc.getCharacteristic(UUID.fromString("0000ffe2-0000-1000-8000-00805f9b34fb"));
                        Log.i(TAG, "Service FFE0 found: char1=" + mChar + ", char2=" + mChar2);
                    }
                    if (mChar == null) {
                        // Fallback search
                        for (BluetoothGattService s : gatt.getServices()) {
                            for (BluetoothGattCharacteristic c : s.getCharacteristics()) {
                                if ((c.getProperties() & BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0) {
                                    mChar = c;
                                    break;
                                }
                            }
                            if (mChar != null) break;
                        }
                    }

                    if (mChar != null) {
                        Log.i(TAG, "Found notify characteristic: " + mChar.getUuid());
                        gatt.setCharacteristicNotification(mChar, true);
                        BluetoothGattDescriptor desc = mChar.getDescriptor(CCCD_UUID);
                        if (desc != null) {
                            desc.setValue(BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                            gatt.writeDescriptor(desc);
                            Log.i(TAG, "Subscribed to telemetry stream!");
                        } else {
                            synchronized (BridgeService.this) {
                                mReady = true;
                                processNextWrite();
                            }
                        }
                    } else {
                        Log.e(TAG, "Notify characteristic not found!");
                    }
                }
            }

            @Override
            public void onDescriptorWrite(BluetoothGatt gatt, BluetoothGattDescriptor descriptor, int status) {
                Log.i(TAG, "onDescriptorWrite status=" + status);
                synchronized (BridgeService.this) {
                    mReady = (status == BluetoothGatt.GATT_SUCCESS);
                    processNextWrite();
                }
            }

            @Override
            public void onCharacteristicChanged(BluetoothGatt gatt, BluetoothGattCharacteristic characteristic) {
                byte[] val = characteristic.getValue();
                if (val != null && val.length > 0) {
                    broadcastToClients(val);
                }
            }

            @Override
            public void onCharacteristicChanged(BluetoothGatt gatt, BluetoothGattCharacteristic characteristic, byte[] value) {
                if (value != null && value.length > 0) {
                    broadcastToClients(value);
                } else {
                    onCharacteristicChanged(gatt, characteristic);
                }
            }

            @Override
            public void onCharacteristicWrite(BluetoothGatt gatt, BluetoothGattCharacteristic characteristic, int status) {
                Log.i(TAG, "onCharacteristicWrite uuid=" + characteristic.getUuid() + " status=" + status);
                mHandler.removeCallbacks(mWriteTimeout);
                synchronized (BridgeService.this) {
                    mWriting = false;
                    processNextWrite();
                }
            }
        }, BluetoothDevice.TRANSPORT_LE);
    }

    private void scheduleReconnect() {
        mHandler.postDelayed(new Runnable() {
            @Override
            public void run() {
                if (mRunning) {
                    connectBle();
                }
            }
        }, 3000);
    }

    private synchronized void cleanupGatt() {
        if (mGatt != null) {
            try {
                mGatt.close();
            } catch (Exception ignored) {}
            mGatt = null;
            mChar = null;
            mChar2 = null;
            mWriting = false;
            mReady = false;
            mHandler.removeCallbacks(mWriteTimeout);
            mWriteQueue.clear();
        }
    }

    @Override
    public void onDestroy() {
        mRunning = false;
        try { unregisterReceiver(mPairReceiver); } catch (Exception ignored) {}
        cleanupGatt();
        try { if (mServerSocket != null) mServerSocket.close(); } catch (Exception ignored) {}
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
