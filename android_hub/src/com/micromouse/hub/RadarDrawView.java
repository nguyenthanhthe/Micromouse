package com.micromouse.hub;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

import java.util.Locale;

/**
 * Dual-mode, zero-allocation Raycast-styled custom View:
 *  1. Live 2D Laser ToF Radar (200-deg forward arc, 4 ToF sector wedges, range rings, yaw badge).
 *  2. Interactive 1-finger Draw-to-Drive polyline overlay with segment extraction for BleLinkService.
 */
public final class RadarDrawView extends View {
    public interface OnPathChangedListener {
        void onPathChanged(int pointCount);
    }

    private static final float MAX_RANGE_CM = 120f;
    private static final float ARC_START_DEG = -190f;
    private static final float ARC_SWEEP_DEG = 200f;
    private static final float WEDGE_HALF_DEG = 11f;
    private static final float WEDGE_SWEEP_DEG = 22f;

    // T0 = +40° (left), T1 = +10° (front-left), T2 = -10° (front-right), T3 = -40° (right)
    private static final float[] TOF_CANVAS_DEG = {-130f, -100f, -80f, -50f};
    private static final float[] RING_FRACS = {0.25f, 0.50f, 0.75f, 1.00f};
    private static final String[] RING_LABELS = {"30", "60", "90", "120cm"};
    private static final String HINT_TEXT = "VẼ ĐƯỜNG BẰNG NGÓN TAY";

    private static final int MAX_POINTS = 40;
    private static final float RESAMPLE_DP = 14f;
    private static final float FLOOR_HEIGHT_CM = 100f;
    private static final float SEG_MIN_CM = 8f;
    private static final float SEG_MAX_CM = 45f;

    private final float density;
    private final float resamplePx;

    // Pre-allocated Paints (zero allocations in onDraw)
    private final Paint pDishFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pRing = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pOuterArc = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pGuide = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pRangeText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pWedgeFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pWedgeArc = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pWedgeDash = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pTofText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBotBody = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBotStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBotAccent = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBadgeBg = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBadgeStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pBadgeText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pHintText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pPathGlow = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pPathCore = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pStartHalo = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pStartDot = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pEndArrow = new Paint(Paint.ANTI_ALIAS_FLAG);

    // Pre-allocated geometry helpers
    private final RectF ovalTemp = new RectF();
    private final RectF badgeRect = new RectF();
    private final RectF botRect = new RectF();
    private final RectF wheelRect = new RectF();
    private final Path drawPath = new Path();
    private final Path arrowPath = new Path();
    private final Path botNosePath = new Path();

    // Precomputed trig for the 4 ToF center rays
    private final float[] tofCos = new float[4];
    private final float[] tofSin = new float[4];

    // Live telemetry state (labels formatted outside onDraw)
    private final int[] tofCm = {255, 255, 255, 255};
    private final String[] tofLabels = {"--", "--", "--", "--"};
    private float yawDeg = 0f;
    private String yawLabel = "YAW +0.0°";

    // Draw-to-Drive polyline storage
    private final float[] ptsX = new float[MAX_POINTS];
    private final float[] ptsY = new float[MAX_POINTS];
    private int pointCount = 0;
    private int activePointerId = MotionEvent.INVALID_POINTER_ID;
    private OnPathChangedListener pathListener;

    // Layout geometry
    private float cx, cy, maxR;

