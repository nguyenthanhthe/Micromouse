package com.micromouse.hub;

import android.os.SystemClock;

/**
 * Zero-allocation 30 Hz closed-loop playground & ADAS engine for UET Team 16 Micromouse.
 * Computes differential drive {leftPct, rightPct} into caller-owned int[2] arrays.
 *
 * Sign convention:
 *  - ToF layout: T0 (+40 deg, left), T1 (+10 deg, front-left), T2 (-10 deg, front-right), T3 (-40 deg, right)
 *  - Positive angle / yaw = CCW (left turn): leftPct decreases, rightPct increases
 */
public final class PlayEngine {
    public static final int PLAY_NONE = 0;
    public static final int PLAY_FOLLOW_ME = 1;
    public static final int PLAY_ROOMBA = 2;
    public static final int PLAY_MINI_SUMO = 3;
    public static final int PLAY_SPIN_180 = 4;
    public static final int PLAY_SPIN_360 = 5;
    public static final int PLAY_FIGURE_8 = 6;
    public static final int PLAY_DANCE = 7;
    public static final int PLAY_DRAW_PATH = 8;

    private volatile int mode = PLAY_NONE;
    private volatile String status = "Tắt";

    private long modeStartMs = 0L;
    private long phaseStartMs = 0L;
    private int subPhase = 0;

    private float targetYawDeg = 0f;
    private float prevYawDeg = 0f;
    private float accumYawDeg = 0f;
    private int spinDir = 1; // +1 = CCW (left), -1 = CW (right)

    // Draw-path buffers
    private float[] pathTurnDegs;
    private float[] pathDistCms;
    private int pathCount = 0;
    private int pathIndex = 0;
    private int pathSubPhase = 0; // 0 = turn, 1 = drive
    private long driveDurMs = 0L;

    public int getMode() {
        return mode;
    }

    public boolean isActive() {
        return mode != PLAY_NONE;
    }

    public String statusText() {
        return status;
    }

    public static String modeLabel(int mode) {
        return switch (mode) {
            case PLAY_FOLLOW_ME -> "Theo tay";
            case PLAY_ROOMBA -> "Roomba";
            case PLAY_MINI_SUMO -> "Mini Sumo";
            case PLAY_SPIN_180 -> "Xoay 180°";
            case PLAY_SPIN_360 -> "Xoay 360°";
            case PLAY_FIGURE_8 -> "Số 8";
            case PLAY_DANCE -> "Nhảy lắc";
            case PLAY_DRAW_PATH -> "Chạy nét vẽ";
            default -> "Tắt";
        };
    }

    public synchronized void start(int newMode, RobotState st, long nowMs) {
        if (newMode <= PLAY_NONE || newMode > PLAY_DRAW_PATH) {
            stop();
            return;
        }
        float yaw = (st != null) ? st.yawDeg : 0f;
        modeStartMs = nowMs;
        phaseStartMs = nowMs;
        subPhase = 0;
        prevYawDeg = yaw;
        accumYawDeg = 0f;
        spinDir = 1;

        if (newMode == PLAY_DRAW_PATH) {
            if (pathCount <= 0 || pathTurnDegs == null || pathDistCms == null) {
                stop();
                return;
            }
            pathIndex = 0;
            pathSubPhase = 0;
            targetYawDeg = wrap180(yaw + pathTurnDegs[0]);
            driveDurMs = 0L;
            mode = PLAY_DRAW_PATH;
            status = "Nét vẽ: đang xoay";
            return;
        }

        mode = newMode;
        switch (newMode) {
            case PLAY_FOLLOW_ME -> status = "Theo tay: chờ mục tiêu";
            case PLAY_ROOMBA -> status = "Roomba: đang khám phá";
            case PLAY_MINI_SUMO -> status = "Sumo: quét đối thủ";
            case PLAY_SPIN_180 -> {
                targetYawDeg = wrap180(yaw + 180f);
                status = "Đang xoay 180°";
            }
            case PLAY_SPIN_360 -> status = "Đang xoay 360°";
            case PLAY_FIGURE_8 -> status = "Số 8: cua trái";
            case PLAY_DANCE -> status = "Nhảy lắc: bắt đầu!";
            default -> stop();
        }
    }

    public synchronized void startDrawPath(float[] turnDegs, float[] distCms) {
        startDrawPath(turnDegs, distCms, null, SystemClock.elapsedRealtime());
    }

