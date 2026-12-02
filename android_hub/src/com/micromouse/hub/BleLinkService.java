package com.micromouse.hub;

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
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ServiceInfo;
import android.os.Binder;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;
import android.util.Log;

import java.util.ArrayDeque;
import java.util.Collections;
import java.util.Locale;
import java.util.UUID;

/**
 * Always-Connect BLE Foreground Service for UET Team 16 Micromouse (HM-10 / AT-09).
 * Implements EGM-hardened reliability:
 *  - Strict 1-op-in-flight GATT queue with API 33+ writeCharacteristic/writeDescriptor overloads
 *  - CONNECTION_PRIORITY_HIGH post-discovery
 *  - 500ms -> 1000ms -> 2000ms backoff + 2s MAC-filtered BLE scan recovery after 3x GATT 133
 *  - PARTIAL_WAKE_LOCK while active so Samsung One UI Core Doze never drops 30Hz heartbeat
 *  - Sole owner of E-STOP latch, 30Hz downlink ticker, ModeChannel ACK retry, and ASCII '$' queue
 */
public final class BleLinkService extends Service {
    private static final String TAG = "MicromouseHubBLE";
    private static final String CHANNEL_ID = "micromouse_ble_hub";
    private static final int NOTIF_ID = 1;

    public static final String ROBOT_MAC = "00:35:FF:19:73:FE";
    public static final String ROBOT_NAME = "UET-Team16";
    private static final UUID SERVICE_UUID = UUID.fromString("0000ffe0-0000-1000-8000-00805f9b34fb");
    private static final UUID CHAR_UUID = UUID.fromString("0000ffe1-0000-1000-8000-00805f9b34fb");
    private static final UUID CHAR2_UUID = UUID.fromString("0000ffe2-0000-1000-8000-00805f9b34fb");
    private static final UUID CCCD_UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");
    private static final String[] CHAR_FALLBACKS = {"0000ffe1", "0000fff1", "0000ae01", "0000ae10", "00002af1"};

    private static final long TICK_MS = 33L;          // 30 Hz downlink
    private static final long WRITE_TIMEOUT_MS = 250L;
    private static final long UPLINK_WATCHDOG_MS = 4000L;
    private static final long SCAN_WINDOW_MS = 4000L;

    public final class LocalBinder extends Binder {
        public BleLinkService getService() { return BleLinkService.this; }
    }

    private final IBinder binder = new LocalBinder();
    public final RobotState state = new RobotState();
    public final Protocol.ModeChannel modeChannel = new Protocol.ModeChannel();
    public final PlayEngine playEngine = new PlayEngine();
    private final Protocol.StreamParser parser = new Protocol.StreamParser();
    private final int[] playOut = new int[2];
    private final int[] adasOut = new int[2];

    private Handler handler;
    private BluetoothAdapter adapter;
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic notifyChar;
    private BluetoothGattCharacteristic writeChar;
    private PowerManager.WakeLock wakeLock;
    private NotificationManager notifMgr;

    private boolean running = false;
    private boolean gattReady = false;
    private boolean writing = false;
    private boolean asciiBusy = false;
    private int seq = 0;

    // Backoff & scan-first recovery (matches desktop_hub/config.py: 0.5s * 1.6 -> max 4.0s)
    private long backoffMs = 500L;
    private boolean scanning = false;
    private int scanMisses = 0;
    private BluetoothDevice foundDevice = null;

    // Strict 1-op-in-flight write queue: drive frames replace older drive frames
    private final ArrayDeque<byte[]> txQueue = new ArrayDeque<>();
    private final ArrayDeque<AsciiJob> asciiQueue = new ArrayDeque<>();

    // Drive target from UI (dead-man zeroed on touch release / focus loss)
    private volatile int targetLeftPct = 0;
    private volatile int targetRightPct = 0;
    private volatile boolean targetTurbo = false;

    // Throttled notification updates (<= 0.5 Hz or state transition)
    private int lastNotifLink = -1;
    private String lastNotifFsm = "";
    private long lastNotifMs = 0;

    private static final class AsciiJob {
        final byte[] payload;
        final int repeats;
        final String display;
        AsciiJob(byte[] payload, int repeats, String display) {
            this.payload = payload;
            this.repeats = repeats;
            this.display = display;
        }
    }

    private final Runnable writeTimeoutTask = () -> {
        synchronized (this) {
            if (writing) {
                writing = false;
                state.txDropped++;
                drainWriteQueue();
            }
        }
    };

    private final Runnable tickerTask = new Runnable() {
        @Override
        public void run() {
            if (!running) return;
            onTick30Hz();
            handler.postDelayed(this, TICK_MS);
        }
    };

    private final Runnable reconnectTask = () -> {
        if (running) connectBle();
    };

