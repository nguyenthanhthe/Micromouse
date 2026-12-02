package com.micromouse.hub;

import android.content.ClipData;
import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.SystemClock;
import android.text.TextUtils;
import android.view.DragEvent;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewParent;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * Modular vertical drag-and-drop container for the v3.0 Raycast Cockpit.
 *
 * <p>When edit mode is OFF (normal driving), drag chrome is {@link View#GONE} with zero extra
 * padding or layout overhead, and touch events pass straight through to module contents.
 * When edit mode is ON, each module displays a Raycast drag bar ({@code ⋮⋮ <TITLE> [▲] [▼]})
 * with a dashed {@link UiKit#C_BLUE} border, supporting both touch-drag / long-press drag
 * ({@link View#startDragAndDrop}) and precision {@code ▲}/{@code ▼} tap reordering.</p>
 */
public final class DraggableContainer extends LinearLayout {

    public interface OnOrderChangedListener {
        void onOrderChanged(String[] orderedIds);
    }

    private static final long LONG_PRESS_DRAG_MS = 300L;
    private static final long SWAP_COOLDOWN_MS = 160L;

    private static final class ModuleSlot {
        final String id;
        final String title;
        final View content;
        final float weight;
        final LinearLayout wrapper;
        final LinearLayout headerBar;
        final TextView dragHandle;
        final TextView btnUp;
        final TextView btnDown;

        ModuleSlot(String id, String title, View content, float weight,
                   LinearLayout wrapper, LinearLayout headerBar,
                   TextView dragHandle, TextView btnUp, TextView btnDown) {
            this.id = id;
            this.title = title;
            this.content = content;
            this.weight = weight;
            this.wrapper = wrapper;
            this.headerBar = headerBar;
            this.dragHandle = dragHandle;
            this.btnUp = btnUp;
            this.btnDown = btnDown;
        }
    }

    private final List<ModuleSlot> defaultOrder = new ArrayList<>();
    private final Map<String, ModuleSlot> byId = new LinkedHashMap<>();
    private final Map<View, ModuleSlot> byWrapper = new HashMap<>();

    private boolean editMode = false;
    private int moduleGapPx;
    private final float dragSlopPx;
    private OnOrderChangedListener orderChangedListener;

    private ModuleSlot draggingSlot = null;
    private long lastSwapUptimeMs = 0L;

    public DraggableContainer(Context ctx) {
        super(ctx);
        setOrientation(VERTICAL);
        setClipChildren(false);
        setClipToPadding(false);
        this.moduleGapPx = UiKit.dp(ctx, 7);
        this.dragSlopPx = UiKit.dp(ctx, 6);

        // Safety-net drag listener on container itself to ensure cleanup if drop ends outside children.
        setOnDragListener((v, event) -> {
            if (event.getAction() == DragEvent.ACTION_DRAG_STARTED) {
                return isOwnedSlot(event.getLocalState());
            }
            if (event.getAction() == DragEvent.ACTION_DRAG_ENDED) {
                finishDragVisuals();
                return true;
            }
            return true;
        });
    }

    /** Sets vertical spacing between modules in dp (default 7dp). */
    public void setModuleGapDp(float gapDp) {
        this.moduleGapPx = UiKit.dp(getContext(), Math.max(0f, gapDp));
        updateModuleSpacing();
    }

    /** Registers a callback invoked whenever the user reorders or resets modules. */
    public void setOnOrderChangedListener(OnOrderChangedListener listener) {
        this.orderChangedListener = listener;
    }

    /** Returns whether Edit Layout mode is currently active. */
    public boolean isEditMode() {
        return editMode;
    }

    /**
     * Registers and appends a tagged cockpit module to this container.
     *
     * @param id      unique persistence key (e.g. {@code "mode_bar"}, {@code "joystick_deck"})
     * @param title   human-readable title shown in the Edit Mode drag header
     * @param content module view to host
     * @param weight  {@code > 0} for flexible weighted height ({@code 0dp} + weight),
     *                {@code <= 0} for {@link LayoutParams#WRAP_CONTENT}
     */
    public void addModule(String id, String title, View content, float weight) {
        if (id == null || id.trim().isEmpty() || content == null) {
            return;
        }
        String cleanId = id.trim();
        String cleanTitle = (title == null || title.trim().isEmpty()) ? cleanId : title.trim();

        // Replace cleanly if re-registered with the same ID.
        ModuleSlot existing = byId.remove(cleanId);
        if (existing != null) {
            defaultOrder.remove(existing);
            byWrapper.remove(existing.wrapper);
            removeView(existing.wrapper);
        }

        if (content.getParent() instanceof ViewGroup) {
            ((ViewGroup) content.getParent()).removeView(content);
        }

        Context ctx = getContext();

        LinearLayout wrapper = new LinearLayout(ctx);
        wrapper.setOrientation(VERTICAL);
        wrapper.setClipChildren(false);
        wrapper.setClipToPadding(false);

        // Sleek Raycast drag bar: [⋮⋮  TITLE          ] [▲] [▼]
        LinearLayout headerBar = new LinearLayout(ctx);
        headerBar.setOrientation(HORIZONTAL);
        headerBar.setGravity(Gravity.CENTER_VERTICAL);
        headerBar.setBackground(UiKit.box(ctx, UiKit.C_BLUE_SOFT, Color.TRANSPARENT, 6));
        headerBar.setPadding(UiKit.dp(ctx, 8), UiKit.dp(ctx, 4), UiKit.dp(ctx, 5), UiKit.dp(ctx, 4));
        headerBar.setVisibility(editMode ? VISIBLE : GONE);

        TextView dragHandle = UiKit.label(ctx, "⋮⋮  " + cleanTitle, 11, UiKit.C_BLUE, true, true);
        dragHandle.setSingleLine(true);
        dragHandle.setEllipsize(TextUtils.TruncateAt.END);
        dragHandle.setGravity(Gravity.CENTER_VERTICAL);
        dragHandle.setPadding(0, UiKit.dp(ctx, 2), UiKit.dp(ctx, 6), UiKit.dp(ctx, 2));
        headerBar.addView(dragHandle, new LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f));

        TextView btnUp = makeOrderButton(ctx, "▲");
        headerBar.addView(btnUp, new LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT));

        TextView btnDown = makeOrderButton(ctx, "▼");
        LayoutParams downLp = new LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT);
        downLp.leftMargin = UiKit.dp(ctx, 4);
        headerBar.addView(btnDown, downLp);

        LayoutParams headerLp = new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
        headerLp.bottomMargin = UiKit.dp(ctx, 4);
        wrapper.addView(headerBar, headerLp);

        LayoutParams contentLp = (weight > 0f)
                ? new LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f)
                : new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
        wrapper.addView(content, contentLp);

        ModuleSlot slot = new ModuleSlot(
                cleanId, cleanTitle, content, weight,
                wrapper, headerBar, dragHandle, btnUp, btnDown);

        btnUp.setOnClickListener(v -> moveModuleBy(slot, -1));
        btnDown.setOnClickListener(v -> moveModuleBy(slot, 1));
        attachDragHandlers(slot);

        defaultOrder.add(slot);
        byId.put(cleanId, slot);
        byWrapper.put(wrapper, slot);

        addView(wrapper, createWrapperLayoutParams(weight));
        applyEditVisuals(slot, false);
        updateModuleSpacing();
        updateButtonStates();
    }

    /**
     * Toggles Edit Layout mode.
     * When OFF, drag headers are {@link View#GONE} and zero extra vertical space is consumed.
     * When ON, each module shows its drag bar, dashed {@link UiKit#C_BLUE} border, and subtle elevation.
     */
    public void setEditMode(boolean enabled) {
        if (this.editMode == enabled) {
            return;
        }
        this.editMode = enabled;
        if (!enabled) {
            finishDragVisuals();
        }
        int count = getChildCount();
        for (int i = 0; i < count; i++) {
            ModuleSlot slot = byWrapper.get(getChildAt(i));
            if (slot != null) {
                applyEditVisuals(slot, enabled);
            }
        }
        updateButtonStates();
    }

    /** Returns the current top-to-bottom module IDs. */
    public String[] getOrderedIds() {
        int count = getChildCount();
        List<String> ids = new ArrayList<>(count);
        for (int i = 0; i < count; i++) {
            ModuleSlot slot = byWrapper.get(getChildAt(i));
            if (slot != null) {
                ids.add(slot.id);
            }
        }
        return ids.toArray(new String[0]);
    }

    /** Serializes current module order as CSV, e.g. {@code "mode_bar,control_deck,joystick_deck"}. */
    public String serializeOrder() {
        String[] ids = getOrderedIds();
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < ids.length; i++) {
            if (i > 0) sb.append(',');
            sb.append(ids[i]);
        }
        return sb.toString();
    }

    /**
     * Reorders registered modules according to a CSV list of IDs.
     * Unknown IDs are ignored; any registered modules omitted from {@code csv} are preserved
     * at the end in their existing order. Does not fire {@link OnOrderChangedListener}.
     */
    public void applyOrder(String csv) {
        if (csv == null || csv.trim().isEmpty() || byId.isEmpty()) {
            return;
        }
        String[] parts = csv.split(",");
        Set<String> resolved = new LinkedHashSet<>();
        for (String raw : parts) {
            String key = raw.trim();
            if (!key.isEmpty() && byId.containsKey(key)) {
                resolved.add(key);
            }
        }
        if (resolved.isEmpty()) {
            return;
        }
        // Append any registered modules missing from saved CSV so none are dropped.
        for (String currentId : getOrderedIds()) {
            resolved.add(currentId);
        }
        reorderByIdList(new ArrayList<>(resolved), false);
    }

    /** Restores the initial registration order and notifies {@link OnOrderChangedListener} if changed. */
    public void resetDefaultOrder() {
        if (defaultOrder.isEmpty()) {
            return;
        }
        List<String> ids = new ArrayList<>(defaultOrder.size());
        for (ModuleSlot slot : defaultOrder) {
            ids.add(slot.id);
        }
        reorderByIdList(ids, true);
    }

    /** Programmatically moves a module by ID to {@code targetIndex} (clamped to valid bounds). */
    public void moveModule(String id, int targetIndex) {
        if (id == null) return;
        ModuleSlot slot = byId.get(id.trim());
        if (slot == null) return;
        int fromIdx = indexOfChild(slot.wrapper);
        int count = getChildCount();
        if (fromIdx < 0 || count <= 1) return;
        int clamped = Math.max(0, Math.min(targetIndex, count - 1));
        if (fromIdx == clamped) return;
        moveChildToIndex(slot, clamped, true);
    }

    // ---- Internal Drag & Reorder Mechanics ----

    private TextView makeOrderButton(Context ctx, String symbol) {
        TextView btn = UiKit.pillButton(ctx, symbol, UiKit.C_SURFACE, UiKit.C_BLUE, UiKit.C_BLUE, 11);
        btn.setPadding(UiKit.dp(ctx, 10), UiKit.dp(ctx, 4), UiKit.dp(ctx, 10), UiKit.dp(ctx, 4));
        btn.setMinWidth(UiKit.dp(ctx, 32));
        return btn;
    }

    private void attachDragHandlers(ModuleSlot slot) {
        // Immediate touch-drag OR long-press drag on the drag handle (supports fingers + adb swipe).
        slot.dragHandle.setOnTouchListener(new OnTouchListener() {
            private float downX;
            private float downY;
            private boolean dragTriggered;
            private final Runnable longPressTask = () -> {
                if (!dragTriggered && editMode) {
                    dragTriggered = true;
                    startModuleDrag(slot);
                }
            };

            @Override
            public boolean onTouch(View v, MotionEvent event) {
                if (!editMode) {
                    return false;
                }
                switch (event.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        downX = event.getX();
                        downY = event.getY();
                        dragTriggered = false;
                        disallowParentIntercept(v, true);
                        v.postDelayed(longPressTask, LONG_PRESS_DRAG_MS);
                        return true;

                    case MotionEvent.ACTION_MOVE:
                        if (!dragTriggered) {
                            float dx = event.getX() - downX;
                            float dy = event.getY() - downY;
                            if (Math.hypot(dx, dy) >= dragSlopPx) {
                                v.removeCallbacks(longPressTask);
                                dragTriggered = true;
                                startModuleDrag(slot);
                            }
                        }
                        return true;

                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        v.removeCallbacks(longPressTask);
                        disallowParentIntercept(v, false);
                        return true;

                    default:
                        return false;
                }
            }
        });

        // Drop / hover reorder target on every module wrapper.
        slot.wrapper.setOnDragListener((v, event) -> {
            if (!isOwnedSlot(event.getLocalState())) {
                return false;
            }
            ModuleSlot src = (ModuleSlot) event.getLocalState();
            switch (event.getAction()) {
                case DragEvent.ACTION_DRAG_STARTED:
                    return true;

                case DragEvent.ACTION_DRAG_ENTERED:
                    if (src != slot) {
                        slot.wrapper.setBackground(editFrameDrawable(true));
                        trySwapDuringDrag(src, slot, false);
                    }
                    return true;

                case DragEvent.ACTION_DRAG_LOCATION:
                    if (src != slot) {
                        trySwapDuringDrag(src, slot, false);
                    }
                    return true;

                case DragEvent.ACTION_DRAG_EXITED:
                    if (editMode) {
                        slot.wrapper.setBackground(editFrameDrawable(false));
                    }
                    return true;

                case DragEvent.ACTION_DROP:
                    if (src != slot) {
                        trySwapDuringDrag(src, slot, true);
                    }
                    if (editMode) {
                        slot.wrapper.setBackground(editFrameDrawable(false));
                    }
                    return true;

                case DragEvent.ACTION_DRAG_ENDED:
                    finishDragVisuals();
                    return true;

                default:
                    return true;
            }
        });
    }

    private void startModuleDrag(ModuleSlot slot) {
        if (!editMode || draggingSlot != null) {
            return;
        }
        draggingSlot = slot;
        lastSwapUptimeMs = 0L;
        slot.wrapper.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);

        ClipData clip = ClipData.newPlainText("micromouse_module", slot.id);
        View.DragShadowBuilder shadow = new View.DragShadowBuilder(slot.wrapper);
        boolean started = slot.wrapper.startDragAndDrop(clip, shadow, slot, 0);
        if (started) {
            slot.wrapper.setAlpha(0.35f);
            slot.wrapper.animate().scaleX(0.97f).scaleY(0.97f).setDuration(120L).start();
        } else {
            draggingSlot = null;
        }
    }

    private void trySwapDuringDrag(ModuleSlot src, ModuleSlot target, boolean force) {
        long now = SystemClock.uptimeMillis();
        if (!force && (now - lastSwapUptimeMs) < SWAP_COOLDOWN_MS) {
            return;
        }
        int fromIdx = indexOfChild(src.wrapper);
        int toIdx = indexOfChild(target.wrapper);
        if (fromIdx < 0 || toIdx < 0 || fromIdx == toIdx) {
            return;
        }
        lastSwapUptimeMs = now;
        moveChildToIndex(src, toIdx, true);
    }

    private void finishDragVisuals() {
        if (draggingSlot != null) {
            ModuleSlot slot = draggingSlot;
            draggingSlot = null;
            slot.wrapper.setAlpha(1f);
            slot.wrapper.animate().scaleX(1f).scaleY(1f).setDuration(120L).start();
        }
        int count = getChildCount();
        for (int i = 0; i < count; i++) {
            ModuleSlot s = byWrapper.get(getChildAt(i));
            if (s != null) {
                s.wrapper.setAlpha(1f);
                if (editMode) {
                    s.wrapper.setBackground(editFrameDrawable(false));
                }
            }
        }
        updateModuleSpacing();
        updateButtonStates();
    }

    private void moveModuleBy(ModuleSlot slot, int delta) {
        int fromIdx = indexOfChild(slot.wrapper);
        int toIdx = fromIdx + delta;
        if (fromIdx < 0 || toIdx < 0 || toIdx >= getChildCount()) {
            return;
        }
        moveChildToIndex(slot, toIdx, true);
        slot.wrapper.setScaleX(0.985f);
        slot.wrapper.setScaleY(0.985f);
        slot.wrapper.animate().scaleX(1f).scaleY(1f).setDuration(120L).start();
    }

    private void moveChildToIndex(ModuleSlot slot, int toIdx, boolean notify) {
        removeView(slot.wrapper);
        addView(slot.wrapper, toIdx, createWrapperLayoutParams(slot.weight));
        updateModuleSpacing();
        updateButtonStates();
        slot.wrapper.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        if (notify) {
            notifyOrderChanged();
        }
    }

    private void reorderByIdList(List<String> targetIds, boolean notify) {
        String before = serializeOrder();
        for (int i = 0; i < targetIds.size(); i++) {
            ModuleSlot slot = byId.get(targetIds.get(i));
            if (slot != null && indexOfChild(slot.wrapper) != i) {
                removeView(slot.wrapper);
                addView(slot.wrapper, i, createWrapperLayoutParams(slot.weight));
            }
        }
        updateModuleSpacing();
        updateButtonStates();
        if (notify && !before.equals(serializeOrder())) {
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            notifyOrderChanged();
        }
    }

    private void notifyOrderChanged() {
        if (orderChangedListener != null) {
            orderChangedListener.onOrderChanged(getOrderedIds());
        }
    }

    private boolean isOwnedSlot(Object localState) {
        if (!(localState instanceof ModuleSlot)) {
            return false;
        }
        ModuleSlot slot = (ModuleSlot) localState;
        return byId.get(slot.id) == slot;
    }

    private LayoutParams createWrapperLayoutParams(float weight) {
        return (weight > 0f)
                ? new LayoutParams(LayoutParams.MATCH_PARENT, 0, weight)
                : new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT);
    }

    private void applyEditVisuals(ModuleSlot slot, boolean animateEnter) {
        Context ctx = getContext();
        if (editMode) {
            slot.headerBar.setVisibility(VISIBLE);
            slot.wrapper.setBackground(editFrameDrawable(false));
            int p = UiKit.dp(ctx, 4);
            slot.wrapper.setPadding(p, p, p, p);
            slot.wrapper.setElevation(UiKit.dp(ctx, 4));
            if (animateEnter) {
                slot.wrapper.setScaleX(0.985f);
                slot.wrapper.setScaleY(0.985f);
                slot.wrapper.animate().scaleX(1f).scaleY(1f).setDuration(150L).start();
            }
        } else {
            slot.headerBar.setVisibility(GONE);
            slot.wrapper.setBackground(null);
            slot.wrapper.setPadding(0, 0, 0, 0);
            slot.wrapper.setElevation(0f);
            slot.wrapper.setAlpha(1f);
            slot.wrapper.setScaleX(1f);
            slot.wrapper.setScaleY(1f);
        }
    }

    private GradientDrawable editFrameDrawable(boolean activeTarget) {
        Context ctx = getContext();
        GradientDrawable d = new GradientDrawable();
        d.setColor(activeTarget ? 0x2257C1FF : 0x0D57C1FF);
        d.setCornerRadius(UiKit.dp(ctx, 10));
        d.setStroke(
                UiKit.dp(ctx, activeTarget ? 2f : 1.5f),
                UiKit.C_BLUE,
                UiKit.dp(ctx, 6),
                UiKit.dp(ctx, 4));
        return d;
    }

    private void updateModuleSpacing() {
        int count = getChildCount();
        for (int i = 0; i < count; i++) {
            View child = getChildAt(i);
            ViewGroup.LayoutParams raw = child.getLayoutParams();
            if (raw instanceof LayoutParams) {
                LayoutParams lp = (LayoutParams) raw;
                int desiredTop = (i == 0) ? 0 : moduleGapPx;
                if (lp.topMargin != desiredTop) {
                    lp.topMargin = desiredTop;
                    child.setLayoutParams(lp);
                }
            }
        }
    }

    private void updateButtonStates() {
        int count = getChildCount();
        for (int i = 0; i < count; i++) {
            ModuleSlot slot = byWrapper.get(getChildAt(i));
            if (slot == null) continue;
            boolean canUp = i > 0;
            boolean canDown = i < count - 1;
            slot.btnUp.setEnabled(canUp);
            slot.btnUp.setAlpha(canUp ? 1f : 0.3f);
            slot.btnDown.setEnabled(canDown);
            slot.btnDown.setAlpha(canDown ? 1f : 0.3f);
        }
    }

    private static void disallowParentIntercept(View v, boolean disallow) {
        ViewParent p = v.getParent();
        if (p != null) {
            p.requestDisallowInterceptTouchEvent(disallow);
        }
    }
}