    public synchronized void startDrawPath(float[] turnDegs, float[] distCms, RobotState st, long nowMs) {
        if (turnDegs == null || distCms == null) {
            stop();
            return;
        }
        int n = Math.min(turnDegs.length, distCms.length);
        if (n <= 0) {
            stop();
            return;
        }
        pathTurnDegs = new float[n];
        pathDistCms = new float[n];
        System.arraycopy(turnDegs, 0, pathTurnDegs, 0, n);
        System.arraycopy(distCms, 0, pathDistCms, 0, n);
        pathCount = n;
        start(PLAY_DRAW_PATH, st, nowMs);
    }

    public synchronized void stop() {
        mode = PLAY_NONE;
        subPhase = 0;
        status = "Tắt";
    }

    /**
     * Step closed-loop play engine at 30 Hz. Writes {leftPct, rightPct} into out[0..1].
     * @return true if play mode remains active, false if stopped or auto-completed.
     */
    public synchronized boolean step(long nowMs, RobotState st, int[] out) {
        out[0] = 0;
        out[1] = 0;
        if (mode == PLAY_NONE || st == null) {
            return false;
        }
        int cap = clamp(st.speedCapPct, 15, 100);

        return switch (mode) {
            case PLAY_FOLLOW_ME -> { stepFollowMe(st, cap, out); yield true; }
            case PLAY_ROOMBA -> { stepRoomba(nowMs, st, cap, out); yield true; }
            case PLAY_MINI_SUMO -> { stepMiniSumo(nowMs, st, cap, out); yield true; }
            case PLAY_SPIN_180 -> stepSpin180(nowMs, st, cap, out);
            case PLAY_SPIN_360 -> stepSpin360(nowMs, st, cap, out);
            case PLAY_FIGURE_8 -> stepFigure8(nowMs, cap, out);
            case PLAY_DANCE -> stepDance(nowMs, cap, out);
            case PLAY_DRAW_PATH -> stepDrawPath(nowMs, st, cap, out);
            default -> false;
        };
    }

    /**
     * ADAS collision avoidance & wall centering overlay for manual drive.
     * Reverse is always allowed so the robot is never trapped.
     */
    public static void applyAdas(int leftPct, int rightPct, RobotState st, int[] out) {
        out[0] = leftPct;
        out[1] = rightPct;
        if (st == null || !st.hasTelemetry) {
            return;
        }
        if (leftPct + rightPct <= 0) {
            return; // Reverse or stationary: never block user
        }

        int t0 = validTof(st.tof0);
        int t1 = validTof(st.tof1);
        int t2 = validTof(st.tof2);
        int t3 = validTof(st.tof3);
        int frontMin = Math.min(t1, t2);

        if (frontMin < 20) {
            // AEB hard stop
            out[0] = 0;
            out[1] = 0;
            return;
        }
        if (frontMin < 32) {
            float scale = (frontMin - 20f) / 12f;
            out[0] = Math.round(out[0] * scale);
            out[1] = Math.round(out[1] * scale);
        }

        if (t0 < 16) {
            out[0] += 14;
            out[1] -= 14;
        }
        if (t3 < 16) {
            out[0] -= 14;
            out[1] += 14;
        }

        out[0] = clamp(out[0], -100, 100);
        out[1] = clamp(out[1], -100, 100);
    }

    // ---- Mode Implementations (zero allocations) ----

