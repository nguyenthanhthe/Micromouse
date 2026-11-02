import java.lang.reflect.*;
import android.os.IBinder;
import android.os.Process;
import android.os.Looper;
import android.os.Handler;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.BroadcastReceiver;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothProfile;

public class Chk {
    public static void main(String[] args) {
        try {
            Looper.prepareMainLooper();
            
            Class<?> sm = Class.forName("android.os.ServiceManager");
            Method getService = sm.getMethod("getService", String.class);
            IBinder b = (IBinder) getService.invoke(null, "bluetooth_manager");
            
            Class<?> stub = Class.forName("android.bluetooth.IBluetoothManager$Stub");
            Method asInterface = stub.getMethod("asInterface", IBinder.class);
            Object bm = asInterface.invoke(null, b);
            
            Class<?> asClass = Class.forName("android.content.AttributionSource");
            Class<?> bldClass = Class.forName("android.content.AttributionSource$Builder");
            Constructor<?> bldCtor = bldClass.getConstructor(int.class);
            Object bld = bldCtor.newInstance(Process.myUid());
            Method setPkg = bldClass.getMethod("setPackageName", String.class);
            setPkg.invoke(bld, "com.android.shell");
            Method setTag = bldClass.getMethod("setAttributionTag", String.class);
            setTag.invoke(bld, "default");
            Method build = bldClass.getMethod("build");
            Object as = build.invoke(bld);
            
            Class<?> ibmClass = Class.forName("android.bluetooth.IBluetoothManager");
            Constructor<BluetoothAdapter> ctor = BluetoothAdapter.class.getDeclaredConstructor(ibmClass, asClass);
            ctor.setAccessible(true);
            BluetoothAdapter adapter = ctor.newInstance(bm, as);
            
            Field sAdapter = BluetoothAdapter.class.getDeclaredField("sAdapter");
            sAdapter.setAccessible(true);
            sAdapter.set(null, adapter);
            
            Class<?> atClass = Class.forName("android.app.ActivityThread");
            Method systemMain = atClass.getMethod("systemMain");
            Object at = systemMain.invoke(null);
            Method getSystemContext = atClass.getMethod("getSystemContext");
            Context ctx = (Context) getSystemContext.invoke(at);
            
            // Auto pair receiver
            BroadcastReceiver pairReceiver = new BroadcastReceiver() {
                @Override
                public void onReceive(Context context, Intent intent) {
                    if (BluetoothDevice.ACTION_PAIRING_REQUEST.equals(intent.getAction())) {
                        BluetoothDevice device = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
                        System.out.println("Auto-confirming pairing for " + device);
                        try {
                            device.setPairingConfirmation(true);
                            abortBroadcast();
                        } catch (Exception e) {
                            e.printStackTrace();
                        }
                    }
                }
            };
            ctx.registerReceiver(pairReceiver, new IntentFilter(BluetoothDevice.ACTION_PAIRING_REQUEST));
            
            BluetoothDevice dev = adapter.getRemoteDevice("D9:B1:C3:D6:3F:DA");
            System.out.println("Connecting GATT to " + dev.getAddress() + "...");
            
            BluetoothGatt gatt = dev.connectGatt(ctx, false, new BluetoothGattCallback() {
                @Override
                public void onConnectionStateChange(BluetoothGatt gatt, int status, int newState) {
                    System.out.println("GATT STATE CHANGE: status=" + status + " newState=" + newState);
                    if (newState == BluetoothProfile.STATE_CONNECTED) {
                        System.out.println("GATT CONNECTED! Discovering services...");
                        gatt.discoverServices();
                    } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                        System.out.println("GATT DISCONNECTED (status=" + status + ")");
                    }
                }
                @Override
                public void onServicesDiscovered(BluetoothGatt gatt, int status) {
                    System.out.println("GATT SERVICES DISCOVERED! status=" + status);
                    for (BluetoothGattService svc : gatt.getServices()) {
                        System.out.println("  svc: " + svc.getUuid());
                        for (BluetoothGattCharacteristic ch : svc.getCharacteristics()) {
                            System.out.println("    char: " + ch.getUuid() + " props=" + ch.getProperties());
                        }
                    }
                }
            }, BluetoothDevice.TRANSPORT_LE);
            
            Looper.loop();
        } catch (Throwable t) {
            t.printStackTrace(System.out);
        }
    }
}
