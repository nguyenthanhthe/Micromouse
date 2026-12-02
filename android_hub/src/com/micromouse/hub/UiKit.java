package com.micromouse.hub;

import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * Raycast Design System tokens (from getdesign.md export_tokens) & lightweight view factories.
 */
public final class UiKit {
    // Raycast GetDesign DTCG palette
    public static final int C_CANVAS = 0xFF07080A;
    public static final int C_SURFACE = 0xFF0D0D0D;
    public static final int C_ELEV = 0xFF101111;
    public static final int C_CARD = 0xFF121212;
    public static final int C_HAIRLINE = 0xFF242728;
    public static final int C_HAIRLINE_STRONG = 0x29FFFFFF;

    public static final int C_INK = 0xFFF4F4F6;
    public static final int C_BODY = 0xFFCDCDCD;
    public static final int C_MUTE = 0xFF9C9C9D;
    public static final int C_ASH = 0xFF6A6B6C;

    public static final int C_BLUE = 0xFF57C1FF;
    public static final int C_BLUE_SOFT = 0x2657C1FF;
    public static final int C_GREEN = 0xFF59D499;
    public static final int C_GREEN_SOFT = 0x2659D499;
    public static final int C_YELLOW = 0xFFFFC533;
    public static final int C_YELLOW_SOFT = 0x26FFC533;
    public static final int C_RED = 0xFFFF6161;
    public static final int C_RED_SOFT = 0x26FF6161;
    public static final int C_ESTOP_TOP = 0xFFFF5757;
    public static final int C_ESTOP_BOT = 0xFFA1131A;

    private UiKit() {}

    public static int dp(Context ctx, float dp) {
        return Math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, dp, ctx.getResources().getDisplayMetrics()));
    }

    public static GradientDrawable box(Context ctx, int bgColor, int strokeColor, float radiusDp) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(bgColor);
        d.setCornerRadius(dp(ctx, radiusDp));
        if (strokeColor != Color.TRANSPARENT) {
            d.setStroke(dp(ctx, 1), strokeColor);
        }
        return d;
    }

    public static GradientDrawable estopBg(Context ctx, boolean latched) {
        GradientDrawable d = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM,
                latched ? new int[]{0xFF34D399, 0xFF046C4E} : new int[]{C_ESTOP_TOP, C_ESTOP_BOT});
        d.setCornerRadius(dp(ctx, 6));
        d.setStroke(dp(ctx, 1), latched ? C_GREEN : C_RED);
        return d;
    }

    public static LinearLayout card(Context ctx, int padDp) {
        LinearLayout ll = new LinearLayout(ctx);
        ll.setOrientation(LinearLayout.VERTICAL);
        ll.setBackground(box(ctx, C_CARD, C_HAIRLINE, 8));
        int p = dp(ctx, padDp);
        ll.setPadding(p, p, p, p);
        return ll;
    }

    public static TextView label(Context ctx, String text, float sp, int color, boolean bold, boolean mono) {
        TextView tv = new TextView(ctx);
        tv.setText(text);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        tv.setTextColor(color);
        if (mono) {
            tv.setTypeface(Typeface.MONOSPACE, bold ? Typeface.BOLD : Typeface.NORMAL);
        } else {
            tv.setTypeface(Typeface.SANS_SERIF, bold ? Typeface.BOLD : Typeface.NORMAL);
        }
        return tv;
    }

    public static TextView pillButton(Context ctx, String text, int bg, int stroke, int textColor, float sp) {
        TextView btn = label(ctx, text, sp, textColor, true, false);
        btn.setGravity(Gravity.CENTER);
        btn.setBackground(box(ctx, bg, stroke, 6));
        int px = dp(ctx, 10);
        int py = dp(ctx, 9);
        btn.setPadding(px, py, px, py);
        btn.setClickable(true);
        btn.setFocusable(true);
        return btn;
    }

    public static View hDivider(Context ctx) {
        View v = new View(ctx);
        v.setBackgroundColor(C_HAIRLINE);
        v.setLayoutParams(new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(ctx, 1)));
        return v;
    }
}
