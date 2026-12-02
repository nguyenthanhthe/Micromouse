package com.micromouse.hub;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.provider.Settings;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.ArrayAdapter;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import android.widget.ViewFlipper;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * Lightweight Native Android Cockpit v2.0 for UET Team 16 Micromouse.
 * Raycast GetDesign aesthetic, 4 zero-bloat tabs (Lái / Nghịch / Cảm biến / Tham số & Log),
 * 1-hand driving (Joystick + Tilt + ADAS + tap-to-toggle Turbo & 4-mode FSM),
 * Always-Connect BLE ForegroundService, Volume-Down instant E-STOP.
 */
public final class MainActivity extends Activity implements SensorEventListener {
    private static final int REQ_PERMS = 101;
    private static final long UI_REFRESH_MS = 100L; // 10 Hz
    private static final String PREFS_NAME = "mm_hub_prefs";
    private static final String KEY_DRIVE_ORDER = "drive_order";
    private static final String KEY_PLAY_ORDER = "play_order";

    private BleLinkService service;
    private boolean bound = false;
    private final Handler uiHandler = new Handler(Looper.getMainLooper());

    // Persistent Top Bar
    private View linkDot;
    private TextView tvLink, tvFsm, tvVbat, tvLineTop, btnEditLayout, btnEstop;
    private LinearLayout hwAlertBar, editBannerBar;
    private TextView tvHwAlert;

    // Draggable Containers (Drive + Playground)
    private DraggableContainer driveContainer;
    private DraggableContainer playContainer;
    private boolean editLayoutMode = false;

    // Navigation & Flipper (4 tabs)
    private ViewFlipper flipper;
    private final TextView[] navBtns = new TextView[4];
    private int currentTab = 0;

    // Tab 0: Drive
    private JoystickView joystick;
    private TextView tvDriveLR, btnTurbo, btnAdas, btnTilt;
    private final TextView[] modeBtns = new TextView[4];
    private static final String[] MODE_LABELS = {"ARM", "MANUAL", "RUN", "RESUME"};
    private static final int[] MODE_CODES = {
            Protocol.MODE_ARM, Protocol.MODE_MANUAL, Protocol.MODE_RUN, Protocol.MODE_RESUME
    };
    private static final int[] MODE_COLORS = {UiKit.C_INK, UiKit.C_BLUE, UiKit.C_GREEN, UiKit.C_YELLOW};
    private static final int[] MODE_SOFT = {0x26FFFFFF, UiKit.C_BLUE_SOFT, UiKit.C_GREEN_SOFT, UiKit.C_YELLOW_SOFT};

    private boolean turboOn = false;
    private boolean tiltOn = false;
    private boolean tiltCalibrated = false;
    private float tiltZeroX = 0f, tiltZeroY = 0f;
    private SensorManager sensorMgr;
    private Sensor accelSensor;

    private final TextView[] capBtns = new TextView[4];
    private static final int[] CAP_PRESETS = {20, 40, 70, 100};

    // Tab 1: Playground (Nghịch)
    private RadarDrawView radarDrawView;
    private TextView tvPlayStatus, btnPlayStop, btnRunPath;
    private final TextView[] playBtns = new TextView[7];
    private static final int[] PLAY_BTN_MODES = {
            PlayEngine.PLAY_FOLLOW_ME, PlayEngine.PLAY_ROOMBA, PlayEngine.PLAY_MINI_SUMO,
            PlayEngine.PLAY_SPIN_180, PlayEngine.PLAY_SPIN_360, PlayEngine.PLAY_FIGURE_8, PlayEngine.PLAY_DANCE
    };
    private static final int[] PLAY_BTN_COLORS = {
            UiKit.C_GREEN, UiKit.C_BLUE, UiKit.C_RED,
            UiKit.C_YELLOW, UiKit.C_YELLOW, UiKit.C_BLUE, UiKit.C_GREEN
    };

    // Tab 2: Sensors
    private final ProgressBar[] tofBars = new ProgressBar[4];
    private final TextView[] tofVals = new TextView[4];
    private TextView tvImu, tvEnc, tvLineDetail, tvBleStats;
    private ProgressBar lineBar;

    // Tab 3: Tune & Log
    private ListView paramList;
    private ArrayAdapter<String> paramAdapter;
    private final List<String> paramKeys = new ArrayList<>();
    private final List<String> paramRows = new ArrayList<>();
    private int lastParamsVer = -1;

    private TextView tvLog;
    private ScrollView logScroll;
    private EditText etCmd;
    private String logFilter = "all";
    private int lastLogVer = -1;