    private void stepFollowMe(RobotState st, int cap, int[] out) {
        if (!st.hasTelemetry) {
            status = "Theo tay: chờ cảm biến";
            return;
        }
        int t0 = validTof(st.tof0);
        int t1 = validTof(st.tof1);
        int t2 = validTof(st.tof2);
        int t3 = validTof(st.tof3);

        int minD = Math.min(Math.min(t0, t1), Math.min(t2, t3));
        if (minD >= 50) {
            status = "Theo tay: chờ tay (<50cm)";
            return;
        }

        float w0 = (t0 < 50) ? (50 - t0) * (50 - t0) : 0f;
        float w1 = (t1 < 50) ? (50 - t1) * (50 - t1) : 0f;
        float w2 = (t2 < 50) ? (50 - t2) * (50 - t2) : 0f;
        float w3 = (t3 < 50) ? (50 - t3) * (50 - t3) : 0f;
        float wSum = w0 + w1 + w2 + w3;
        float angleDeg = (wSum > 0f) ? ((w0 * 40f + w1 * 10f - w2 * 10f - w3 * 40f) / wSum) : 0f;

        int maxFwd = Math.max(20, Math.round(cap * 0.75f));
        int maxRev = Math.max(18, Math.round(cap * 0.65f));
        int fwd;
        if (minD >= 22 && minD <= 48) {
            fwd = clamp(Math.round((minD - 17f) * 2.0f), 16, maxFwd);
            status = "Theo tay: tiến lại gần";
        } else if (minD > 48) {
            fwd = Math.min(18, maxFwd);
            status = "Theo tay: bám mục tiêu";
        } else if (minD < 13) {
            fwd = -clamp(Math.round((15f - minD) * 3.5f), 18, maxRev);
            status = "Theo tay: lùi giữ khoảng cách";
        } else {
            fwd = 0;
            status = "Theo tay: giữ ~17cm";
        }

        int steer = 0;
        if (Math.abs(angleDeg) >= 4f) {
            int maxSteer = Math.max(18, Math.round(cap * 0.65f));
            steer = clamp(Math.round(angleDeg * 0.9f), -maxSteer, maxSteer);
        }

        out[0] = clamp(fwd - steer, -cap, cap);
        out[1] = clamp(fwd + steer, -cap, cap);
    }

    private void stepRoomba(long nowMs, RobotState st, int cap, int[] out) {
        if (!st.hasTelemetry) {
            status = "Roomba: chờ cảm biến";
            return;
        }
        int t0 = validTof(st.tof0);
        int t1 = validTof(st.tof1);
        int t2 = validTof(st.tof2);
        int t3 = validTof(st.tof3);

        if (subPhase == 0) {
            // Cruise
            int frontMin = Math.min(t1, t2);
            if (frontMin < 12 || (t0 < 12 && t3 < 12 && frontMin < 18)) {
                subPhase = 1;
                phaseStartMs = nowMs;
                status = "Roomba: kẹt góc -> lùi";
                int rev = -Math.max(20, Math.round(cap * 0.55f));
                out[0] = rev;
                out[1] = rev;
                return;
            }
            if (t1 < 28 || t2 < 28 || t0 < 16 || t3 < 16) {
                spinDir = ((t0 + t1) >= (t2 + t3)) ? 1 : -1;
                prevYawDeg = st.yawDeg;
                accumYawDeg = 0f;
                phaseStartMs = nowMs;
                subPhase = 2;
                status = (spinDir > 0) ? "Roomba: tránh -> xoay trái" : "Roomba: tránh -> xoay phải";
                int sp = Math.max(26, Math.round(cap * 0.60f));
                out[0] = -spinDir * sp;
                out[1] = spinDir * sp;
                return;
            }
            int cruise = Math.max(18, Math.round(cap * 0.65f));
            out[0] = cruise;
            out[1] = cruise;
            status = "Roomba: đang khám phá";
        } else if (subPhase == 1) {
            // Brief backup when boxed in
            if (nowMs - phaseStartMs >= 350L) {
                spinDir = ((t0 + t1) >= (t2 + t3)) ? 1 : -1;
                prevYawDeg = st.yawDeg;
                accumYawDeg = 0f;
                phaseStartMs = nowMs;
                subPhase = 2;
                status = (spinDir > 0) ? "Roomba: xoay trái thoát kẹt" : "Roomba: xoay phải thoát kẹt";
            } else {
                int rev = -Math.max(20, Math.round(cap * 0.55f));
                out[0] = rev;
                out[1] = rev;
            }
        } else {
            // Spin in place for ~450-700ms using yawDeg delta >= 75 deg
            accumYawDeg += Math.abs(wrap180(st.yawDeg - prevYawDeg));
            prevYawDeg = st.yawDeg;
            long dt = nowMs - phaseStartMs;
            if ((dt >= 450L && accumYawDeg >= 75f) || dt >= 700L) {
                subPhase = 0;
                phaseStartMs = nowMs;
                status = "Roomba: đang khám phá";
                int cruise = Math.max(18, Math.round(cap * 0.65f));
                out[0] = cruise;
                out[1] = cruise;
            } else {
                int sp = Math.max(26, Math.round(cap * 0.60f));
                out[0] = -spinDir * sp;
                out[1] = spinDir * sp;
            }
        }
    }

