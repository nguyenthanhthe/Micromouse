package com.micromouse.hub;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/**
 * Single-View, zero-allocation Analog Virtual Joystick for Galaxy A03s thumb control.
 * Implements pointerId tracking, deadzone (0.08), steer-expo (1.6), tank mixing,
 * and strict dead-man zeroing on ACTION_UP / ACTION_CANCEL / focus loss.
 */
public final class JoystickView extends View {
    public interface Listener {
        void onDrive(int leftPct, int rightPct);
    }

    private static final float DEADZONE = 0.08f;
    private static final float STEER_EXPO = 1.6f;

    private final Paint pOuterFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pOuterStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pRing = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pCross = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pVector = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pKnobFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pKnobStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint pText = new Paint(Paint.ANTI_ALIAS_FLAG);

    private Listener listener;
    private int speedCapPct = 40;
    private boolean turbo = false;
    private boolean estop = false;

    private int activePointerId = MotionEvent.INVALID_POINTER_ID;
    private float normX = 0f; // -1..+1 (right positive)
    private float normY = 0f; // -1..+1 (forward positive)
    private int lastL = 0, lastR = 0;

    private float cx, cy, baseRadius, knobRadius;

    public JoystickView(Context ctx) {
        super(ctx);
        float d = ctx.getResources().getDisplayMetrics().density;

        pOuterFill.setStyle(Paint.Style.FILL);
        pOuterFill.setColor(UiKit.C_SURFACE);

        pOuterStroke.setStyle(Paint.Style.STROKE);
        pOuterStroke.setStrokeWidth(1.5f * d);
        pOuterStroke.setColor(UiKit.C_HAIRLINE);

        pRing.setStyle(Paint.Style.STROKE);
        pRing.setStrokeWidth(1f * d);
        pRing.setColor(0xFF1D2024);

        pCross.setStyle(Paint.Style.STROKE);
        pCross.setStrokeWidth(1f * d);
        pCross.setColor(0xFF23272C);

        pVector.setStyle(Paint.Style.STROKE);
        pVector.setStrokeWidth(2.5f * d);
        pVector.setStrokeCap(Paint.Cap.ROUND);
        pVector.setColor(UiKit.C_BLUE);

        pKnobFill.setStyle(Paint.Style.FILL);
        pKnobFill.setColor(0xFF1A222B);

        pKnobStroke.setStyle(Paint.Style.STROKE);
        pKnobStroke.setStrokeWidth(2f * d);
        pKnobStroke.setColor(UiKit.C_BLUE);

        pText.setColor(UiKit.C_ASH);
        pText.setTextSize(11f * d);
        pText.setTextAlign(Paint.Align.CENTER);
    }

    public void setListener(Listener l) { this.listener = l; }

    public void setSpeedCapPct(int cap) {
        this.speedCapPct = Math.max(15, Math.min(100, cap));
        recomputeAndEmit();
    }

    public void setTurbo(boolean turbo) {
        if (this.turbo != turbo) {
            this.turbo = turbo;
            recomputeAndEmit();
            invalidate();
        }
    }

    public void setEstop(boolean estop) {
        if (this.estop != estop) {
            this.estop = estop;
            if (estop) releaseStick();
            invalidate();
        }
    }

    public void releaseStick() {
        activePointerId = MotionEvent.INVALID_POINTER_ID;
        normX = 0f;
        normY = 0f;
        lastL = 0;
        lastR = 0;
        if (listener != null) listener.onDrive(0, 0);
        invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        cx = w * 0.5f;
        cy = h * 0.5f;
        float minDim = Math.min(w, h);
        knobRadius = minDim * 0.17f;
        baseRadius = minDim * 0.48f - knobRadius * 0.5f;
    }