    private final ServiceConnection conn = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder binder) {
            service = ((BleLinkService.LocalBinder) binder).getService();
            bound = true;
            syncSpeedCapHighlight();
            setTurboState(service.state.turboActive);
            syncAdasUi();
            refreshUi();
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            bound = false;
            service = null;
        }
    };

    private final Runnable uiTicker = new Runnable() {
        @Override
        public void run() {
            refreshUi();
            uiHandler.postDelayed(this, UI_REFRESH_MS);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setStatusBarColor(UiKit.C_CANVAS);
        getWindow().setNavigationBarColor(UiKit.C_SURFACE);

        sensorMgr = (SensorManager) getSystemService(Context.SENSOR_SERVICE);
        if (sensorMgr != null) {
            accelSensor = sensorMgr.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        }

        setContentView(buildRootView());
        requestNeededPermissions();
        startAndBindService();
    }

    @Override
    protected void onResume() {
        super.onResume();
        uiHandler.post(uiTicker);
    }

    @Override
    protected void onPause() {
        super.onPause();
        uiHandler.removeCallbacks(uiTicker);
        setTiltState(false);
        setTurboState(false);
        if (joystick != null) joystick.releaseStick();
        if (service != null) service.zeroDrive();
    }

    @Override
    protected void onDestroy() {
        setTiltState(false);
        if (bound) {
            try { unbindService(conn); } catch (Exception ignored) {}
            bound = false;
        }
        super.onDestroy();
    }

    /** Hardware Volume-Down -> Instant blind E-STOP even when an EditText has focus. */
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_VOLUME_DOWN && event.getAction() == KeyEvent.ACTION_DOWN) {
            if (service != null) {
                if (btnEstop != null) btnEstop.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                service.triggerEstop();
                setTiltState(false);
                setTurboState(false);
                if (joystick != null) joystick.setEstop(true);
                Toast.makeText(this, "E-STOP (Phím giảm âm lượng)", Toast.LENGTH_SHORT).show();
                refreshUi();
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    // ---- Tilt Accelerometer Steering ----

    private void setTiltState(boolean enabled) {
        if (enabled && accelSensor == null) {
            Toast.makeText(this, "Thiết bị không có cảm biến gia tốc", Toast.LENGTH_SHORT).show();
            return;
        }
        tiltOn = enabled;
        tiltCalibrated = false;
        if (sensorMgr != null && accelSensor != null) {
            if (enabled) {
                sensorMgr.registerListener(this, accelSensor, SensorManager.SENSOR_DELAY_GAME);
                if (service != null && !"MANUAL".equals(service.state.fsmState())) {
                    service.toggleOrRequestMode(Protocol.MODE_MANUAL);
                }
            } else {
                sensorMgr.unregisterListener(this);
                if (service != null) service.zeroDrive();
            }
        }
        if (btnTilt != null) {
            btnTilt.setText(tiltOn ? "📱 NGHIÊNG ON" : "📱 LÁI NGHIÊNG");
            btnTilt.setBackground(UiKit.box(this,
                    tiltOn ? UiKit.C_BLUE_SOFT : UiKit.C_SURFACE,
                    tiltOn ? UiKit.C_BLUE : UiKit.C_HAIRLINE, 6));
            btnTilt.setTextColor(tiltOn ? UiKit.C_BLUE : UiKit.C_BODY);
        }
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (!tiltOn || service == null || service.state.estopLatched || currentTab != 0) return;
        float ax = event.values[0]; // +left, -right
        float ay = event.values[1]; // +upright, -flat/forward
        if (!tiltCalibrated) {
            tiltZeroX = ax;
            tiltZeroY = ay;
            tiltCalibrated = true;
            return;
        }
        // Steering: tilt phone left -> ax increases -> steer negative (left)
        float dx = -(ax - tiltZeroX) / 4.2f;
        // Throttle: tilt top of phone forward (away from user) -> ay decreases -> forward (+)
        float dy = -(ay - tiltZeroY) / 4.2f;

        dx = Math.max(-1f, Math.min(1f, dx));
        dy = Math.max(-1f, Math.min(1f, dy));
        if (Math.abs(dx) < 0.14f) dx = 0f;
        if (Math.abs(dy) < 0.14f) dy = 0f;

        float cap = turboOn ? Math.min(100f, service.state.speedCapPct * 1.6f) : service.state.speedCapPct;
        float steer = (float) (Math.signum(dx) * Math.pow(Math.abs(dx), 1.5));
        float l = (dy + steer * 0.75f) * cap;
        float r = (dy - steer * 0.75f) * cap;
        float mx = Math.max(Math.abs(l), Math.abs(r));
        if (mx > 100f) {
            l = l * 100f / mx;
            r = r * 100f / mx;
        }
        service.setDriveTarget(Math.round(l), Math.round(r), turboOn);
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {}

    private void requestNeededPermissions() {
        List<String> req = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= 31) {
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED)
                req.add(Manifest.permission.BLUETOOTH_CONNECT);
            if (checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) != PackageManager.PERMISSION_GRANTED)
                req.add(Manifest.permission.BLUETOOTH_SCAN);
        } else {
            if (checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED)
                req.add(Manifest.permission.ACCESS_FINE_LOCATION);
        }
        if (Build.VERSION.SDK_INT >= 33) {
            if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
                req.add(Manifest.permission.POST_NOTIFICATIONS);
        }
        if (!req.isEmpty()) {
            requestPermissions(req.toArray(new String[0]), REQ_PERMS);
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_PERMS && service != null) {
            service.forceReconnect();
        }
    }

    private void startAndBindService() {
        Intent i = new Intent(this, BleLinkService.class);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            startForegroundService(i);
        } else {
            startService(i);
        }
        bindService(i, conn, Context.BIND_AUTO_CREATE);
    }

    // =========================================================================
    // UI Construction (Raycast GetDesign Tokens)
    // =========================================================================

    private View buildRootView() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(UiKit.C_CANVAS);

        root.addView(buildTopStrip());
        root.addView(buildEditBannerBar());
        root.addView(buildHwAlertBar());
        root.addView(UiKit.hDivider(this));

        flipper = new ViewFlipper(this);
        LinearLayout.LayoutParams fpLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f);
        flipper.addView(buildDriveTab());
        flipper.addView(buildPlaygroundTab());
        flipper.addView(buildSensorsTab());
        flipper.addView(buildTuneLogTab());
        root.addView(flipper, fpLp);

        root.addView(UiKit.hDivider(this));
        root.addView(buildBottomNav());
        return root;
    }

    private View buildTopStrip() {
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setBackgroundColor(UiKit.C_SURFACE);
        int p = UiKit.dp(this, 8);
        bar.setPadding(p, UiKit.dp(this, 6), p, UiKit.dp(this, 6));

        LinearLayout linkBox = new LinearLayout(this);
        linkBox.setOrientation(LinearLayout.HORIZONTAL);
        linkBox.setGravity(Gravity.CENTER_VERTICAL);
        linkBox.setBackground(UiKit.box(this, UiKit.C_CARD, UiKit.C_HAIRLINE, 6));
        linkBox.setPadding(UiKit.dp(this, 7), UiKit.dp(this, 5), UiKit.dp(this, 7), UiKit.dp(this, 5));
        linkBox.setOnClickListener(v -> { if (service != null) service.forceReconnect(); });

        linkDot = new View(this);
        LinearLayout.LayoutParams dotLp = new LinearLayout.LayoutParams(UiKit.dp(this, 8), UiKit.dp(this, 8));
        dotLp.rightMargin = UiKit.dp(this, 5);
        linkDot.setBackground(UiKit.box(this, UiKit.C_RED, Color.TRANSPARENT, 4));
        linkBox.addView(linkDot, dotLp);

        tvLink = UiKit.label(this, "BLE...", 11, UiKit.C_INK, true, true);
        linkBox.addView(tvLink);
        bar.addView(linkBox);

        LinearLayout mid = new LinearLayout(this);
        mid.setOrientation(LinearLayout.HORIZONTAL);
        mid.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams midLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        midLp.leftMargin = UiKit.dp(this, 6);
        midLp.rightMargin = UiKit.dp(this, 6);

        tvFsm = UiKit.label(this, "--", 11, UiKit.C_BLUE, true, true);
        tvVbat = UiKit.label(this, " --.-V", 11, UiKit.C_GREEN, true, true);
        tvLineTop = UiKit.label(this, " S1:--", 11, UiKit.C_MUTE, false, true);
        mid.addView(tvFsm);
        mid.addView(tvVbat);
        mid.addView(tvLineTop);
        bar.addView(mid, midLp);

        // Layout Edit (Drag & Drop) toggle button
        btnEditLayout = UiKit.pillButton(this, "✎", UiKit.C_CARD, UiKit.C_HAIRLINE, UiKit.C_MUTE, 13);
        btnEditLayout.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 6), UiKit.dp(this, 8), UiKit.dp(this, 6));
        LinearLayout.LayoutParams elLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        elLp.rightMargin = UiKit.dp(this, 5);
        btnEditLayout.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            setEditLayoutMode(!editLayoutMode);
        });
        bar.addView(btnEditLayout, elLp);

        btnEstop = UiKit.label(this, "■ E-STOP", 12, Color.WHITE, true, true);
        btnEstop.setGravity(Gravity.CENTER);
        btnEstop.setBackground(UiKit.estopBg(this, false));
        btnEstop.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 8), UiKit.dp(this, 10), UiKit.dp(this, 8));
        btnEstop.setOnClickListener(v -> {
            if (service == null) return;
            if (service.state.estopLatched) {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                service.releaseEstop();
                joystick.setEstop(false);
            } else {
                v.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                service.triggerEstop();
                setTiltState(false);
                setTurboState(false);
                joystick.setEstop(true);
            }
            refreshUi();
        });
        bar.addView(btnEstop);
        return bar;
    }

    private View buildEditBannerBar() {
        editBannerBar = new LinearLayout(this);
        editBannerBar.setOrientation(LinearLayout.HORIZONTAL);
        editBannerBar.setGravity(Gravity.CENTER_VERTICAL);
        editBannerBar.setBackgroundColor(0xFF0E2233);
        editBannerBar.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 5), UiKit.dp(this, 10), UiKit.dp(this, 5));

        TextView msg = UiKit.label(this, "KÉO ⋮⋮ HOẶC ▲▼", 11, UiKit.C_BLUE, true, true);
        editBannerBar.addView(msg, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));

        TextView btnReset = UiKit.pillButton(this, "↺ MẶC ĐỊNH", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_YELLOW, 10);
        btnReset.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 4), UiKit.dp(this, 8), UiKit.dp(this, 4));
        btnReset.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            if (currentTab == 0 && driveContainer != null) {
                driveContainer.resetDefaultOrder();
                getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().remove(KEY_DRIVE_ORDER).apply();
            } else if (currentTab == 1 && playContainer != null) {
                playContainer.resetDefaultOrder();
                getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().remove(KEY_PLAY_ORDER).apply();
            }
        });
        editBannerBar.addView(btnReset);

        TextView btnDone = UiKit.pillButton(this, "✓ XONG", UiKit.C_BLUE_SOFT, UiKit.C_BLUE, UiKit.C_BLUE, 10);
        btnDone.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 4), UiKit.dp(this, 8), UiKit.dp(this, 4));
        LinearLayout.LayoutParams dlp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        dlp.leftMargin = UiKit.dp(this, 5);
        btnDone.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            setEditLayoutMode(false);
        });
        editBannerBar.addView(btnDone, dlp);

        editBannerBar.setVisibility(View.GONE);
        return editBannerBar;
    }

    private void setEditLayoutMode(boolean enabled) {
        editLayoutMode = enabled;
        if (enabled && currentTab > 1) {
            selectTab(0);
        }
        if (driveContainer != null) driveContainer.setEditMode(enabled);
        if (playContainer != null) playContainer.setEditMode(enabled);
        if (editBannerBar != null) editBannerBar.setVisibility(enabled ? View.VISIBLE : View.GONE);
        if (btnEditLayout != null) {
            btnEditLayout.setBackground(UiKit.box(this,
                    enabled ? UiKit.C_BLUE_SOFT : UiKit.C_CARD,
                    enabled ? UiKit.C_BLUE : UiKit.C_HAIRLINE, 6));
            btnEditLayout.setTextColor(enabled ? UiKit.C_BLUE : UiKit.C_MUTE);
        }
    }

    private View buildHwAlertBar() {
        hwAlertBar = new LinearLayout(this);
        hwAlertBar.setOrientation(LinearLayout.HORIZONTAL);
        hwAlertBar.setGravity(Gravity.CENTER_VERTICAL);
        hwAlertBar.setBackgroundColor(0xFF2B1012);
        hwAlertBar.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 4), UiKit.dp(this, 10), UiKit.dp(this, 4));
        tvHwAlert = UiKit.label(this, "CẢNH BÁO: PIN 2S THẤP (<6.6V) HOẶC CHẠM VẠCH ĐEN!", 11, UiKit.C_RED, true, true);
        hwAlertBar.addView(tvHwAlert);
        hwAlertBar.setVisibility(View.GONE);
        return hwAlertBar;
    }

    private View buildBottomNav() {
        LinearLayout nav = new LinearLayout(this);
        nav.setOrientation(LinearLayout.HORIZONTAL);
        nav.setBackgroundColor(UiKit.C_SURFACE);
        int p = UiKit.dp(this, 5);
        nav.setPadding(p, p, p, p);

        String[] titles = {"▶ LÁI", "★ NGHỊCH", "◎ CẢM BIẾN", "≡ LOG"};
        for (int i = 0; i < 4; i++) {
            final int idx = i;
            TextView b = UiKit.pillButton(this, titles[i], UiKit.C_CARD, UiKit.C_HAIRLINE, UiKit.C_MUTE, 11);
            b.setPadding(UiKit.dp(this, 4), UiKit.dp(this, 9), UiKit.dp(this, 4), UiKit.dp(this, 9));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) lp.leftMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                selectTab(idx);
            });
            navBtns[i] = b;
            nav.addView(b, lp);
        }
        selectTab(0);
        return nav;
    }

    private void selectTab(int idx) {
        currentTab = idx;
        if (flipper != null) flipper.setDisplayedChild(idx);
        if (idx != 0) {
            if (joystick != null) joystick.releaseStick();
            if (tiltOn) setTiltState(false);
        }
        for (int i = 0; i < 4; i++) {
            boolean active = (i == idx);
            navBtns[i].setBackground(UiKit.box(this,
                    active ? UiKit.C_BLUE_SOFT : UiKit.C_SURFACE,
                    active ? UiKit.C_BLUE : UiKit.C_HAIRLINE, 6));
            navBtns[i].setTextColor(active ? UiKit.C_BLUE : UiKit.C_MUTE);
        }
    }

    // ---- TAB 0: DRIVE (Modular Drag-and-Drop Cockpit: Modes + Control Deck + Joystick) ----

    private View buildDriveTab() {
        driveContainer = new DraggableContainer(this);
        int pad = UiKit.dp(this, 9);
        driveContainer.setPadding(pad, pad, pad, pad);
        driveContainer.setModuleGapDp(7f);
        driveContainer.setOnOrderChangedListener(ids ->
                getSharedPreferences(PREFS_NAME, MODE_PRIVATE)
                        .edit().putString(KEY_DRIVE_ORDER, driveContainer.serializeOrder()).apply());

        // 1. Smart 4-Mode Toggle Row (ARM / MANUAL / RUN / RESUME)
        LinearLayout opsRow = new LinearLayout(this);
        opsRow.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 0; i < 4; i++) {
            final int mode = MODE_CODES[i];
            TextView b = UiKit.pillButton(this, MODE_LABELS[i], UiKit.C_CARD, UiKit.C_HAIRLINE, MODE_COLORS[i], 11);
            b.setPadding(UiKit.dp(this, 4), UiKit.dp(this, 9), UiKit.dp(this, 4), UiKit.dp(this, 9));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) lp.leftMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                if (mode == Protocol.MODE_ARM) {
                    setTurboState(false);
                    setTiltState(false);
                }
                if (service != null) service.toggleOrRequestMode(mode);
                refreshUi();
            });
            modeBtns[i] = b;
            opsRow.addView(b, lp);
        }
        driveContainer.addModule("mode_bar", "CHẾ ĐỘ (ARM · MANUAL · RUN · RESUME)", opsRow, 0f);

        // 2. Speed Cap + Tap-to-Toggle TURBO + ADAS + TILT
        LinearLayout speedCard = UiKit.card(this, 7);

        LinearLayout capRow = new LinearLayout(this);
        capRow.setOrientation(LinearLayout.HORIZONTAL);
        capRow.setGravity(Gravity.CENTER_VERTICAL);
        for (int i = 0; i < 4; i++) {
            final int pct = CAP_PRESETS[i];
            TextView b = UiKit.pillButton(this, pct + "%", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BODY, 11);
            b.setPadding(UiKit.dp(this, 4), UiKit.dp(this, 7), UiKit.dp(this, 4), UiKit.dp(this, 7));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) lp.leftMargin = UiKit.dp(this, 4);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                if (service != null) service.setSpeedCap(pct);
                if (joystick != null) joystick.setSpeedCapPct(pct);
                syncSpeedCapHighlight();
            });
            capBtns[i] = b;
            capRow.addView(b, lp);
        }

        btnTurbo = UiKit.pillButton(this, "⚡ TURBO", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_MUTE, 11);
        btnTurbo.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 7), UiKit.dp(this, 8), UiKit.dp(this, 7));
        LinearLayout.LayoutParams tbLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        tbLp.leftMargin = UiKit.dp(this, 5);
        btnTurbo.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            setTurboState(!turboOn);
        });
        capRow.addView(btnTurbo, tbLp);
        speedCard.addView(capRow);

        // Assist Row: ADAS + Tilt Steering
        LinearLayout assistRow = new LinearLayout(this);
        assistRow.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams arLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        arLp.topMargin = UiKit.dp(this, 6);

        btnAdas = UiKit.pillButton(this, "🛡 ADAS CHỐNG ĐÂM", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BODY, 11);
        btnAdas.setPadding(UiKit.dp(this, 6), UiKit.dp(this, 7), UiKit.dp(this, 6), UiKit.dp(this, 7));
        btnAdas.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            if (service != null) {
                service.setAdasEnabled(!service.state.adasEnabled);
                syncAdasUi();
            }
        });
        assistRow.addView(btnAdas, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));

        btnTilt = UiKit.pillButton(this, "📱 LÁI NGHIÊNG", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BODY, 11);
        btnTilt.setPadding(UiKit.dp(this, 6), UiKit.dp(this, 7), UiKit.dp(this, 6), UiKit.dp(this, 7));
        LinearLayout.LayoutParams tlLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        tlLp.leftMargin = UiKit.dp(this, 6);
        btnTilt.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            setTiltState(!tiltOn);
        });
        assistRow.addView(btnTilt, tlLp);
        speedCard.addView(assistRow, arLp);
        driveContainer.addModule("control_deck", "TỐC ĐỘ · TURBO · ADAS · NGHIÊNG", speedCard, 0f);

        // 3. Large Thumb-Zone Analog Virtual Joystick
        LinearLayout joyCard = UiKit.card(this, 8);

        LinearLayout joyHead = new LinearLayout(this);
        joyHead.setOrientation(LinearLayout.HORIZONTAL);
        joyHead.setGravity(Gravity.CENTER_VERTICAL);
        TextView jTitle = UiKit.label(this, "CẦN LÁI ANALOG (30 Hz)", 11, UiKit.C_MUTE, true, true);
        joyHead.addView(jTitle, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));
        tvDriveLR = UiKit.label(this, "L: 0% · R: 0%", 12, UiKit.C_BLUE, true, true);
        joyHead.addView(tvDriveLR);
        joyCard.addView(joyHead);

        joystick = new JoystickView(this);
        joystick.setListener((l, r) -> {
            if (!tiltOn && service != null) {
                service.setDriveTarget(l, r, turboOn);
            }
        });
        LinearLayout.LayoutParams jLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f);
        jLp.topMargin = UiKit.dp(this, 2);
        joyCard.addView(joystick, jLp);

        TextView hint = UiKit.label(this,
                "1 tay lái · Bấm ✎ để kéo thả bố cục · Giảm âm = E-STOP",
                10, UiKit.C_ASH, false, false);
        hint.setGravity(Gravity.CENTER);
        joyCard.addView(hint);

        driveContainer.addModule("joystick_deck", "CẦN LÁI ANALOG", joyCard, 1f);

        String savedDriveOrder = getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(KEY_DRIVE_ORDER, null);
        if (savedDriveOrder != null) driveContainer.applyOrder(savedDriveOrder);
        return driveContainer;
    }

    private void setTurboState(boolean enabled) {
        turboOn = enabled;
        if (joystick != null) joystick.setTurbo(enabled);
        if (service != null) service.setTurbo(enabled);
        if (btnTurbo != null) {
            btnTurbo.setText(enabled ? "⚡ TURBO ON" : "⚡ TURBO");
            btnTurbo.setBackground(UiKit.box(this,
                    enabled ? UiKit.C_YELLOW_SOFT : UiKit.C_SURFACE,
                    enabled ? UiKit.C_YELLOW : UiKit.C_HAIRLINE, 6));
            btnTurbo.setTextColor(enabled ? UiKit.C_YELLOW : UiKit.C_MUTE);
        }
    }

    private void syncAdasUi() {
        boolean on = (service != null && service.state.adasEnabled);
        if (btnAdas != null) {
            btnAdas.setText(on ? "🛡 ADAS ON" : "🛡 ADAS CHỐNG ĐÂM");
            btnAdas.setBackground(UiKit.box(this,
                    on ? UiKit.C_GREEN_SOFT : UiKit.C_SURFACE,
                    on ? UiKit.C_GREEN : UiKit.C_HAIRLINE, 6));
            btnAdas.setTextColor(on ? UiKit.C_GREEN : UiKit.C_BODY);
        }
    }

    private void syncSpeedCapHighlight() {
        int cur = (service != null) ? service.state.speedCapPct : 40;
        if (joystick != null) joystick.setSpeedCapPct(cur);
        for (int i = 0; i < 4; i++) {
            boolean sel = (CAP_PRESETS[i] == cur);
            capBtns[i].setBackground(UiKit.box(this,
                    sel ? UiKit.C_BLUE_SOFT : UiKit.C_SURFACE,
                    sel ? UiKit.C_BLUE : UiKit.C_HAIRLINE, 6));
            capBtns[i].setTextColor(sel ? UiKit.C_BLUE : UiKit.C_BODY);
        }
    }

    // ---- TAB 1: PLAYGROUND (★ NGHỊCH — Modular Drag-and-Drop Radar + Fun Modes) ----

    private View buildPlaygroundTab() {
        playContainer = new DraggableContainer(this);
        int pad = UiKit.dp(this, 9);
        playContainer.setPadding(pad, pad, pad, pad);
        playContainer.setModuleGapDp(7f);
        playContainer.setOnOrderChangedListener(ids ->
                getSharedPreferences(PREFS_NAME, MODE_PRIVATE)
                        .edit().putString(KEY_PLAY_ORDER, playContainer.serializeOrder()).apply());

        // Status & Stop Bar
        LinearLayout topRow = new LinearLayout(this);
        topRow.setOrientation(LinearLayout.HORIZONTAL);
        topRow.setGravity(Gravity.CENTER_VERTICAL);
        tvPlayStatus = UiKit.label(this, "Sẵn sàng · Chọn trò nghịch hoặc vẽ đường", 11, UiKit.C_BLUE, true, true);
        topRow.addView(tvPlayStatus, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));
        btnPlayStop = UiKit.pillButton(this, "■ DỪNG", UiKit.C_RED_SOFT, UiKit.C_RED, UiKit.C_RED, 11);
        btnPlayStop.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 5), UiKit.dp(this, 10), UiKit.dp(this, 5));
        btnPlayStop.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            if (service != null) service.stopPlayMode();
            refreshUi();
        });
        topRow.addView(btnPlayStop);
        playContainer.addModule("play_status", "TRẠNG THÁI TRÒ NGHỊCH", topRow, 0f);

        // Live 2D ToF Radar + Interactive Draw-to-Drive Canvas
        LinearLayout radarCard = UiKit.card(this, 6);

        radarDrawView = new RadarDrawView(this);
        radarDrawView.setOnPathChangedListener(cnt -> {
            if (btnRunPath != null) {
                btnRunPath.setText(cnt >= 2 ? ("▶ CHẠY NÉT (" + cnt + "đ)") : "▶ CHẠY NÉT VẼ");
            }
        });
        radarCard.addView(radarDrawView, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));

        // Draw Path action row
        LinearLayout pathRow = new LinearLayout(this);
        pathRow.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams prLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        prLp.topMargin = UiKit.dp(this, 6);

        btnRunPath = UiKit.pillButton(this, "▶ CHẠY NÉT VẼ", UiKit.C_BLUE_SOFT, UiKit.C_BLUE, UiKit.C_BLUE, 11);
        btnRunPath.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 7), UiKit.dp(this, 8), UiKit.dp(this, 7));
        btnRunPath.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            if (service == null) return;
            if (!radarDrawView.hasPath()) {
                Toast.makeText(this, "Hãy vẽ đường bằng ngón tay trên màn Radar trước!", Toast.LENGTH_SHORT).show();
                return;
            }
            float[][] segs = radarDrawView.extractSegments();
            if (segs != null && segs.length == 2 && segs[0].length > 0) {
                service.startDrawPath(segs[0], segs[1]);
                refreshUi();
            }
        });
        pathRow.addView(btnRunPath, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.4f));

        TextView btnClearPath = UiKit.pillButton(this, "✕ XOÁ NÉT", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_MUTE, 11);
        btnClearPath.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 7), UiKit.dp(this, 8), UiKit.dp(this, 7));
        LinearLayout.LayoutParams cpLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 0.8f);
        cpLp.leftMargin = UiKit.dp(this, 6);
        btnClearPath.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            radarDrawView.clearPath();
        });
        pathRow.addView(btnClearPath, cpLp);
        radarCard.addView(pathRow, prLp);
        playContainer.addModule("radar_deck", "RADAR 2D & VẼ ĐƯỜNG", radarCard, 1f);

        // Fun Autonomous Modes (Row 1: 3 pills) + Tricks (Row 2: 4 pills)
        LinearLayout funCard = UiKit.card(this, 8);

        funCard.addView(UiKit.label(this, "TỰ HÀNH TƯƠNG TÁC (NHẤN BẬT / NHẤN LẠI TẮT)", 10, UiKit.C_MUTE, true, true));
        LinearLayout row1 = new LinearLayout(this);
        row1.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams r1Lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        r1Lp.topMargin = UiKit.dp(this, 5);
        String[] r1Names = {"✋ THEO TAY", "🌀 ROOMBA", "⚔ SUMO"};
        for (int i = 0; i < 3; i++) {
            final int idx = i;
            TextView b = UiKit.pillButton(this, r1Names[i], UiKit.C_SURFACE, UiKit.C_HAIRLINE, PLAY_BTN_COLORS[i], 11);
            b.setPadding(UiKit.dp(this, 4), UiKit.dp(this, 9), UiKit.dp(this, 4), UiKit.dp(this, 9));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) lp.leftMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                if (service != null) service.startPlayMode(PLAY_BTN_MODES[idx]);
                refreshUi();
            });
            playBtns[i] = b;
            row1.addView(b, lp);
        }
        funCard.addView(row1, r1Lp);

        TextView lblTrick = UiKit.label(this, "BIỂU DIỄN 1 CHẠM (MPU-6050 CLOSED-LOOP)", 10, UiKit.C_MUTE, true, true);
        lblTrick.setPadding(0, UiKit.dp(this, 7), 0, 0);
        funCard.addView(lblTrick);

        LinearLayout row2 = new LinearLayout(this);
        row2.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams r2Lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        r2Lp.topMargin = UiKit.dp(this, 5);
        String[] r2Names = {"↺ 180°", "⟳ 360°", "∞ SỐ 8", "♪ NHẢY"};
        for (int j = 0; j < 4; j++) {
            final int idx = 3 + j;
            TextView b = UiKit.pillButton(this, r2Names[j], UiKit.C_SURFACE, UiKit.C_HAIRLINE, PLAY_BTN_COLORS[idx], 11);
            b.setPadding(UiKit.dp(this, 3), UiKit.dp(this, 9), UiKit.dp(this, 3), UiKit.dp(this, 9));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (j > 0) lp.leftMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                if (service != null) service.startPlayMode(PLAY_BTN_MODES[idx]);
                refreshUi();
            });
            playBtns[idx] = b;
            row2.addView(b, lp);
        }
        funCard.addView(row2, r2Lp);
        playContainer.addModule("fun_deck", "TRÒ NGHỊCH & BIỂU DIỄN", funCard, 0f);

        String savedPlayOrder = getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(KEY_PLAY_ORDER, null);
        if (savedPlayOrder != null) playContainer.applyOrder(savedPlayOrder);
        return playContainer;
    }

    // ---- TAB 2: SENSORS & QUICK OPS ----

    private View buildSensorsTab() {
        ScrollView sv = new ScrollView(this);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(this, 10);
        page.setPadding(pad, pad, pad, pad);

        LinearLayout tofCard = UiKit.card(this, 10);
        tofCard.addView(UiKit.label(this, "CẢM BIẾN LASER ToF (VL53L0X ×4)", 11, UiKit.C_MUTE, true, true));
        String[] tofNames = {"T0 Diag-L (+40°)", "T1 Front-L (+10°)", "T2 Front-R (-10°)", "T3 Diag-R (-40°)"};
        for (int i = 0; i < 4; i++) {
            LinearLayout row = new LinearLayout(this);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            rlp.topMargin = UiKit.dp(this, 6);

            TextView lbl = UiKit.label(this, tofNames[i], 11, UiKit.C_BODY, false, true);
            row.addView(lbl, new LinearLayout.LayoutParams(UiKit.dp(this, 125), LinearLayout.LayoutParams.WRAP_CONTENT));

            ProgressBar pb = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
            pb.setMax(120);
            pb.setProgress(0);
            LinearLayout.LayoutParams pblp = new LinearLayout.LayoutParams(0, UiKit.dp(this, 10), 1f);
            pblp.leftMargin = UiKit.dp(this, 6);
            pblp.rightMargin = UiKit.dp(this, 8);
            tofBars[i] = pb;
            row.addView(pb, pblp);

            TextView val = UiKit.label(this, "--- cm", 12, UiKit.C_INK, true, true);
            val.setGravity(Gravity.END);
            tofVals[i] = val;
            row.addView(val, new LinearLayout.LayoutParams(UiKit.dp(this, 56), LinearLayout.LayoutParams.WRAP_CONTENT));
            tofCard.addView(row, rlp);
        }
        page.addView(tofCard);

        LinearLayout imuCard = UiKit.card(this, 10);
        LinearLayout.LayoutParams mTop = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        mTop.topMargin = UiKit.dp(this, 8);
        imuCard.addView(UiKit.label(this, "IMU MPU-6050 & ENCODER BÁNH XE", 11, UiKit.C_MUTE, true, true));
        tvImu = UiKit.label(this, "Pitch: +0.0°   Roll: +0.0°   Yaw: +0.0°", 13, UiKit.C_INK, true, true);
        tvImu.setPadding(0, UiKit.dp(this, 6), 0, UiKit.dp(this, 4));
        imuCard.addView(tvImu);
        tvEnc = UiKit.label(this, "Enc L/R: 0 / 0 xung   SW3: NHẢ", 12, UiKit.C_BLUE, false, true);
        imuCard.addView(tvEnc);
        page.addView(imuCard, mTop);

        LinearLayout lineCard = UiKit.card(this, 10);
        lineCard.addView(UiKit.label(this, "CẢM BIẾN VẠCH ĐEN (SENS1 PB0 · SENS2 NGẮT)", 11, UiKit.C_MUTE, true, true));
        lineBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        lineBar.setMax(4095);
        LinearLayout.LayoutParams lbLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, UiKit.dp(this, 10));
        lbLp.topMargin = UiKit.dp(this, 6);
        lineCard.addView(lineBar, lbLp);
        tvLineDetail = UiKit.label(this, "S1 ADC: -- / Thr: 1800", 12, UiKit.C_INK, true, true);
        tvLineDetail.setPadding(0, UiKit.dp(this, 4), 0, UiKit.dp(this, 8));
        lineCard.addView(tvLineDetail);

        LinearLayout calRow1 = new LinearLayout(this);
        calRow1.setOrientation(LinearLayout.HORIZONTAL);
        addCmdBtn(calRow1, "CAL GYRO", "$CAL,GYRO", UiKit.C_BLUE, false);
        addCmdBtn(calRow1, "CAL VẠCH", "$CAL,LINE", UiKit.C_BLUE, true);
        addCmdBtn(calRow1, "ĐỌC VẠCH", "$TEST,LINE", UiKit.C_BODY, true);
        lineCard.addView(calRow1);

        LinearLayout calRow2 = new LinearLayout(this);
        calRow2.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams r2Lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        r2Lp.topMargin = UiKit.dp(this, 6);
        addCmdBtn(calRow2, "BẮT ĐẦU GHI", "$REC,START", UiKit.C_GREEN, false);
        addCmdBtn(calRow2, "LƯU ĐƯỜNG", "$REC,STOP", UiKit.C_YELLOW, true);
        addCmdBtn(calRow2, "LƯU FLASH", "$SAVE", UiKit.C_INK, true);
        lineCard.addView(calRow2, r2Lp);
        page.addView(lineCard, mTop);

        LinearLayout bleCard = UiKit.card(this, 10);
        bleCard.addView(UiKit.label(this, "CHẨN ĐOÁN BLE (HM-10 · ALWAYS-CONNECT)", 11, UiKit.C_MUTE, true, true));
        tvBleStats = UiKit.label(this, "MAC: " + BleLinkService.ROBOT_MAC + "\nChưa có dữ liệu", 11, UiKit.C_BODY, false, true);
        tvBleStats.setPadding(0, UiKit.dp(this, 6), 0, UiKit.dp(this, 8));
        bleCard.addView(tvBleStats);

        LinearLayout bleRow = new LinearLayout(this);
        bleRow.setOrientation(LinearLayout.HORIZONTAL);
        TextView btnReconn = UiKit.pillButton(this, "NỐI LẠI BLE", UiKit.C_BLUE_SOFT, UiKit.C_BLUE, UiKit.C_BLUE, 11);
        btnReconn.setOnClickListener(v -> { if (service != null) service.forceReconnect(); });
        bleRow.addView(btnReconn, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));

        TextView btnBatt = UiKit.pillButton(this, "TẮT TỐI ƯU PIN", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_YELLOW, 11);
        LinearLayout.LayoutParams bpLp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        bpLp.leftMargin = UiKit.dp(this, 6);
        btnBatt.setOnClickListener(v -> requestBatteryExemption());
        bleRow.addView(btnBatt, bpLp);
        bleCard.addView(bleRow);

        page.addView(bleCard, mTop);
        sv.addView(page);
        return sv;
    }

    private void addCmdBtn(LinearLayout parent, String label, String cmd, int color, boolean leftMargin) {
        TextView b = UiKit.pillButton(this, label, UiKit.C_SURFACE, UiKit.C_HAIRLINE, color, 11);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        if (leftMargin) lp.leftMargin = UiKit.dp(this, 6);
        b.setOnClickListener(v -> {
            v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            if (service != null) service.sendAscii(cmd, 2);
        });
        parent.addView(b, lp);
    }

    private void requestBatteryExemption() {
        PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
        if (pm != null && pm.isIgnoringBatteryOptimizations(getPackageName())) {
            Toast.makeText(this, "Đã tắt tối ưu pin — Always-Connect hoạt động tối đa!", Toast.LENGTH_SHORT).show();
            return;
        }
        try {
            Intent i = new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS);
            i.setData(Uri.parse("package:" + getPackageName()));
            startActivity(i);
        } catch (Exception e) {
            Toast.makeText(this, "Vào Cài đặt > Pin > Không hạn chế cho Micromouse Hub", Toast.LENGTH_LONG).show();
        }
    }

    // ---- TAB 3: PARAMS (Presets + Dynamic $P List) & CONSOLE LOG ----

    private View buildTuneLogTab() {
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(this, 8);
        page.setPadding(pad, pad, pad, pad);

        LinearLayout pCard = UiKit.card(this, 8);
        LinearLayout.LayoutParams pcLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1.05f);

        LinearLayout pHead = new LinearLayout(this);
        pHead.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 0; i < RobotState.PRESET_NAMES.length; i++) {
            final int idx = i;
            TextView b = UiKit.pillButton(this, RobotState.PRESET_NAMES[i], UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BLUE, 11);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) lp.leftMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> {
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                if (service != null) service.applyPreset(idx);
            });
            pHead.addView(b, lp);
        }
        pCard.addView(pHead);

        LinearLayout pAct = new LinearLayout(this);
        pAct.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams paLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        paLp.topMargin = UiKit.dp(this, 6);
        addCmdBtn(pAct, "ĐỌC ($GET)", "$GET", UiKit.C_INK, false);
        addCmdBtn(pAct, "LƯU ($SAVE)", "$SAVE", UiKit.C_GREEN, true);
        addCmdBtn(pAct, "MẶC ĐỊNH", "$DEF", UiKit.C_YELLOW, true);
        pCard.addView(pAct, paLp);

        paramList = new ListView(this);
        paramList.setBackgroundColor(UiKit.C_CARD);
        paramList.setDivider(UiKit.box(this, UiKit.C_HAIRLINE, Color.TRANSPARENT, 0));
        paramList.setDividerHeight(1);
        final int rowPad = UiKit.dp(this, 10);
        paramAdapter = new ArrayAdapter<String>(this, android.R.layout.simple_list_item_1, paramRows) {
            @Override
            public View getView(int position, View convertView, ViewGroup parent) {
                TextView tv = (convertView instanceof TextView)
                        ? (TextView) convertView : new TextView(MainActivity.this);
                tv.setText(getItem(position));
                tv.setTextColor(UiKit.C_INK);
                tv.setTypeface(Typeface.MONOSPACE);
                tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
                tv.setBackgroundColor(UiKit.C_CARD);
                tv.setPadding(rowPad, rowPad, rowPad, rowPad);
                return tv;
            }
        };
        paramList.setAdapter(paramAdapter);
        paramList.setOnItemClickListener((parent, view, position, id) -> {
            if (position < paramKeys.size()) {
                openParamEditDialog(paramKeys.get(position));
            }
        });
        LinearLayout.LayoutParams plLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f);
        plLp.topMargin = UiKit.dp(this, 6);
        pCard.addView(paramList, plLp);
        page.addView(pCard, pcLp);

        LinearLayout lCard = UiKit.card(this, 8);
        LinearLayout.LayoutParams lcLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1.0f);
        lcLp.topMargin = UiKit.dp(this, 8);

        HorizontalScrollView hsv = new HorizontalScrollView(this);
        hsv.setHorizontalScrollBarEnabled(false);
        LinearLayout tools = new LinearLayout(this);
        tools.setOrientation(LinearLayout.HORIZONTAL);
        String[][] filters = {{"Tất cả", "all"}, {"ACK", "ack"}, {"Lỗi", "err"}};
        for (String[] f : filters) {
            TextView b = UiKit.pillButton(this, f[0], UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BODY, 10);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            lp.rightMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> { logFilter = f[1]; lastLogVer = -1; refreshLogView(); });
            tools.addView(b, lp);
        }
        String[] quickCmds = {"$PING", "$STAT", "$STOP"};
        for (String qc : quickCmds) {
            TextView b = UiKit.pillButton(this, qc, UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_BLUE, 10);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            lp.rightMargin = UiKit.dp(this, 5);
            b.setOnClickListener(v -> { if (service != null) service.sendAscii(qc, 1); });
            tools.addView(b, lp);
        }
        TextView btnCopy = UiKit.pillButton(this, "Chép", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_MUTE, 10);
        btnCopy.setOnClickListener(v -> copyLogs());
        tools.addView(btnCopy);
        TextView btnClr = UiKit.pillButton(this, "Xoá", UiKit.C_SURFACE, UiKit.C_HAIRLINE, UiKit.C_RED, 10);
        LinearLayout.LayoutParams clp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        clp.leftMargin = UiKit.dp(this, 5);
        btnClr.setOnClickListener(v -> { if (service != null) service.state.clearLogs(); });
        tools.addView(btnClr, clp);
        hsv.addView(tools);
        lCard.addView(hsv);

        logScroll = new ScrollView(this);
        logScroll.setBackground(UiKit.box(this, UiKit.C_CANVAS, UiKit.C_HAIRLINE, 4));
        tvLog = UiKit.label(this, "# Chạm ĐỌC ($GET) để tải tham số từ STM32\n", 11, UiKit.C_BODY, false, true);
        int lpPad = UiKit.dp(this, 6);
        tvLog.setPadding(lpPad, lpPad, lpPad, lpPad);
        logScroll.addView(tvLog);
        LinearLayout.LayoutParams lsLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f);
        lsLp.topMargin = UiKit.dp(this, 6);
        lCard.addView(logScroll, lsLp);

        LinearLayout inRow = new LinearLayout(this);
        inRow.setOrientation(LinearLayout.HORIZONTAL);
        inRow.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams irLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        irLp.topMargin = UiKit.dp(this, 6);

        etCmd = new EditText(this);
        etCmd.setHint("$PING, $SET,CRUISE,25 ...");
        etCmd.setHintTextColor(UiKit.C_ASH);
        etCmd.setTextColor(UiKit.C_INK);
        etCmd.setTextSize(12);
        etCmd.setTypeface(Typeface.MONOSPACE);
        etCmd.setSingleLine(true);
        etCmd.setBackground(UiKit.box(this, UiKit.C_SURFACE, UiKit.C_HAIRLINE, 6));
        etCmd.setPadding(UiKit.dp(this, 8), UiKit.dp(this, 7), UiKit.dp(this, 8), UiKit.dp(this, 7));
        inRow.addView(etCmd, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));

        TextView btnSend = UiKit.pillButton(this, "GỬI", UiKit.C_BLUE_SOFT, UiKit.C_BLUE, UiKit.C_BLUE, 12);
        LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        sLp.leftMargin = UiKit.dp(this, 6);
        btnSend.setOnClickListener(v -> {
            String cmd = etCmd.getText().toString().trim();
            if (!cmd.isEmpty() && service != null) {
                service.sendAscii(cmd, 2);
                etCmd.setText("");
            }
        });
        inRow.addView(btnSend, sLp);
        lCard.addView(inRow, irLp);

        page.addView(lCard, lcLp);
        return page;
    }

    private void openParamEditDialog(String key) {
        if (service == null) return;
        Map<String, Float> map = service.state.snapshotParams();
        Float cur = map.get(key);
        EditText input = new EditText(this);
        input.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL | InputType.TYPE_NUMBER_FLAG_SIGNED);
        if (cur != null) input.setText(String.valueOf(cur));
        new AlertDialog.Builder(this)
                .setTitle("Chỉnh tham số: " + key)
                .setMessage("Gửi $SET," + key + ",<giá trị> xuống STM32")
                .setView(input)
                .setPositiveButton("Gửi $SET", (d, w) -> {
                    String val = input.getText().toString().trim();
                    if (!val.isEmpty() && service != null) {
                        service.sendAscii("$SET," + key + "," + val, 2);
                    }
                })
                .setNegativeButton("Huỷ", null)
                .show();
    }

    private void copyLogs() {
        if (service == null) return;
        ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        if (cm != null) {
            cm.setPrimaryClip(ClipData.newPlainText("MicromouseLogs", tvLog.getText()));
            Toast.makeText(this, "Đã sao chép nhật ký", Toast.LENGTH_SHORT).show();
        }
    }

    // =========================================================================
    // 10 Hz UI Refresh (Persistent Top Bar + Visible Tab Only)
    // =========================================================================

    private void refreshUi() {
        if (service == null) return;
        RobotState st = service.state;

        int dotCol = (st.linkState == RobotState.LINK_CONNECTED) ? UiKit.C_GREEN
                : (st.linkState == RobotState.LINK_CONNECTING ? UiKit.C_YELLOW : UiKit.C_RED);
        linkDot.setBackground(UiKit.box(this, dotCol, Color.TRANSPARENT, 4));
        if (st.linkState == RobotState.LINK_CONNECTED) {
            tvLink.setText(String.format(Locale.US, "OK %.0fHz", st.rxHz));
            tvLink.setTextColor(UiKit.C_GREEN);
        } else if (st.linkState == RobotState.LINK_CONNECTING) {
            tvLink.setText("NỐI...");
            tvLink.setTextColor(UiKit.C_YELLOW);
        } else {
            tvLink.setText("MẤT BLE");
            tvLink.setTextColor(UiKit.C_RED);
        }

        String fsm = st.fsmState();
        tvFsm.setText(st.estopLatched ? "E-STOP" : fsm);
        tvFsm.setTextColor(st.estopLatched ? UiKit.C_RED : UiKit.C_BLUE);

        if (st.hasTelemetry) {
            tvVbat.setText(String.format(Locale.US, " %.1fV", st.vbatV));
            tvVbat.setTextColor(st.isVbatLow() ? UiKit.C_RED : (st.vbatV < 7.2f ? UiKit.C_YELLOW : UiKit.C_GREEN));
        } else {
            tvVbat.setText(" --.-V");
            tvVbat.setTextColor(UiKit.C_MUTE);
        }

        if (st.hasLine) {
            tvLineTop.setText(st.isLeftTape() ? " S1:ĐEN" : " S1:TRẮNG");
            tvLineTop.setTextColor(st.isLeftTape() ? UiKit.C_RED : UiKit.C_MUTE);
        }

        btnEstop.setText(st.estopLatched ? "✓ NHẢ PHANH" : "■ E-STOP");
        btnEstop.setBackground(UiKit.estopBg(this, st.estopLatched));
        if (joystick != null) joystick.setEstop(st.estopLatched);

        boolean showWarn = st.isVbatLow() || st.isLineGuardActive();
        hwAlertBar.setVisibility(showWarn ? View.VISIBLE : View.GONE);
        if (showWarn) {
            tvHwAlert.setText(st.isVbatLow()
                    ? String.format(Locale.US, "CẢNH BÁO PIN 2S THẤP: %.1fV (<6.6V) — SẠC NGAY!", st.vbatV)
                    : "CẢNH BÁO: BẢO VỆ VẠCH ĐEN (SENS1 PB0) ĐANG KÍCH HOẠT!");
        }

        if (currentTab == 0) {
            // Update 4-mode toggle button highlights (Active FSM + Pending ACK indicator)
            int activeIdx = -1;
            if ("ARMED".equals(fsm)) activeIdx = 0;
            else if ("MANUAL".equals(fsm)) activeIdx = 1;
            else if ("RUN".equals(fsm) || "START_DELAY".equals(fsm)) activeIdx = 2;
            else if ("RECOVERY".equals(fsm)) activeIdx = 3;

            for (int i = 0; i < 4; i++) {
                boolean isAct = (i == activeIdx);
                boolean isPending = (st.pendingModeReq == MODE_CODES[i]);
                modeBtns[i].setText(isPending ? (MODE_LABELS[i] + "…") : (isAct ? ("● " + MODE_LABELS[i]) : MODE_LABELS[i]));
                modeBtns[i].setBackground(UiKit.box(this,
                        isAct ? MODE_SOFT[i] : UiKit.C_CARD,
                        (isAct || isPending) ? MODE_COLORS[i] : UiKit.C_HAIRLINE, 6));
                modeBtns[i].setTextColor((isAct || isPending) ? MODE_COLORS[i] : UiKit.C_MUTE);
            }

            tvDriveLR.setText(String.format(Locale.US, "L:%+3d%% · R:%+3d%%%s%s",
                    st.cmdLeftPct, st.cmdRightPct,
                    st.turboActive ? " [T]" : "",
                    st.adasEnabled ? " [A]" : ""));
        } else if (currentTab == 1) {
            // Playground tab: update Radar + active button highlights
            radarDrawView.updateTelemetry(st.tof0, st.tof1, st.tof2, st.tof3, st.yawDeg);
            int pm = st.activePlayMode;
            tvPlayStatus.setText(pm == PlayEngine.PLAY_NONE
                    ? "Sẵn sàng · Chọn trò nghịch hoặc vẽ đường"
                    : ("▶ " + service.playEngine.statusText()));
            tvPlayStatus.setTextColor(pm == PlayEngine.PLAY_NONE ? UiKit.C_MUTE : UiKit.C_GREEN);
            btnPlayStop.setVisibility(pm == PlayEngine.PLAY_NONE ? View.INVISIBLE : View.VISIBLE);

            for (int i = 0; i < playBtns.length; i++) {
                boolean act = (pm == PLAY_BTN_MODES[i]);
                int col = PLAY_BTN_COLORS[i];
                int soft = (col & 0x00FFFFFF) | 0x26000000;
                playBtns[i].setBackground(UiKit.box(this,
                        act ? soft : UiKit.C_SURFACE,
                        act ? col : UiKit.C_HAIRLINE, 6));
                playBtns[i].setTextColor(act ? col : UiKit.C_BODY);
            }
        } else if (currentTab == 2) {
            int[] tofs = {st.tof0, st.tof1, st.tof2, st.tof3};
            for (int i = 0; i < 4; i++) {
                int v = tofs[i];
                boolean valid = (v < 255);
                tofBars[i].setProgress(valid ? Math.min(120, v) : 0);
                tofVals[i].setText(valid ? (v + " cm") : "OUT");
                tofVals[i].setTextColor(!valid ? UiKit.C_ASH
                        : (v < 25 ? UiKit.C_RED : (v < 60 ? UiKit.C_YELLOW : UiKit.C_GREEN)));
            }
            tvImu.setText(String.format(Locale.US, "Pitch: %+5.1f°   Roll: %+5.1f°   Yaw: %+6.1f°",
                    st.pitchDeg, st.rollDeg, st.yawDeg));
            tvEnc.setText(String.format(Locale.US, "Enc L/R: %+4d / %+4d xung   SW3: %s",
                    st.encL, st.encR, st.isSw3Held() ? "GIỮ" : "NHẢ"));
            lineBar.setProgress(Math.min(4095, st.lineLeftRaw));
            tvLineDetail.setText(String.format(Locale.US, "S1 ADC: %d / Thr: %d · %s",
                    st.lineLeftRaw, st.lineThreshold,
                    st.hasLine ? (st.isLeftTape() ? "BĂNG DÍNH ĐEN" : "SÀN TRẮNG") : "Chờ dữ liệu"));
            tvBleStats.setText(String.format(Locale.US,
                    "%s [%s] · RSSI %d dBm (%s)\nRX: %d · TX: %d (drop %d) · CRC err: %d\nMất gói lên/xuống: %d / %d · Nối lại: %d\nMODE ok/retry/to: %d / %d / %d",
                    st.deviceName, st.deviceMac, st.rssi, st.linkDetail,
                    st.rxFrames, st.txFrames, st.txDropped, st.crcErrors,
                    st.upLost, st.dnLost, st.reconnects,
                    service.modeChannel.okCount, service.modeChannel.retryCount, service.modeChannel.timeoutCount));
        } else if (currentTab == 3) {
            if (st.paramsVersion != lastParamsVer) {
                lastParamsVer = st.paramsVersion;
                Map<String, Float> map = st.snapshotParams();
                paramKeys.clear();
                paramRows.clear();
                for (Map.Entry<String, Float> e : map.entrySet()) {
                    paramKeys.add(e.getKey());
                    paramRows.add(String.format(Locale.US, "%-12s = %s", e.getKey(), e.getValue()));
                }
                if (paramRows.isEmpty()) {
                    paramRows.add("(Chưa có tham số — bấm ĐỌC ($GET) để tải từ xe)");
                }
                paramAdapter.notifyDataSetChanged();
            }
            if (st.logVersion != lastLogVer) {
                refreshLogView();
            }
        }
    }

    private void refreshLogView() {
        if (service == null) return;
        lastLogVer = service.state.logVersion;
        List<String> logs = service.state.snapshotLogs();
        StringBuilder sb = new StringBuilder(logs.size() * 32);
        for (String line : logs) {
            String up = line.toUpperCase();
            if ("ack".equals(logFilter) && !(up.contains("ACK") || up.contains("-> OK"))) continue;
            if ("err".equals(logFilter) && !(up.contains("ERR") || up.contains("NAK") || up.contains("FAIL") || up.contains("REFUSED") || up.contains("TIMEOUT"))) continue;
            sb.append(line).append('\n');
        }
        tvLog.setText(sb.length() > 0 ? sb.toString() : "(Trống)\n");
        logScroll.post(() -> logScroll.fullScroll(View.FOCUS_DOWN));
    }
}