    private void stepMiniSumo(long nowMs, RobotState st, int cap, int[] out) {
        if (subPhase == 0 && (st.isLeftTape() || st.isLineGuardActive())) {
            subPhase = 1;
            phaseStartMs = nowMs;
            status = "Sumo: chạm biên -> lùi gấp!";
        }

        if (subPhase == 1) {
            // Instant reverse 350ms
            if (nowMs - phaseStartMs >= 350L) {
                subPhase = 2;
                phaseStartMs = nowMs;
                prevYawDeg = st.yawDeg;
                accumYawDeg = 0f;
                spinDir = -spinDir;
                status = "Sumo: quay 135° tránh biên";
            } else {
                int rev = -Math.min(75, Math.max(35, cap));
                out[0] = rev;
                out[1] = rev;
                return;
            }
        }

        if (subPhase == 2) {
            // Spin 135 deg
            accumYawDeg += Math.abs(wrap180(st.yawDeg - prevYawDeg));
            prevYawDeg = st.yawDeg;
            if (accumYawDeg >= 135f || (nowMs - phaseStartMs) >= 1200L) {
                subPhase = 0;
                phaseStartMs = nowMs;
                status = "Sumo: quét đối thủ";
            } else {
                int sp = Math.min(70, Math.max(35, cap));
                out[0] = -spinDir * sp;
                out[1] = spinDir * sp;
                return;
            }
        }

        // Subphase 0: search or charge
        int t0 = validTof(st.tof0);
        int t1 = validTof(st.tof1);
        int t2 = validTof(st.tof2);
        int t3 = validTof(st.tof3);
        int minD = Math.min(Math.min(t0, t1), Math.min(t2, t3));

        if (st.hasTelemetry && minD < 42) {
            float w0 = (t0 < 42) ? (42 - t0) * (42 - t0) : 0f;
            float w1 = (t1 < 42) ? (42 - t1) * (42 - t1) : 0f;
            float w2 = (t2 < 42) ? (42 - t2) * (42 - t2) : 0f;
            float w3 = (t3 < 42) ? (42 - t3) * (42 - t3) : 0f;
            float wSum = w0 + w1 + w2 + w3;
            float angleDeg = (wSum > 0f) ? ((w0 * 40f + w1 * 10f - w2 * 10f - w3 * 40f) / wSum) : 0f;

            int charge = Math.min(85, cap);
            int steer = clamp(Math.round(angleDeg * 1.1f), -charge / 2, charge / 2);
            out[0] = clamp(charge - steer, -charge, charge);
            out[1] = clamp(charge + steer, -charge, charge);
            status = "Sumo: TẤN CÔNG!";
        } else {
            int radar = Math.max(22, Math.round(cap * 0.45f));
            out[0] = -radar;
            out[1] = radar;
            status = "Sumo: quét đối thủ";
        }
    }

    private boolean stepSpin180(long nowMs, RobotState st, int cap, int[] out) {
        float err = wrap180(targetYawDeg - st.yawDeg);
        long dt = nowMs - modeStartMs;
        if (Math.abs(err) < 6f || dt >= 2500L) {
            mode = PLAY_NONE;
            status = "Hoàn thành xoay 180°";
            return false;
        }
        int mag = clamp(Math.round(Math.abs(err) * 0.7f), 24, Math.min(65, cap));
        int dir = (err >= 0f) ? 1 : -1;
        out[0] = -dir * mag;
        out[1] = dir * mag;
        status = "Đang xoay 180°";
        return true;
    }

    private boolean stepSpin360(long nowMs, RobotState st, int cap, int[] out) {
        accumYawDeg += Math.abs(wrap180(st.yawDeg - prevYawDeg));
        prevYawDeg = st.yawDeg;
        long dt = nowMs - modeStartMs;
        if (accumYawDeg >= 352f || dt >= 4000L) {
            mode = PLAY_NONE;
            status = "Hoàn thành xoay 360°";
            return false;
        }
        float rem = 360f - accumYawDeg;
        int mag = clamp(Math.round(rem * 0.6f), 28, Math.min(70, cap));
        out[0] = -mag;
        out[1] = mag;
        status = "Đang xoay 360°";
        return true;
    }

    private boolean stepFigure8(long nowMs, int cap, int[] out) {
        long dt = nowMs - modeStartMs;
        int outer = Math.max(30, Math.round(cap * 0.75f));
        int inner = Math.max(12, Math.round(cap * 0.25f));
        if (dt < 2200L) {
            out[0] = inner;
            out[1] = outer;
            status = "Số 8: cua trái";
            return true;
        }
        if (dt < 4400L) {
            out[0] = outer;
            out[1] = inner;
            status = "Số 8: cua phải";
            return true;
        }
        mode = PLAY_NONE;
        status = "Hoàn thành số 8";
        return false;
    }