    public RadarDrawView(Context ctx) {
        super(ctx);
        density = ctx.getResources().getDisplayMetrics().density;
        resamplePx = RESAMPLE_DP * density;

        for (int i = 0; i < 4; i++) {
            double rad = Math.toRadians(TOF_CANVAS_DEG[i]);
            tofCos[i] = (float) Math.cos(rad);
            tofSin[i] = (float) Math.sin(rad);
        }

        pDishFill.setStyle(Paint.Style.FILL);
        pDishFill.setColor(0xFF0A0C0F);

        pRing.setStyle(Paint.Style.STROKE);
        pRing.setStrokeWidth(1f * density);
        pRing.setColor(UiKit.C_HAIRLINE);

        pOuterArc.setStyle(Paint.Style.STROKE);
        pOuterArc.setStrokeWidth(1.25f * density);
        pOuterArc.setColor(0xFF32363A);

        pGuide.setStyle(Paint.Style.STROKE);
        pGuide.setStrokeWidth(0.9f * density);
        pGuide.setColor(0xFF1A1D21);

        pRangeText.setColor(UiKit.C_ASH);
        pRangeText.setTypeface(Typeface.MONOSPACE);
        pRangeText.setTextSize(9.5f * density);
        pRangeText.setTextAlign(Paint.Align.LEFT);

        pWedgeFill.setStyle(Paint.Style.FILL);

        pWedgeArc.setStyle(Paint.Style.STROKE);
        pWedgeArc.setStrokeWidth(2.6f * density);
        pWedgeArc.setStrokeCap(Paint.Cap.ROUND);

        pWedgeDash.setStyle(Paint.Style.STROKE);
        pWedgeDash.setStrokeWidth(1.1f * density);
        pWedgeDash.setColor(0x406A6B6C);
        pWedgeDash.setPathEffect(new DashPathEffect(new float[]{4f * density, 5f * density}, 0f));

        pTofText.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));
        pTofText.setTextSize(10f * density);
        pTofText.setTextAlign(Paint.Align.CENTER);

        pBotBody.setStyle(Paint.Style.FILL);
        pBotBody.setColor(UiKit.C_ELEV);

        pBotStroke.setStyle(Paint.Style.STROKE);
        pBotStroke.setStrokeWidth(1.4f * density);
        pBotStroke.setColor(UiKit.C_INK);

        pBotAccent.setStyle(Paint.Style.FILL);
        pBotAccent.setColor(UiKit.C_BLUE);

        pBadgeBg.setStyle(Paint.Style.FILL);
        pBadgeBg.setColor(UiKit.C_ELEV);

        pBadgeStroke.setStyle(Paint.Style.STROKE);
        pBadgeStroke.setStrokeWidth(1f * density);
        pBadgeStroke.setColor(UiKit.C_HAIRLINE);

        pBadgeText.setColor(UiKit.C_INK);
        pBadgeText.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));
        pBadgeText.setTextSize(10.5f * density);
        pBadgeText.setTextAlign(Paint.Align.LEFT);

        pHintText.setColor(UiKit.C_MUTE);
        pHintText.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.NORMAL));
        pHintText.setTextSize(9.5f * density);
        pHintText.setTextAlign(Paint.Align.RIGHT);

        pPathGlow.setStyle(Paint.Style.STROKE);
        pPathGlow.setStrokeWidth(8.5f * density);
        pPathGlow.setStrokeCap(Paint.Cap.ROUND);
        pPathGlow.setStrokeJoin(Paint.Join.ROUND);
        pPathGlow.setColor(UiKit.C_BLUE_SOFT);

        pPathCore.setStyle(Paint.Style.STROKE);
        pPathCore.setStrokeWidth(2.6f * density);
        pPathCore.setStrokeCap(Paint.Cap.ROUND);
        pPathCore.setStrokeJoin(Paint.Join.ROUND);
        pPathCore.setColor(UiKit.C_BLUE);

        pStartHalo.setStyle(Paint.Style.FILL);
        pStartHalo.setColor(UiKit.C_GREEN_SOFT);

        pStartDot.setStyle(Paint.Style.FILL);
        pStartDot.setColor(UiKit.C_GREEN);

        pEndArrow.setStyle(Paint.Style.FILL);
        pEndArrow.setColor(UiKit.C_YELLOW);
    }

    public void setOnPathChangedListener(OnPathChangedListener listener) {
        this.pathListener = listener;
    }

    public void updateTelemetry(int t0, int t1, int t2, int t3, float yawDeg) {
        boolean changed = (tofCm[0] != t0 || tofCm[1] != t1 || tofCm[2] != t2
                || tofCm[3] != t3 || Math.abs(this.yawDeg - yawDeg) > 0.05f);
        tofCm[0] = t0;
        tofCm[1] = t1;
        tofCm[2] = t2;
        tofCm[3] = t3;
        for (int i = 0; i < 4; i++) {
            int d = tofCm[i];
            tofLabels[i] = (d <= 0 || d >= 255) ? "--" : Integer.toString(d);
        }
        this.yawDeg = yawDeg;
        this.yawLabel = String.format(Locale.US, "YAW %+.1f°", yawDeg);
        if (changed) {
            invalidate();
        }
    }

    public void clearPath() {
        pointCount = 0;
        activePointerId = MotionEvent.INVALID_POINTER_ID;
        drawPath.reset();
        if (pathListener != null) {
            pathListener.onPathChanged(0);
        }
        invalidate();
    }

    public boolean hasPath() {
        return pointCount >= 2;
    }

    /**
     * Converts the drawn polyline into {turnDegs[], distCms[]} relative to the starting segment
     * heading. Canvas height maps to ~100 cm of floor travel; each segment is clamped to 8..45 cm.
     */
    public float[][] extractSegments() {
        if (pointCount < 2) {
            return new float[][]{new float[0], new float[0]};
        }
        float refH = getHeight() > 0 ? getHeight() : (260f * density);
        float cmPerPx = FLOOR_HEIGHT_CM / Math.max(1f, refH);

        // Coalesce densely sampled points into clean driving waypoints
        int[] wpIdx = new int[MAX_POINTS];
        int wpCount = 0;
        wpIdx[wpCount++] = 0;

        int anchor = 0;
        for (int i = 1; i < pointCount - 1; i++) {
            float chordCm = dist(ptsX[anchor], ptsY[anchor], ptsX[i], ptsY[i]) * cmPerPx;
            if (chordCm >= 40f) {
                wpIdx[wpCount++] = i;
                anchor = i;
                continue;
            }
            if (chordCm >= SEG_MIN_CM) {
                // Check max perpendicular deviation of intermediate points against chord anchor -> i+1
                float maxErrCm = maxPerpDist(anchor, i + 1) * cmPerPx;
                if (maxErrCm >= 3.2f) {
                    wpIdx[wpCount++] = i;
                    anchor = i;
                }
            }
        }
        int last = pointCount - 1;
        if (wpIdx[wpCount - 1] != last) {
            float tailCm = dist(ptsX[anchor], ptsY[anchor], ptsX[last], ptsY[last]) * cmPerPx;
            if (wpCount > 1 && tailCm < 4f) {
                wpIdx[wpCount - 1] = last;
            } else {
                wpIdx[wpCount++] = last;
            }
        }

        int segCount = wpCount - 1;
        float[] turnDegs = new float[segCount];
        float[] distCms = new float[segCount];

        float prevHeading = 0f;
        for (int s = 0; s < segCount; s++) {
            int a = wpIdx[s];
            int b = wpIdx[s + 1];
            float dx = ptsX[b] - ptsX[a];
            float dy = ptsY[b] - ptsY[a];
            // Robotics convention: up (-Y) is 0°, left (-X) is +90° (CCW positive)
            float heading = (float) Math.toDegrees(Math.atan2(-dx, -dy));
            float lenCm = (float) Math.hypot(dx, dy) * cmPerPx;
            distCms[s] = Math.max(SEG_MIN_CM, Math.min(SEG_MAX_CM, lenCm));
            if (s == 0) {
                turnDegs[s] = 0f;
            } else {
                turnDegs[s] = wrap180(heading - prevHeading);
            }
            prevHeading = heading;
        }
        return new float[][]{turnDegs, distCms};
    }

    @Override
    protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
        int minW = Math.round(240f * density);
        int minH = Math.round(210f * density);
        int w = resolveSize(minW, widthMeasureSpec);
        int h = resolveSize(minH, heightMeasureSpec);
        setMeasuredDimension(w, h);
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        cx = w * 0.5f;
        cy = h * 0.88f;
        maxR = Math.min(w * 0.47f, h * 0.80f);
    }

    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth();
        if (w <= 0 || maxR <= 0f) return;

        // 1. Radar dish background + concentric range rings
        ovalTemp.set(cx - maxR, cy - maxR, cx + maxR, cy + maxR);
        c.drawArc(ovalTemp, ARC_START_DEG, ARC_SWEEP_DEG, true, pDishFill);

        // Subtle radial guide lines at center (0°) and ±60°
        c.drawLine(cx, cy, cx, cy - maxR, pGuide);
        for (int i = 0; i < 4; i++) {
            c.drawLine(cx, cy, cx + tofCos[i] * maxR, cy + tofSin[i] * maxR, pGuide);
        }

        // Concentric hairline range rings (30, 60, 90, 120 cm)
        for (int i = 0; i < RING_FRACS.length; i++) {
            float r = maxR * RING_FRACS[i];
            ovalTemp.set(cx - r, cy - r, cx + r, cy + r);
            c.drawArc(ovalTemp, ARC_START_DEG, ARC_SWEEP_DEG, false,
                    i == RING_FRACS.length - 1 ? pOuterArc : pRing);
            // Subtle monospace range label along the right side of the top axis
            c.drawText(RING_LABELS[i], cx + 4f * density, cy - r + 10f * density, pRangeText);
        }

        // 2. Four live ToF laser sector wedges
        for (int i = 0; i < 4; i++) {
            int dCm = tofCm[i];
            float centerDeg = TOF_CANVAS_DEG[i];
            float startDeg = centerDeg - WEDGE_HALF_DEG;

            if (dCm <= 0 || dCm >= 255) {
                // Out of range: faint dashed full-range ray
                c.drawLine(cx, cy, cx + tofCos[i] * maxR, cy + tofSin[i] * maxR, pWedgeDash);
                continue;
            }

            float clampedCm = Math.max(4f, Math.min(MAX_RANGE_CM, (float) dCm));
            float r = (clampedCm / MAX_RANGE_CM) * maxR;

            int solidColor;
            int softColor;
            if (dCm < 25) {
                solidColor = UiKit.C_RED;
                softColor = UiKit.C_RED_SOFT;
            } else if (dCm < 60) {
                solidColor = UiKit.C_YELLOW;
                softColor = UiKit.C_YELLOW_SOFT;
            } else {
                solidColor = UiKit.C_GREEN;
                softColor = UiKit.C_GREEN_SOFT;
            }

            ovalTemp.set(cx - r, cy - r, cx + r, cy + r);
            pWedgeFill.setColor(softColor);
            c.drawArc(ovalTemp, startDeg, WEDGE_SWEEP_DEG, true, pWedgeFill);

            pWedgeArc.setColor(solidColor);
            c.drawArc(ovalTemp, startDeg, WEDGE_SWEEP_DEG, false, pWedgeArc);

            // Numeric cm label slightly past the arc tip (or tucked inside near outer rim)
            float labelR = (r + 13f * density <= maxR + 6f * density)
                    ? (r + 12f * density)
                    : Math.max(18f * density, r - 12f * density);
            float lx = cx + tofCos[i] * labelR;
            float ly = cy + tofSin[i] * labelR + 3.5f * density;
            pTofText.setColor(solidColor);
            c.drawText(tofLabels[i], lx, ly, pTofText);
        }

        // 3. Stylized Micromouse icon at (cx, cy)
        drawMicromouseIcon(c);

        // 4. Draw-to-Drive glowing cyan polyline overlay
        if (pointCount >= 1) {
            if (pointCount >= 2) {
                c.drawPath(drawPath, pPathGlow);
                c.drawPath(drawPath, pPathCore);
                drawEndArrow(c);
            }
            // Start dot (C_GREEN)
            c.drawCircle(ptsX[0], ptsY[0], 7.5f * density, pStartHalo);
            c.drawCircle(ptsX[0], ptsY[0], 3.8f * density, pStartDot);
        }

        // 5. Top-left live Yaw badge & top-right mode hint
        drawHudOverlays(c, w);
    }

    private void drawMicromouseIcon(Canvas c) {
        float bw = 10f * density;
        float bh = 13f * density;
        float ww = 3f * density;
        float wh = 7f * density;

        // Left & right wheels
        wheelRect.set(cx - bw - ww * 0.7f, cy - wh * 0.4f, cx - bw + ww * 0.3f, cy + wh * 0.6f);
        c.drawRoundRect(wheelRect, 1.5f * density, 1.5f * density, pBotStroke);
        wheelRect.set(cx + bw - ww * 0.3f, cy - wh * 0.4f, cx + bw + ww * 0.7f, cy + wh * 0.6f);
        c.drawRoundRect(wheelRect, 1.5f * density, 1.5f * density, pBotStroke);

        // Chassis body
        botRect.set(cx - bw, cy - bh, cx + bw, cy + bh * 0.75f);
        c.drawRoundRect(botRect, 4.5f * density, 4.5f * density, pBotBody);
        c.drawRoundRect(botRect, 4.5f * density, 4.5f * density, pBotStroke);

        // Forward nose chevron
        botNosePath.reset();
        botNosePath.moveTo(cx, cy - bh + 2.5f * density);
        botNosePath.lineTo(cx - 4.2f * density, cy - 1.5f * density);
        botNosePath.lineTo(cx + 4.2f * density, cy - 1.5f * density);
        botNosePath.close();
        c.drawPath(botNosePath, pBotAccent);
    }

    private void drawEndArrow(Canvas c) {
        float ex = ptsX[pointCount - 1];
        float ey = ptsY[pointCount - 1];
        float px = ptsX[pointCount - 2];
        float py = ptsY[pointCount - 2];
        float dx = ex - px;
        float dy = ey - py;
        float len = (float) Math.hypot(dx, dy);
        if (len < 0.001f) return;

        float ux = dx / len;
        float uy = dy / len;
        float nx = -uy;
        float ny = ux;

        float tipLen = 6.5f * density;
        float backLen = 5.5f * density;
        float halfW = 5.2f * density;

        arrowPath.reset();
        arrowPath.moveTo(ex + ux * tipLen, ey + uy * tipLen);
        arrowPath.lineTo(ex - ux * backLen + nx * halfW, ey - uy * backLen + ny * halfW);
        arrowPath.lineTo(ex - ux * backLen - nx * halfW, ey - uy * backLen - ny * halfW);
        arrowPath.close();
        c.drawPath(arrowPath, pEndArrow);
    }

    private void drawHudOverlays(Canvas c, int w) {
        float pad = 10f * density;
        float textW = pBadgeText.measureText(yawLabel);
        float badgeH = 22f * density;
        float badgeW = textW + 14f * density;

        badgeRect.set(pad, pad, pad + badgeW, pad + badgeH);
        c.drawRoundRect(badgeRect, 5f * density, 5f * density, pBadgeBg);
        c.drawRoundRect(badgeRect, 5f * density, 5f * density, pBadgeStroke);
        c.drawText(yawLabel, pad + 7f * density, pad + badgeH * 0.68f, pBadgeText);

        c.drawText(HINT_TEXT, w - pad, pad + badgeH * 0.66f, pHintText);
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        int action = ev.getActionMasked();
        switch (action) {
            case MotionEvent.ACTION_DOWN -> {
                if (getParent() != null) {
                    getParent().requestDisallowInterceptTouchEvent(true);
                }
                activePointerId = ev.getPointerId(0);
                float x = clampX(ev.getX(0));
                float y = clampY(ev.getY(0));
                pointCount = 1;
                ptsX[0] = x;
                ptsY[0] = y;
                drawPath.reset();
                drawPath.moveTo(x, y);
                if (pathListener != null) {
                    pathListener.onPathChanged(pointCount);
                }
                invalidate();
                return true;
            }
            case MotionEvent.ACTION_MOVE -> {
                if (activePointerId == MotionEvent.INVALID_POINTER_ID) return false;
                int idx = ev.findPointerIndex(activePointerId);
                if (idx >= 0 && pointCount > 0 && pointCount < MAX_POINTS) {
                    appendResampled(clampX(ev.getX(idx)), clampY(ev.getY(idx)));
                }
                return true;
            }
            case MotionEvent.ACTION_POINTER_UP -> {
                int idx = ev.getActionIndex();
                if (ev.getPointerId(idx) == activePointerId) {
                    activePointerId = MotionEvent.INVALID_POINTER_ID;
                }
                return true;
            }
            case MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                activePointerId = MotionEvent.INVALID_POINTER_ID;
                invalidate();
                return true;
            }
            default -> {
                return super.onTouchEvent(ev);
            }
        }
    }

    private void appendResampled(float tx, float ty) {
        boolean added = false;
        while (pointCount < MAX_POINTS) {
            float lx = ptsX[pointCount - 1];
            float ly = ptsY[pointCount - 1];
            float dx = tx - lx;
            float dy = ty - ly;
            float d = (float) Math.hypot(dx, dy);
            if (d < resamplePx) break;

            float ratio = resamplePx / d;
            float nx = lx + dx * ratio;
            float ny = ly + dy * ratio;
            ptsX[pointCount] = nx;
            ptsY[pointCount] = ny;
            pointCount++;
            drawPath.lineTo(nx, ny);
            added = true;
        }
        if (added) {
            if (pathListener != null) {
                pathListener.onPathChanged(pointCount);
            }
            invalidate();
        }
    }

    private float clampX(float x) {
        return Math.max(0f, Math.min(getWidth(), x));
    }

    private float clampY(float y) {
        return Math.max(0f, Math.min(getHeight(), y));
    }

    private float maxPerpDist(int startIdx, int endIdx) {
        float x1 = ptsX[startIdx], y1 = ptsY[startIdx];
        float x2 = ptsX[endIdx], y2 = ptsY[endIdx];
        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = (float) Math.hypot(dx, dy);
        if (len < 0.001f) return 0f;

        float maxD = 0f;
        for (int k = startIdx + 1; k < endIdx; k++) {
            float d = Math.abs(dy * ptsX[k] - dx * ptsY[k] + x2 * y1 - y2 * x1) / len;
            if (d > maxD) maxD = d;
        }
        return maxD;
    }

    private static float dist(float x1, float y1, float x2, float y2) {
        return (float) Math.hypot(x2 - x1, y2 - y1);
    }

    private static float wrap180(float deg) {
        float a = deg % 360f;
        if (a > 180f) a -= 360f;
        if (a < -180f) a += 360f;
        return a;
    }
}