    @Override
    protected void onDraw(Canvas c) {
        float outerR = baseRadius + knobRadius * 0.45f;
        c.drawCircle(cx, cy, outerR, pOuterFill);
        c.drawCircle(cx, cy, outerR, pOuterStroke);
        c.drawCircle(cx, cy, outerR * 0.55f, pRing);

        // Crosshair
        c.drawLine(cx - outerR + 10, cy, cx + outerR - 10, cy, pCross);
        c.drawLine(cx, cy - outerR + 10, cx, cy + outerR - 10, pCross);

        // Direction markers
        c.drawText("TIẾN", cx, cy - outerR + pText.getTextSize() + 8, pText);
        c.drawText("LÙI", cx, cy + outerR - 10, pText);

        float kx = cx + normX * baseRadius;
        float ky = cy - normY * baseRadius;

        int accent = estop ? UiKit.C_RED : (turbo ? UiKit.C_YELLOW : UiKit.C_BLUE);
        pVector.setColor(accent);
        pKnobStroke.setColor(activePointerId != MotionEvent.INVALID_POINTER_ID ? accent : UiKit.C_HAIRLINE);
        pKnobFill.setColor(activePointerId != MotionEvent.INVALID_POINTER_ID ? 0xFF1B242E : UiKit.C_ELEV);

        if (normX != 0f || normY != 0f) {
            c.drawLine(cx, cy, kx, ky, pVector);
        }
        c.drawCircle(kx, ky, knobRadius, pKnobFill);
        c.drawCircle(kx, ky, knobRadius, pKnobStroke);
        c.drawCircle(kx, ky, knobRadius * 0.22f, pVector);
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        if (estop) {
            releaseStick();
            return true;
        }
        int action = ev.getActionMasked();
        switch (action) {
            case MotionEvent.ACTION_DOWN -> {
                getParent().requestDisallowInterceptTouchEvent(true);
                activePointerId = ev.getPointerId(0);
                updateFromPoint(ev.getX(0), ev.getY(0));
                return true;
            }
            case MotionEvent.ACTION_MOVE -> {
                if (activePointerId == MotionEvent.INVALID_POINTER_ID) return false;
                int idx = ev.findPointerIndex(activePointerId);
                if (idx >= 0) {
                    updateFromPoint(ev.getX(idx), ev.getY(idx));
                }
                return true;
            }
            case MotionEvent.ACTION_POINTER_UP -> {
                int idx = ev.getActionIndex();
                if (ev.getPointerId(idx) == activePointerId) {
                    releaseStick();
                }
                return true;
            }
            case MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                releaseStick();
                return true;
            }
            default -> {
                return super.onTouchEvent(ev);
            }
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasWindowFocus) {
        super.onWindowFocusChanged(hasWindowFocus);
        if (!hasWindowFocus) releaseStick();
    }

    private void updateFromPoint(float x, float y) {
        float dx = (x - cx) / Math.max(1f, baseRadius);
        float dy = (cy - y) / Math.max(1f, baseRadius); // up = forward (+1)
        float mag = (float) Math.hypot(dx, dy);
        if (mag > 1f) {
            dx /= mag;
            dy /= mag;
        }
        normX = Math.abs(dx) < DEADZONE ? 0f : dx;
        normY = Math.abs(dy) < DEADZONE ? 0f : dy;
        recomputeAndEmit();
        invalidate();
    }

    private void recomputeAndEmit() {
        if (estop || (normX == 0f && normY == 0f)) {
            if (lastL != 0 || lastR != 0) {
                lastL = 0;
                lastR = 0;
                if (listener != null) listener.onDrive(0, 0);
            }
            return;
        }
        // Apply steer expo for smooth center control
        float steer = (float) (Math.signum(normX) * Math.pow(Math.abs(normX), STEER_EXPO));
        float throttle = normY;
        float cap = turbo ? Math.min(100f, speedCapPct * 1.6f) : speedCapPct;

        float l = (throttle + steer * 0.85f) * cap;
        float r = (throttle - steer * 0.85f) * cap;
        float maxAbs = Math.max(Math.abs(l), Math.abs(r));
        if (maxAbs > 100f) {
            l = l * 100f / maxAbs;
            r = r * 100f / maxAbs;
        }
        lastL = Math.round(l);
        lastR = Math.round(r);
        if (listener != null) listener.onDrive(lastL, lastR);
    }
}