    private boolean stepDance(long nowMs, int cap, int[] out) {
        long dt = nowMs - modeStartMs;
        int sp = Math.max(30, Math.round(cap * 0.65f));
        if (dt < 500L) {
            out[0] = -sp; out[1] = sp;
            status = "Nhảy lắc: lắc trái";
        } else if (dt < 1000L) {
            out[0] = sp; out[1] = -sp;
            status = "Nhảy lắc: lắc phải";
        } else if (dt < 1500L) {
            out[0] = sp; out[1] = sp;
            status = "Nhảy lắc: tiến lên";
        } else if (dt < 2000L) {
            out[0] = -sp; out[1] = -sp;
            status = "Nhảy lắc: lùi nhịp";
        } else if (dt < 3200L) {
            out[0] = -sp; out[1] = sp;
            status = "Nhảy lắc: xoay vòng";
        } else if (dt < 3650L) {
            out[0] = sp; out[1] = -sp;
            status = "Nhảy lắc: lắc phải";
        } else if (dt < 4100L) {
            out[0] = -sp; out[1] = sp;
            status = "Nhảy lắc: lắc trái";
        } else if (dt < 4500L) {
            out[0] = sp; out[1] = -sp;
            status = "Nhảy lắc: kết thúc!";
        } else {
            mode = PLAY_NONE;
            status = "Hoàn thành nhảy lắc";
            return false;
        }
        return true;
    }

    private boolean stepDrawPath(long nowMs, RobotState st, int cap, int[] out) {
        if (pathIndex >= pathCount) {
            mode = PLAY_NONE;
            status = "Hoàn thành nét vẽ";
            return false;
        }

        if (pathSubPhase == 0) {
            // Turn closed-loop to targetYawDeg
            float err = wrap180(targetYawDeg - st.yawDeg);
            long dt = nowMs - phaseStartMs;
            if (Math.abs(err) < 6f || dt >= 2200L) {
                pathSubPhase = 1;
                phaseStartMs = nowMs;
                float dist = Math.max(0f, pathDistCms[pathIndex]);
                driveDurMs = Math.round((dist / 28f) * 1000f);
                status = "Nét vẽ: chạy thẳng";
                return true;
            }
            int mag = clamp(Math.round(Math.abs(err) * 0.7f), 24, Math.min(60, cap));
            int dir = (err >= 0f) ? 1 : -1;
            out[0] = -dir * mag;
            out[1] = dir * mag;
            status = "Nét vẽ: đang xoay";
            return true;
        } else {
            // Drive forward with front ToF < 15 cm safety stop
            int frontMin = Math.min(validTof(st.tof1), validTof(st.tof2));
            if (st.hasTelemetry && frontMin < 15) {
                mode = PLAY_NONE;
                status = "Nét vẽ: dừng tránh vật cản!";
                return false;
            }
            long dt = nowMs - phaseStartMs;
            if (dt >= driveDurMs) {
                pathIndex++;
                if (pathIndex >= pathCount) {
                    mode = PLAY_NONE;
                    status = "Hoàn thành nét vẽ";
                    return false;
                }
                pathSubPhase = 0;
                phaseStartMs = nowMs;
                targetYawDeg = wrap180(st.yawDeg + pathTurnDegs[pathIndex]);
                status = "Nét vẽ: đang xoay";
                return true;
            }
            int spd = Math.max(24, Math.min(55, Math.round(cap * 0.65f)));
            float yawErr = wrap180(targetYawDeg - st.yawDeg);
            int corr = clamp(Math.round(yawErr * 0.6f), -12, 12);
            out[0] = clamp(spd - corr, -cap, cap);
            out[1] = clamp(spd + corr, -cap, cap);
            status = "Nét vẽ: chạy thẳng";
            return true;
        }
    }

    // ---- Math Helpers ----

    private static int validTof(int rawCm) {
        return (rawCm > 0 && rawCm < 255) ? rawCm : 255;
    }

    private static float wrap180(float deg) {
        float d = deg % 360f;
        if (d > 180f) d -= 360f;
        else if (d < -180f) d += 360f;
        return d;
    }

    private static int clamp(int v, int lo, int hi) {
        return Math.max(lo, Math.min(hi, v));
    }
}
