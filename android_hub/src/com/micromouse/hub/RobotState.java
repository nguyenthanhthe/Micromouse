package com.micromouse.hub;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Shared thread-safe telemetry, parameter, and log state owned by BleLinkService.
 * Primitive fields avoid per-frame object allocation at 10Hz on MediaTek Helio P35.
 */
public final class RobotState {
    public static final int LINK_DISCONNECTED = 0;
    public static final int LINK_CONNECTING = 1;
    public static final int LINK_CONNECTED = 2;

    public static final int MAX_LOGS = 200;

    // Link state
    public volatile int linkState = LINK_DISCONNECTED;
    public volatile String linkDetail = "Đang quét UET-Team16...";
    public volatile String deviceName = "UET-Team16";
    public volatile String deviceMac = "00:35:FF:19:73:FE";
    public volatile int rssi = 0;
    public volatile long connectedSinceMs = 0;
    public volatile long lastRxMs = 0;
    public volatile int reconnects = 0;
    public volatile int rxFrames = 0;
    public volatile int txFrames = 0;
    public volatile int txDropped = 0;
    public volatile int crcErrors = 0;
    public volatile int upLost = 0;
    public volatile int dnLost = 0;
    private int lastDnLostRaw = -1;

    // Live 20B telemetry
    public volatile boolean hasTelemetry = false;
    public volatile float pitchDeg = 0f;
    public volatile float rollDeg = 0f;
    public volatile float yawDeg = 0f;
    public volatile int encL = 0;
    public volatile int encR = 0;
    public volatile int tof0 = 255, tof1 = 255, tof2 = 255, tof3 = 255;
    public volatile float vbatV = 0f;
    public volatile int status = 0;
    public volatile int lastAck = 0;

    // Live 10B line telemetry
    public volatile boolean hasLine = false;
    public volatile int lineLeftRaw = 0;
    public volatile int lineRightRaw = 0;
    public volatile int lineThreshold = 1800;
    public volatile int lineFlags = 0;

    // Control state (Service is sole owner)
    public volatile boolean estopLatched = false;
    public volatile int speedCapPct = 40;
    public volatile boolean turboActive = false;
    public volatile int cmdLeftPct = 0;
    public volatile int cmdRightPct = 0;
    public volatile boolean adasEnabled = false;
    public volatile int activePlayMode = PlayEngine.PLAY_NONE;
    public volatile int pendingModeReq = 0;
    public volatile long pendingModeMs = 0;

    // Rx rate estimation
    private long hzWindowStartMs = 0;
    private int hzWindowFrames = 0;
    public volatile float rxHz = 0f;

    // Params ($P,<NAME>,<VAL>[,<IDX>]) and ring log
    private final LinkedHashMap<String, Float> params = new LinkedHashMap<>();
    private final LinkedHashMap<String, Integer> paramIndex = new LinkedHashMap<>();
    public volatile int expectedParamCount = -1;
    public volatile int paramsVersion = 0;

    private final String[] logRing = new String[MAX_LOGS];
    private int logHead = 0;
    private int logCount = 0;
    public volatile int logVersion = 0;

    // Built-in presets matching desktop_hub/core/params_meta.py
    public static final String[] PRESET_NAMES = {
            "Safe 18", "Fast 32", "Race 45"
    };
    public static final Object[][][] PRESET_VALUES = {
            {
                    {"CRUISE", 18.0f}, {"ACCEL", 90.0f}, {"DECEL", 120.0f},
                    {"OMEGA_MAX", 4.2f}, {"ALAT", 350.0f},
                    {"LA_MIN", 7.5f}, {"LA_MAX", 13.0f}, {"LA_KV", 0.20f},
                    {"XTEK", 0.55f}, {"YAW_K", 0.35f}, {"EARLY_MAX", 420.0f}
            },
            {
                    {"CRUISE", 32.0f}, {"ACCEL", 140.0f}, {"DECEL", 170.0f},
                    {"OMEGA_MAX", 6.0f}, {"ALAT", 480.0f},
                    {"LA_MIN", 8.0f}, {"LA_MAX", 16.0f}, {"LA_KV", 0.25f},
                    {"XTEK", 0.40f}, {"YAW_K", 0.40f}, {"EARLY_MAX", 450.0f}
            },
            {
                    {"CRUISE", 45.0f}, {"ACCEL", 180.0f}, {"DECEL", 220.0f},
                    {"OMEGA_MAX", 7.2f}, {"ALAT", 580.0f},
                    {"LA_MIN", 8.5f}, {"LA_MAX", 18.0f}, {"LA_KV", 0.28f},
                    {"XTEK", 0.35f}, {"YAW_K", 0.45f}, {"EARLY_MAX", 450.0f}
            }
    };