    private final BroadcastReceiver btReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            String act = intent.getAction();
            if (BluetoothDevice.ACTION_PAIRING_REQUEST.equals(act)) {
                BluetoothDevice dev = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
                if (dev != null && (ROBOT_MAC.equalsIgnoreCase(dev.getAddress())
                        || ROBOT_NAME.equalsIgnoreCase(dev.getName()))) {
                    try {
                        dev.setPin("1234".getBytes());
                        state.addLog("# ble: auto-PIN 1234");
                    } catch (SecurityException e) {
                        Log.w(TAG, "setPin permission denied", e);
                    }
                }
            } else if (BluetoothAdapter.ACTION_STATE_CHANGED.equals(act)) {
                int st = intent.getIntExtra(BluetoothAdapter.EXTRA_STATE, BluetoothAdapter.ERROR);
                if (st == BluetoothAdapter.STATE_ON && running) {
                    backoffMs = 500L;
                    scanMisses = 0;
                    state.addLog("# ble: Bluetooth ON -> quét kết nối lại");
                    scheduleReconnect(400L);
                } else if (st == BluetoothAdapter.STATE_OFF) {
                    stopScanIfNeeded();
                    cleanupGatt("Bluetooth đã tắt");
                }
            }
        }
    };

    private final Protocol.StreamParser.Callback parseCb = new Protocol.StreamParser.Callback() {
        @Override
        public void onTelemetry(float pitch, float roll, float yaw, int encL, int encR,
                                int t0, int t1, int t2, int t3, float vbat, int status,
                                int tseq, int ack, int dnLost) {
            long now = SystemClock.elapsedRealtime();
            state.updateTelemetry(now, pitch, roll, yaw, encL, encR, t0, t1, t2, t3, vbat, status, ack, dnLost);
            modeChannel.onAck(ack, (name, verdict) -> {
                if (state.pendingModeReq != 0
                        && (!"ok".equals(verdict) || Protocol.modeName(state.pendingModeReq).equals(name))) {
                    state.pendingModeReq = 0;
                    state.pendingModeMs = 0;
                }
                state.addLog("# hub: " + name + " -> " + verdict
                        + ("ok".equals(verdict) ? "" : " (" + state.fsmState() + ")"));
            });
            maybeUpdateNotification(now);
        }

        @Override
        public void onLineTelemetry(int leftRaw, int rightRaw, int threshold, int flags) {
            state.updateLine(leftRaw, rightRaw, threshold, flags);
        }

        @Override
        public void onAsciiLine(String line) {
            state.ingestAsciiLine(line);
        }

        @Override
        public void onCrcError() {
            state.crcErrors++;
        }

        @Override
        public void onUplinkLost(int count) {
            state.upLost += count;
        }
    };

    @Override
    public void onCreate() {
        super.onCreate();
        handler = new Handler(Looper.getMainLooper());
        notifMgr = getSystemService(NotificationManager.class);
        createChannel();
        startForegroundCompat(buildNotification("Đang kết nối HM-10..."));

        BluetoothManager bm = (BluetoothManager) getSystemService(Context.BLUETOOTH_SERVICE);
        if (bm != null) adapter = bm.getAdapter();

        PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
        if (pm != null) {
            wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "MicromouseHub::BleWakeLock");
            wakeLock.setReferenceCounted(false);
        }

        IntentFilter filter = new IntentFilter();
        filter.addAction(BluetoothDevice.ACTION_PAIRING_REQUEST);
        filter.addAction(BluetoothAdapter.ACTION_STATE_CHANGED);
        filter.setPriority(IntentFilter.SYSTEM_HIGH_PRIORITY);
        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(btReceiver, filter, Context.RECEIVER_EXPORTED);
        } else {
            registerReceiver(btReceiver, filter);
        }
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (!running) {
            running = true;
            acquireWakeLock();
            handler.post(tickerTask);
            connectBle();
        }
        return START_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return binder;
    }

    @Override
    public void onDestroy() {
        running = false;
        stopPlayMode();
        handler.removeCallbacksAndMessages(null);
        stopScanIfNeeded();
        cleanupGatt("Service dừng");
        releaseWakeLock();
        try { unregisterReceiver(btReceiver); } catch (Exception ignored) {}
        super.onDestroy();
    }

    // ---- Public Control API (called from UI thread) ----

    public void setDriveTarget(int leftPct, int rightPct, boolean turbo) {
        targetLeftPct = Math.max(-100, Math.min(100, leftPct));
        targetRightPct = Math.max(-100, Math.min(100, rightPct));
        targetTurbo = turbo;
        state.turboActive = turbo;
    }

    public void setTurbo(boolean turbo) {
        targetTurbo = turbo;
        state.turboActive = turbo;
    }

    public void zeroDrive() {
        targetLeftPct = 0;
        targetRightPct = 0;
        targetTurbo = false;
        state.turboActive = false;
    }

    public void triggerEstop() {
        stopPlayMode();
        zeroDrive();
        if (!state.estopLatched) {
            state.estopLatched = true;
            state.addLog("# hub: E-STOP CHỐT PHANH!");
            maybeUpdateNotification(SystemClock.elapsedRealtime());
        }
        // Immediately push a BRAKE frame ahead of normal ticker
        if (gattReady) {
            enqueueTx(Protocol.buildCommand(Protocol.CMD_BRAKE, 0, 0, 0, nextSeq()), false);
        }
    }

    public void releaseEstop() {
        if (state.estopLatched) {
            state.estopLatched = false;
            state.addLog("# hub: Nhả chốt E-STOP");
            maybeUpdateNotification(SystemClock.elapsedRealtime());
        }
    }

    public void setSpeedCap(int pct) {
        int clamped = Math.max(15, Math.min(100, pct));
        state.speedCapPct = clamped;
        if (gattReady) {
            enqueueTx(Protocol.buildCommand(Protocol.CMD_SET_SPEED, clamped, 0, 0, nextSeq()), false);
        }
    }

    public void sendMode(int req, int arg) {
        if (req != Protocol.MODE_ARM && state.estopLatched) {
            state.addLog("# hub: Đang chốt E-STOP — nhả phanh trước khi gửi " + Protocol.modeName(req));
            return;
        }
        modeChannel.request(req, arg);
    }

    /**
     * Smart 1-tap mode toggle:
     *  - MANUAL while MANUAL -> toggles back to ARM
     *  - RUN while RUN/START_DELAY -> toggles back to ARM
     *  - RUN while MANUAL/FINISHED/RECOVERY -> queues ARM then RUN
     *  - MANUAL while FINISHED/RECOVERY -> queues ARM then MANUAL
     */
    public void toggleOrRequestMode(int targetMode) {
        if (targetMode != Protocol.MODE_ARM && state.estopLatched) {
            state.addLog("# hub: Đang chốt E-STOP — nhả phanh trước khi gửi " + Protocol.modeName(targetMode));
            return;
        }
        if (targetMode == Protocol.MODE_ARM
                || targetMode == Protocol.MODE_RUN
                || targetMode == Protocol.MODE_RESUME) {
            stopPlayMode();
        }

        String fsm = state.fsmState();
        long now = SystemClock.elapsedRealtime();

        if (targetMode == Protocol.MODE_MANUAL && "MANUAL".equals(fsm)) {
            stopPlayMode();
            state.pendingModeReq = Protocol.MODE_ARM;
            state.pendingModeMs = now;
            modeChannel.request(Protocol.MODE_ARM, 0xFF);
            return;
        }
        if (targetMode == Protocol.MODE_RUN && ("RUN".equals(fsm) || "START_DELAY".equals(fsm))) {
            state.pendingModeReq = Protocol.MODE_ARM;
            state.pendingModeMs = now;
            modeChannel.request(Protocol.MODE_ARM, 0xFF);
            return;
        }
        if (targetMode == Protocol.MODE_RUN
                && ("MANUAL".equals(fsm) || "FINISHED".equals(fsm) || "RECOVERY".equals(fsm))) {
            state.pendingModeReq = Protocol.MODE_RUN;
            state.pendingModeMs = now;
            modeChannel.request(Protocol.MODE_ARM, 0xFF);
            modeChannel.request(Protocol.MODE_RUN, 0xFF);
            return;
        }
        if (targetMode == Protocol.MODE_MANUAL
                && ("FINISHED".equals(fsm) || "RECOVERY".equals(fsm))) {
            state.pendingModeReq = Protocol.MODE_MANUAL;
            state.pendingModeMs = now;
            modeChannel.request(Protocol.MODE_ARM, 0xFF);
            modeChannel.request(Protocol.MODE_MANUAL, 0xFF);
            return;
        }

        state.pendingModeReq = targetMode;
        state.pendingModeMs = now;
        modeChannel.request(targetMode, 0xFF);
    }

    public void startPlayMode(int mode) {
        if (state.estopLatched) {
            state.addLog("# hub: Đang chốt E-STOP — nhả phanh trước khi chạy chế độ chơi");
            return;
        }
        if (mode == PlayEngine.PLAY_NONE || mode == state.activePlayMode) {
            stopPlayMode();
            return;
        }
        if (!"MANUAL".equals(state.fsmState())) {
            toggleOrRequestMode(Protocol.MODE_MANUAL);
        }
        playEngine.start(mode, state, SystemClock.elapsedRealtime());
        state.activePlayMode = playEngine.getMode();
        state.addLog("# play: Bật " + PlayEngine.modeLabel(mode));
    }

    public void startDrawPath(float[] turnDegs, float[] distCms) {
        if (state.estopLatched) {
            state.addLog("# hub: Đang chốt E-STOP — nhả phanh trước khi chạy nét vẽ");
            return;
        }
        if (turnDegs == null || distCms == null || Math.min(turnDegs.length, distCms.length) == 0) {
            stopPlayMode();
            return;
        }
        if (!"MANUAL".equals(state.fsmState())) {
            toggleOrRequestMode(Protocol.MODE_MANUAL);
        }
        playEngine.startDrawPath(turnDegs, distCms, state, SystemClock.elapsedRealtime());
        state.activePlayMode = playEngine.getMode();
        state.addLog("# play: Bắt đầu chạy nét vẽ (" + Math.min(turnDegs.length, distCms.length) + " đoạn)");
    }

    public void stopPlayMode() {
        if (playEngine.isActive() || state.activePlayMode != PlayEngine.PLAY_NONE) {
            playEngine.stop();
            state.activePlayMode = PlayEngine.PLAY_NONE;
            state.addLog("# play: Dừng chế độ chơi");
        }
    }

    public void setAdasEnabled(boolean enabled) {
        state.adasEnabled = enabled;
        state.addLog("# hub: ADAS " + (enabled ? "BẬT" : "TẮT"));
    }

    public void sendAscii(String raw) {
        sendAscii(raw, 2);
    }

    public void sendAscii(String raw, int repeats) {
        if (raw == null) return;
        String trimmed = raw.trim();
        if (trimmed.isEmpty()) return;

        // Route mode aliases through reliable binary MODE channel
        int[] mode = Protocol.modeOf(trimmed);
        if (mode != null) {
            sendMode(mode[0], mode[1]);
            return;
        }
        byte[] payload = Protocol.formatAscii(trimmed, state.snapshotParamIndex());
        if (payload.length > 20) {
            state.addLog("# warn: lệnh > 20B (" + payload.length + "B) có thể bị HM-10 cắt: " + trimmed);
        }
        synchronized (asciiQueue) {
            asciiQueue.offer(new AsciiJob(payload, Math.max(1, repeats), trimmed));
        }
        handler.post(this::pumpAsciiQueue);
    }

    public void applyPreset(int presetIdx) {
        if (presetIdx < 0 || presetIdx >= RobotState.PRESET_VALUES.length) return;
        state.addLog("# hub: Áp dụng preset " + RobotState.PRESET_NAMES[presetIdx]);
        for (Object[] kv : RobotState.PRESET_VALUES[presetIdx]) {
            String k = (String) kv[0];
            float v = (Float) kv[1];
            String valStr = (v == (int) v) ? String.valueOf((int) v) : String.format(Locale.US, "%.3f", v).replaceAll("0+$", "").replaceAll("\\.$", "");
            sendAscii("$SET," + k + "," + valStr, 1);
        }
    }

    public void forceReconnect() {
        backoffMs = 500L;
        scanMisses = 0;
        foundDevice = null;
        stopScanIfNeeded();
        cleanupGatt("Quét & nối lại thủ công...");
        scheduleReconnect(300L);
    }

    // ---- 30 Hz Downlink Ticker ----

    private void onTick30Hz() {
        if (!gattReady) return;
        long now = SystemClock.elapsedRealtime();

        // Uplink watchdog: if connected > 5s and silent > 4s, HM-10 froze -> cleanly reconnect
        long lastActivity = Math.max(state.connectedSinceMs, state.lastRxMs);
        if (lastActivity > 0 && (now - lastActivity) > UPLINK_WATCHDOG_MS && (now - state.connectedSinceMs) > 5000L) {
            state.addLog("# ble: Watchdog mất tín hiệu uplink >4s -> nối lại");
            state.reconnects++;
            cleanupGatt("Mất tín hiệu uplink, đang nối lại...");
            scheduleReconnectWithBackoff();
            return;
        }

        // 1. E-STOP has absolute priority (never paused even during ASCII)
        if (state.estopLatched) {
            state.cmdLeftPct = 0;
            state.cmdRightPct = 0;
            enqueueTx(Protocol.buildCommand(Protocol.CMD_BRAKE, 0, 0, 0, nextSeq()), true);
            return;
        }

        // Pause binary heartbeat briefly during ASCII burst so HM-10 UART RX doesn't drop bytes
        if (asciiBusy) return;

        // Clear stale pending mode indicator after 3s
        if (state.pendingModeReq != 0 && (now - state.pendingModeMs) > 3000L) {
            state.pendingModeReq = 0;
            state.pendingModeMs = 0;
        }

        // 2. Reliable MODE channel
        byte[] modeFrame = modeChannel.pollDue(now, nextSeq(), (name, verdict) -> {
            if (state.pendingModeReq != 0) {
                state.pendingModeReq = 0;
                state.pendingModeMs = 0;
            }
            state.addLog("# hub: " + name + " -> " + verdict);
        });
        if (modeFrame != null) {
            enqueueTx(modeFrame, false);
            return;
        }

        // 3. PlayEngine closed-loop mode
        if (playEngine.isActive()) {
            boolean stillActive = playEngine.step(now, state, playOut);
            if (!stillActive) {
                state.activePlayMode = PlayEngine.PLAY_NONE;
            }
            int sl = playOut[0];
            int sr = playOut[1];
            state.cmdLeftPct = sl;
            state.cmdRightPct = sr;
            enqueueTx(Protocol.buildCommand(Protocol.CMD_DRIVE, sl, sr, 0, nextSeq()), true);
            return;
        }

        // 4. Manual drive or idle heartbeat (keeps STM32 500ms failsafe alive)
        int sl = targetLeftPct;
        int sr = targetRightPct;
        if (state.adasEnabled) {
            PlayEngine.applyAdas(sl, sr, state, adasOut);
            sl = adasOut[0];
            sr = adasOut[1];
        }
        int flags = targetTurbo ? Protocol.FLAG_TURBO : 0;
        state.cmdLeftPct = sl;
        state.cmdRightPct = sr;
        enqueueTx(Protocol.buildCommand(Protocol.CMD_DRIVE, sl, sr, flags, nextSeq()), true);
    }

    private void pumpAsciiQueue() {
        if (asciiBusy || !gattReady) return;
        AsciiJob job;
        synchronized (asciiQueue) {
            job = asciiQueue.poll();
        }
        if (job == null) return;

        asciiBusy = true;
        state.addLog("> " + job.display);
        // 120ms quiet window -> send repeats spaced 180ms -> 80ms tail -> resume heartbeat
        // Total for 1-repeat ($GET/$SET preset) = ~200ms (< 500ms STM32 failsafe!)
        final long startDelay = 100L;
        for (int i = 0; i < job.repeats; i++) {
            final long when = startDelay + i * 160L;
            handler.postDelayed(() -> {
                if (gattReady) sendChunkedAscii(job.payload);
            }, when);
        }
        long doneAt = startDelay + (job.repeats - 1) * 160L + 90L;
        handler.postDelayed(() -> {
            asciiBusy = false;
            pumpAsciiQueue();
        }, doneAt);
    }

    private void sendChunkedAscii(byte[] data) {
        if (data.length <= 20) {
            enqueueTx(data, false);
            return;
        }
        // Chunk >20B into 20B slices spaced 25ms
        int offset = 0;
        int delay = 0;
        while (offset < data.length) {
            int len = Math.min(20, data.length - offset);
            byte[] slice = new byte[len];
            System.arraycopy(data, offset, slice, 0, len);
            final int d = delay;
            handler.postDelayed(() -> enqueueTx(slice, false), d);
            offset += len;
            delay += 25;
        }
    }

    private int nextSeq() {
        seq = (seq + 1) & 0xFF;
        return seq;
    }

    private static boolean isDriveOrBrake(byte[] f) {
        return f != null && f.length == Protocol.DN_LEN
                && (f[0] & 0xFF) == Protocol.DN_SYNC0
                && (f[1] & 0xFF) == Protocol.DN_SYNC1
                && (f[2] == Protocol.CMD_DRIVE || f[2] == Protocol.CMD_BRAKE);
    }

    private synchronized void enqueueTx(byte[] data, boolean droppable) {
        if (!gattReady || data == null || data.length == 0) return;
        if (droppable && txQueue.size() >= 2) {
            // Drop oldest drive/brake frame to keep latency < 33ms
            txQueue.removeIf(BleLinkService::isDriveOrBrake);
        }
        txQueue.offer(data);
        drainWriteQueue();
    }

    private synchronized void drainWriteQueue() {
        if (!gattReady || writing || txQueue.isEmpty() || gatt == null || writeChar == null) return;
        byte[] data = txQueue.poll();
        if (data == null) return;

        int props = writeChar.getProperties();
        int writeType = ((props & BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0)
                ? BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                : BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT;

        writing = true;
        boolean ok = false;
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                int res = gatt.writeCharacteristic(writeChar, data, writeType);
                ok = (res == BluetoothStatusCodes.SUCCESS);
            } else {
                writeChar.setValue(data);
                writeChar.setWriteType(writeType);
                ok = gatt.writeCharacteristic(writeChar);
            }
        } catch (SecurityException e) {
            Log.e(TAG, "writeCharacteristic SecurityException", e);
        }

        if (ok) {
            state.txFrames++;
            handler.removeCallbacks(writeTimeoutTask);
            handler.postDelayed(writeTimeoutTask, WRITE_TIMEOUT_MS);
        } else {
            writing = false;
            state.txDropped++;
            handler.postDelayed(this::drainWriteQueue, 20L);
        }
    }

    // ---- BLE Connection & Scan-First Always-Connect Recovery ----

    private void connectBle() {
        handler.removeCallbacks(reconnectTask);
        if (!running) return;
        if (adapter == null || !adapter.isEnabled()) {
            state.linkState = RobotState.LINK_DISCONNECTED;
            state.linkDetail = "Bluetooth đang tắt";
            maybeUpdateNotification(SystemClock.elapsedRealtime());
            scheduleReconnect(2000L);
            return;
        }
        if (gatt != null || scanning) return;

        // If we already have a freshly scanned BluetoothDevice (with cached LE addr type), connect directly
        if (foundDevice != null) {
            BluetoothDevice dev = foundDevice;
            foundDevice = null;
            connectDirect(dev);
            return;
        }
        // Otherwise scan for UET-Team16 / 00:35:FF:19:73:FE first so MediaTek caches LE address type (prevents GATT 133)
        startDiscoveryScan();
    }

    private void connectDirect(BluetoothDevice dev) {
        if (!running || gatt != null) return;
        state.linkState = RobotState.LINK_CONNECTING;
        state.deviceMac = dev.getAddress();
        state.linkDetail = "Đang nối " + state.deviceName + " (" + state.deviceMac + ")...";
        maybeUpdateNotification(SystemClock.elapsedRealtime());
        Log.i(TAG, "connectGatt -> " + state.deviceName + " [" + state.deviceMac + "]");

        try {
            gatt = dev.connectGatt(this, false, gattCallback, BluetoothDevice.TRANSPORT_LE);
            if (gatt == null) {
                scheduleReconnectWithBackoff();
            }
        } catch (SecurityException e) {
            state.linkState = RobotState.LINK_DISCONNECTED;
            state.linkDetail = "Thiếu quyền Bluetooth";
            state.addLog("# err: Chưa cấp quyền BLUETOOTH_CONNECT");
        } catch (IllegalArgumentException e) {
            state.linkState = RobotState.LINK_DISCONNECTED;
            state.linkDetail = "MAC không hợp lệ";
        }
    }

    private void scheduleReconnect(long delayMs) {
        handler.removeCallbacks(reconnectTask);
        if (running) handler.postDelayed(reconnectTask, delayMs);
    }

    private void scheduleReconnectWithBackoff() {
        long d = backoffMs;
        // 0.5s -> 0.8s -> 1.3s -> 2.0s -> 3.2s -> 4.0s cap (prevents HM-10 clone wedging)
        backoffMs = Math.min(4000L, Math.round(backoffMs * 1.6));
        scheduleReconnect(d);
    }

    private void startDiscoveryScan() {
        if (scanning || adapter == null || !adapter.isEnabled()) {
            scheduleReconnectWithBackoff();
            return;
        }
        BluetoothLeScanner scanner = adapter.getBluetoothLeScanner();
        if (scanner == null) {
            // Fallback direct connect to configured MAC
            connectDirect(adapter.getRemoteDevice(ROBOT_MAC));
            return;
        }
        scanning = true;
        state.linkState = RobotState.LINK_CONNECTING;
        state.linkDetail = "Đang quét " + ROBOT_NAME + "...";
        maybeUpdateNotification(SystemClock.elapsedRealtime());

        try {
            // Unfiltered low-latency scan + software match by name "UET-Team16" OR MAC "00:35:FF:19:73:FE"
            // (Samsung/MediaTek hardware scan filters sometimes miss legacy HM-10/AT-09 adv packets)
            ScanSettings settings = new ScanSettings.Builder()
                    .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build();
            scanner.startScan(null, settings, scanCallback);
            handler.postDelayed(() -> {
                if (scanning) {
                    stopScanIfNeeded();
                    scanMisses++;
                    if (scanMisses % 2 == 1) {
                        // Every other miss, try direct connect to configured MAC in case adv was missed
                        Log.i(TAG, "Scan timeout, trying direct MAC " + ROBOT_MAC);
                        connectDirect(adapter.getRemoteDevice(ROBOT_MAC));
                    } else {
                        state.linkState = RobotState.LINK_DISCONNECTED;
                        state.linkDetail = "Chưa thấy " + ROBOT_NAME + " — quét lại...";
                        scheduleReconnectWithBackoff();
                    }
                }
            }, SCAN_WINDOW_MS);
        } catch (SecurityException e) {
            scanning = false;
            state.linkState = RobotState.LINK_DISCONNECTED;
            state.linkDetail = "Thiếu quyền BLUETOOTH_SCAN";
            state.addLog("# err: Chưa cấp quyền BLUETOOTH_SCAN");
        }
    }

    private void stopScanIfNeeded() {
        if (!scanning) return;
        scanning = false;
        try {
            BluetoothLeScanner scanner = adapter != null ? adapter.getBluetoothLeScanner() : null;
            if (scanner != null) scanner.stopScan(scanCallback);
        } catch (Exception ignored) {}
    }

    private final ScanCallback scanCallback = new ScanCallback() {
        @Override
        public void onScanResult(int callbackType, ScanResult result) {
            if (!scanning || result == null) return;
            BluetoothDevice dev = result.getDevice();
            if (dev == null) return;
            String addr = dev.getAddress();
            String name = null;
            try {
                name = dev.getName();
            } catch (SecurityException ignored) {}
            if ((name == null || name.isEmpty()) && result.getScanRecord() != null) {
                name = result.getScanRecord().getDeviceName();
            }
            boolean matchMac = ROBOT_MAC.equalsIgnoreCase(addr);
            boolean matchName = name != null && name.toUpperCase(Locale.US).contains("UET-TEAM16");
            if (matchMac || matchName) {
                stopScanIfNeeded();
                scanMisses = 0;
                state.deviceName = (name != null && !name.isEmpty()) ? name : ROBOT_NAME;
                state.deviceMac = addr;
                state.rssi = result.getRssi();
                foundDevice = dev;
                Log.i(TAG, "Found robot via scan: " + state.deviceName + " [" + addr + "] RSSI=" + state.rssi);
                // 150ms HCI settle delay after stopScan before connectGatt (MediaTek stability)
                handler.postDelayed(() -> connectBle(), 150L);
            }
        }
    };

    private synchronized void cleanupGatt(String reason) {
        gattReady = false;
        writing = false;
        asciiBusy = false;
        txQueue.clear();
        handler.removeCallbacks(writeTimeoutTask);
        if (gatt != null) {
            try { gatt.close(); } catch (Exception ignored) {}
            gatt = null;
        }
        notifyChar = null;
        writeChar = null;
        parser.reset();
        state.linkState = RobotState.LINK_DISCONNECTED;
        state.linkDetail = reason;
        state.connectedSinceMs = 0;
        maybeUpdateNotification(SystemClock.elapsedRealtime());
    }

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override
        public void onConnectionStateChange(BluetoothGatt g, int status, int newState) {
            Log.i(TAG, "onConnectionStateChange status=" + status + " newState=" + newState);
            if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                backoffMs = 500L;
                state.linkDetail = "Đang tìm dịch vụ FFE0...";
                try {
                    g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH);
                    // 200ms post-connect delay before discoverServices prevents empty GATT table on HM-10 clones
                    handler.postDelayed(() -> {
                        if (gatt == g) {
                            try { g.discoverServices(); } catch (SecurityException ignored) {}
                        }
                    }, 200L);
                } catch (SecurityException e) {
                    cleanupGatt("Lỗi quyền GATT");
                }
            } else {
                state.reconnects++;
                cleanupGatt("Mất kết nối (st=" + status + "), đang quét lại...");
                scheduleReconnectWithBackoff();
            }
        }

        @Override
        public void onServicesDiscovered(BluetoothGatt g, int status) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                cleanupGatt("Lỗi discoverServices (" + status + ")");
                scheduleReconnectWithBackoff();
                return;
            }
            BluetoothGattService svc = g.getService(SERVICE_UUID);
            BluetoothGattCharacteristic c1 = svc != null ? svc.getCharacteristic(CHAR_UUID) : null;
            BluetoothGattCharacteristic c2 = svc != null ? svc.getCharacteristic(CHAR2_UUID) : null;

            if (c1 == null) {
                // Fallback match against known AT-09/HM-10 clone UUIDs
                for (BluetoothGattService s : g.getServices()) {
                    for (BluetoothGattCharacteristic c : s.getCharacteristics()) {
                        String u = c.getUuid().toString().toLowerCase(Locale.US);
                        for (String prefix : CHAR_FALLBACKS) {
                            if (u.startsWith(prefix)) {
                                c1 = c;
                                break;
                            }
                        }
                        if (c1 != null) break;
                    }
                    if (c1 != null) break;
                }
            }
            if (c1 == null) {
                for (BluetoothGattService s : g.getServices()) {
                    for (BluetoothGattCharacteristic c : s.getCharacteristics()) {
                        if ((c.getProperties() & BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0) {
                            c1 = c;
                            break;
                        }
                    }
                    if (c1 != null) break;
                }
            }

            if (c1 == null) {
                cleanupGatt("Không thấy GATT FFE1 — thử lại");
                scheduleReconnectWithBackoff();
                return;
            }

            notifyChar = c1;
            int writableMask = BluetoothGattCharacteristic.PROPERTY_WRITE
                    | BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE;
            if ((c1.getProperties() & writableMask) != 0) {
                writeChar = c1;
            } else if (c2 != null && (c2.getProperties() & writableMask) != 0) {
                writeChar = c2;
            } else {
                writeChar = c1;
            }

            try {
                g.setCharacteristicNotification(notifyChar, true);
                BluetoothGattDescriptor desc = notifyChar.getDescriptor(CCCD_UUID);
                if (desc != null) {
                    boolean ok;
                    if (Build.VERSION.SDK_INT >= 33) {
                        ok = g.writeDescriptor(desc, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
                                == BluetoothStatusCodes.SUCCESS;
                    } else {
                        desc.setValue(BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                        ok = g.writeDescriptor(desc);
                    }
                    if (!ok) {
                        markReady();
                    }
                } else {
                    markReady();
                }
            } catch (SecurityException e) {
                cleanupGatt("Thiếu quyền notify");
            }
        }

        @Override
        public void onDescriptorWrite(BluetoothGatt g, BluetoothGattDescriptor descriptor, int status) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                markReady();
            } else {
                cleanupGatt("Lỗi CCCD (" + status + ")");
                scheduleReconnectWithBackoff();
            }
        }

        @Override
        public void onCharacteristicChanged(BluetoothGatt g, BluetoothGattCharacteristic ch, byte[] value) {
            if (value != null && value.length > 0) {
                parser.feed(value, parseCb);
            }
        }

        @SuppressWarnings("deprecation")
        @Override
        public void onCharacteristicChanged(BluetoothGatt g, BluetoothGattCharacteristic ch) {
            if (Build.VERSION.SDK_INT < 33) {
                byte[] val = ch.getValue();
                if (val != null && val.length > 0) {
                    parser.feed(val, parseCb);
                }
            }
        }

        @Override
        public void onCharacteristicWrite(BluetoothGatt g, BluetoothGattCharacteristic ch, int status) {
            handler.removeCallbacks(writeTimeoutTask);
            synchronized (BleLinkService.this) {
                writing = false;
                drainWriteQueue();
            }
        }
    };

    private synchronized void markReady() {
        gattReady = true;
        state.linkState = RobotState.LINK_CONNECTED;
        state.linkDetail = state.deviceName + " · " + state.deviceMac;
        state.connectedSinceMs = SystemClock.elapsedRealtime();
        state.addLog("# ble: Đã kết nối " + state.deviceName + " (" + state.deviceMac + ", RSSI " + state.rssi + " dBm)");
        maybeUpdateNotification(state.connectedSinceMs);
        // Push current speed cap so robot matches hub
        enqueueTx(Protocol.buildCommand(Protocol.CMD_SET_SPEED, state.speedCapPct, 0, 0, nextSeq()), false);
        drainWriteQueue();
    }

    // ---- Foreground Notification & WakeLock ----

    private void createChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && notifMgr != null) {
            NotificationChannel ch = new NotificationChannel(
                    CHANNEL_ID, "Micromouse Always-Connect BLE", NotificationManager.IMPORTANCE_LOW);
            ch.setShowBadge(false);
            notifMgr.createNotificationChannel(ch);
        }
    }

    private Notification buildNotification(String text) {
        Intent open = new Intent(this, MainActivity.class);
        open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        PendingIntent pi = PendingIntent.getActivity(this, 0, open,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Notification.Builder b = (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O)
                ? new Notification.Builder(this, CHANNEL_ID)
                : new Notification.Builder(this);
        return b.setContentTitle("Micromouse Hub · Team 16")
                .setContentText(text)
                .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
                .setContentIntent(pi)
                .setOngoing(true)
                .build();
    }

    private void startForegroundCompat(Notification n) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIF_ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        } else {
            startForeground(NOTIF_ID, n);
        }
    }

    private void maybeUpdateNotification(long nowMs) {
        int link = state.linkState;
        String fsm = state.estopLatched ? "E-STOP" : state.fsmState();
        if (link == lastNotifLink && fsm.equals(lastNotifFsm) && (nowMs - lastNotifMs) < 2500L) {
            return;
        }
        lastNotifLink = link;
        lastNotifFsm = fsm;
        lastNotifMs = nowMs;

        String txt;
        if (link == RobotState.LINK_CONNECTED) {
            txt = String.format(Locale.US, "ĐÃ NỐI · %s · %.1fV", fsm, state.vbatV);
        } else if (link == RobotState.LINK_CONNECTING) {
            txt = "Đang kết nối HM-10...";
        } else {
            txt = state.linkDetail;
        }
        if (notifMgr != null) {
            notifMgr.notify(NOTIF_ID, buildNotification(txt));
        }
    }

    private void acquireWakeLock() {
        try {
            if (wakeLock != null && !wakeLock.isHeld()) {
                wakeLock.acquire();
            }
        } catch (Exception ignored) {}
    }

    private void releaseWakeLock() {
        try {
            if (wakeLock != null && wakeLock.isHeld()) {
                wakeLock.release();
            }
        } catch (Exception ignored) {}
    }
}
