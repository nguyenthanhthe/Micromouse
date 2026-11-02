import android.bluetooth.*;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import java.io.*;
import java.net.*;
import java.util.*;

public class BleTcpBridge {
    private static final UUID SERVICE_UUID = UUID.fromString("0000ffe0-0000-1000-8000-00805f9b34fb");
    private static final UUID CHAR_UUID = UUID.fromString("0000ffe1-0000-1000-8000-00805f9b34fb");
    private static final UUID CCCD_UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");

    private static String sMac = "D9:B1:C3:D6:3F:DA";
    private static int sPort = 8889;
    private static volatile BluetoothGatt sGatt = null;
    private static volatile BluetoothGattCharacteristic sChar = null;
    private static final List<Socket> sClients = new ArrayList<Socket>();
    private static final Object sLock = new Object();

    public static void main(String[] args) {
        if (args.length > 0) sMac = args[0];
        if (args.length > 1) sPort = Integer.parseInt(args[1]);

        System.out.println("[BRIDGE] Starting BLE TCP Bridge on port " + sPort + " for " + sMac);

        new Thread(new Runnable() {
            public void run() {
                try {
                    ServerSocket ss = new ServerSocket(sPort);
                    System.out.println("[TCP] Server listening on port " + sPort);
                    while (true) {
                        Socket s = ss.accept();
                        s.setTcpNoDelay(true);
                        System.out.println("[TCP] Client connected: " + s.getRemoteSocketAddress());
                        synchronized (sLock) {
                            sClients.add(s);
                        }
                        startClientReader(s);
                    }
                } catch (Exception e) {
                    System.err.println("[TCP] Server error: " + e);
                }
            }
        }).start();

        Looper.prepare();
        connectBle();
        Looper.loop();
    }

    private static void connectBle() {
        BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
        if (adapter == null || !adapter.isEnabled()) {
            System.err.println("[BLE] Bluetooth adapter not ready");
            return;
        }
        BluetoothDevice dev = adapter.getRemoteDevice(sMac);
        System.out.println("[BLE] Connecting to " + dev.getName() + " (" + sMac + ")...");

        dev.connectGatt(null, false, new BluetoothGattCallback() {
            @Override
            public void onConnectionStateChange(BluetoothGatt gatt, int status, int newState) {
                if (newState == BluetoothProfile.STATE_CONNECTED) {
                    System.out.println("[BLE] Connected! Discovering services...");
                    sGatt = gatt;
                    gatt.discoverServices();
                } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                    System.out.println("[BLE] Disconnected (status=" + status + "). Reconnecting in 2s...");
                    sGatt = null;
                    sChar = null;
                    try { gatt.close(); } catch (Exception e) {}
                    new Handler(Looper.getMainLooper()).postDelayed(new Runnable() {
                        public void run() { connectBle(); }
                    }, 2000);
                }
            }

            @Override
            public void onServicesDiscovered(BluetoothGatt gatt, int status) {
                if (status == BluetoothGatt.GATT_SUCCESS) {
                    BluetoothGattService svc = gatt.getService(SERVICE_UUID);
                    if (svc != null) {
                        sChar = svc.getCharacteristic(CHAR_UUID);
                    }
                    if (sChar == null) {
                        for (BluetoothGattService s : gatt.getServices()) {
                            for (BluetoothGattCharacteristic c : s.getCharacteristics()) {
                                if ((c.getProperties() & BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0) {
                                    sChar = c;
                                    break;
                                }
                            }
                            if (sChar != null) break;
                        }
                    }
                    if (sChar != null) {
                        System.out.println("[BLE] Subscribing to notify on " + sChar.getUuid());
                        gatt.setCharacteristicNotification(sChar, true);
                        BluetoothGattDescriptor d = sChar.getDescriptor(CCCD_UUID);
                        if (d != null) {
                            d.setValue(BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                            gatt.writeDescriptor(d);
                        }
                        System.out.println("[BLE] READY! Telemetry streaming active.");
                    } else {
                        System.err.println("[BLE] Characteristic not found!");
                    }
                }
            }

            @Override
            public void onCharacteristicChanged(BluetoothGatt gatt, BluetoothGattCharacteristic ch) {
                byte[] val = ch.getValue();
                if (val != null && val.length > 0) {
                    broadcast(val);
                }
            }
        });
    }

    private static void broadcast(byte[] data) {
        synchronized (sLock) {
            Iterator<Socket> it = sClients.iterator();
            while (it.hasNext()) {
                Socket s = it.next();
                try {
                    s.getOutputStream().write(data);
                    s.getOutputStream().flush();
                } catch (Exception e) {
                    it.remove();
                    try { s.close(); } catch (Exception ignored) {}
                }
            }
        }
    }

    private static void startClientReader(final Socket s) {
        new Thread(new Runnable() {
            public void run() {
                try {
                    InputStream in = s.getInputStream();
                    byte[] buf = new byte[256];
                    int n;
                    while ((n = in.read(buf)) != -1) {
                        BluetoothGatt g = sGatt;
                        BluetoothGattCharacteristic c = sChar;
                        if (g != null && c != null && n > 0) {
                            byte[] out = Arrays.copyOf(buf, n);
                            c.setValue(out);
                            c.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE);
                            g.writeCharacteristic(c);
                        }
                    }
                } catch (Exception e) {
                } finally {
                    synchronized (sLock) { sClients.remove(s); }
                    try { s.close(); } catch (Exception ignored) {}
                }
            }
        }).start();
    }
}