    public void updateTelemetry(long nowMs, float pitch, float roll, float yaw,
                                int el, int er, int t0, int t1, int t2, int t3,
                                float vbat, int st, int ack, int dnLostRaw) {
        this.pitchDeg = pitch;
        this.rollDeg = roll;
        this.yawDeg = yaw;
        this.encL = el;
        this.encR = er;
        this.tof0 = t0;
        this.tof1 = t1;
        this.tof2 = t2;
        this.tof3 = t3;
        this.vbatV = vbat;
        this.status = st;
        this.lastAck = ack;
        this.hasTelemetry = true;
        this.lastRxMs = nowMs;
        this.rxFrames++;

        if (lastDnLostRaw >= 0) {
            int delta = (dnLostRaw - lastDnLostRaw) & 0xFF;
            if (delta < Protocol.SEQ_RESYNC) {
                this.dnLost += delta;
            }
        }
        lastDnLostRaw = dnLostRaw;

        if (hzWindowStartMs == 0) hzWindowStartMs = nowMs;
        hzWindowFrames++;
        long dt = nowMs - hzWindowStartMs;
        if (dt >= 1000L) {
            rxHz = (hzWindowFrames * 1000.0f) / dt;
            hzWindowStartMs = nowMs;
            hzWindowFrames = 0;
        }
    }

    public void updateLine(int leftRaw, int rightRaw, int threshold, int flags) {
        this.lineLeftRaw = leftRaw;
        this.lineRightRaw = rightRaw;
        this.lineThreshold = threshold;
        this.lineFlags = flags;
        this.hasLine = true;
    }

    public String fsmState() {
        return hasTelemetry ? Protocol.fsmName(status) : "--";
    }

    public boolean isFailsafe() { return hasTelemetry && (status & Protocol.ST_FAILSAFE) != 0; }
    public boolean isVbatLow() { return hasTelemetry && ((status & Protocol.ST_VBAT_LOW) != 0 || (vbatV > 0.5f && vbatV < 6.6f)); }
    public boolean isSw3Held() { return hasTelemetry && (status & Protocol.ST_BTN_SW3) != 0; }
    public boolean isLeftTape() { return hasLine && (lineFlags & Protocol.LINE_LEFT_TAPE) != 0; }
    public boolean isLineGuardActive() { return hasLine && (lineFlags & Protocol.LINE_GUARD_ACTIVE) != 0; }

    public synchronized void addLog(String line) {
        logRing[logHead] = line;
        logHead = (logHead + 1) % MAX_LOGS;
        if (logCount < MAX_LOGS) logCount++;
        logVersion++;
    }

    public synchronized void clearLogs() {
        logHead = 0;
        logCount = 0;
        logVersion++;
    }

    public synchronized List<String> snapshotLogs() {
        List<String> out = new ArrayList<>(logCount);
        int start = (logHead - logCount + MAX_LOGS) % MAX_LOGS;
        for (int i = 0; i < logCount; i++) {
            out.add(logRing[(start + i) % MAX_LOGS]);
        }
        return out;
    }

    /** Parse ASCII line from STM32: $P,<NAME>,<VAL>[,<IDX>]*XX, $ACK,GET,<n>, $LINE,... */
    public void ingestAsciiLine(String line) {
        addLog(line);
        if (!line.startsWith("$")) return;
        String body = line;
        int star = body.indexOf('*');
        if (star >= 0) body = body.substring(0, star);
        String[] parts = body.split(",");
        if (parts.length == 0) return;
        String tag = parts[0].toUpperCase();

        if ("$P".equals(tag) && parts.length >= 3) {
            String name = parts[1].trim().toUpperCase();
            try {
                float val = Float.parseFloat(parts[2].trim());
                Integer idx = null;
                if (parts.length >= 4) {
                    try { idx = Integer.parseInt(parts[3].trim()); } catch (NumberFormatException ignored) {}
                }
                synchronized (this) {
                    params.put(name, val);
                    if (idx != null) paramIndex.put(name, idx);
                    paramsVersion++;
                }
            } catch (NumberFormatException ignored) {}
        } else if ("$ACK".equals(tag) && parts.length >= 3 && "GET".equalsIgnoreCase(parts[1])) {
            try {
                expectedParamCount = Integer.parseInt(parts[2].trim());
            } catch (NumberFormatException ignored) {}
        } else if ("$LINE".equals(tag) && parts.length >= 4) {
            try {
                int l = Integer.parseInt(parts[1].trim());
                int r = Integer.parseInt(parts[2].trim());
                int thr = parts.length >= 5 ? Integer.parseInt(parts[4].trim()) : lineThreshold;
                int flags = parts.length >= 6 ? Integer.parseInt(parts[5].trim()) : lineFlags;
                updateLine(l, r, thr, flags);
            } catch (NumberFormatException ignored) {}
        }
    }

    public synchronized Map<String, Float> snapshotParams() {
        return new LinkedHashMap<>(params);
    }

    public synchronized Map<String, Integer> snapshotParamIndex() {
        return new LinkedHashMap<>(paramIndex);
    }
}
