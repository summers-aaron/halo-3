package io.github.summers_aaron.halo3;

import android.app.Activity;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.StateListDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Objects;

// The Android rows of the launcher's Settings dialog, after Language: the console region (GameLocale), the
// controller rumble strength (ControllerRumble) and the Vulkan driver (GpuDrivers). Region and rumble are saved with
// the dialog's Save; the driver has its own picker, which applies at once. addNote() puts a driver that failed at
// the last launch on the launcher's Settings card.
final class DeviceSettings {
    private static final int CYAN = 0xff9ddcef, TEXT = 0xffedf4f8, MUTED = 0xffb2c2cf, GOLD = 0xffefc477, LINE = 0xff405462;

    private final Activity activity;
    private final List<String> regions = GameLocale.regionCodes();
    private final Spinner region;
    private final SeekBar rumble;
    private final TextView driver, driverNote;

    DeviceSettings(Activity activity, LinearLayout form) {
        this.activity = activity;

        List<String> labels = new ArrayList<>();
        for (String code : regions) labels.add(GameLocale.regionLabel(code));
        TextView regionLabel = heading(form, "Region");
        region = new Spinner(activity);
        region.setId(View.generateViewId());
        regionLabel.setLabelFor(region.getId());
        ArrayAdapter<String> adapter = new ArrayAdapter<>(activity, android.R.layout.simple_spinner_item, labels);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        region.setAdapter(adapter);
        region.setSelection(Math.max(0, regions.indexOf(GameLocale.region(activity))));
        region.setMinimumHeight(dp(48));
        form.addView(region);

        LinearLayout title = new LinearLayout(activity);
        title.setGravity(Gravity.CENTER_VERTICAL);
        form.addView(title, new LinearLayout.LayoutParams(-1, -2));
        TextView rumbleLabel = heading(title, "Controller rumble");
        rumbleLabel.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        TextView value = heading(title, "");
        rumble = new SeekBar(activity);
        rumble.setId(View.generateViewId());
        rumbleLabel.setLabelFor(rumble.getId());
        rumble.setMax(ControllerRumble.MAX_STRENGTH / ControllerRumble.STEP);
        rumble.setProgress(ControllerRumble.strength(activity) / ControllerRumble.STEP);
        rumble.setMinimumHeight(dp(48));
        value.setText(ControllerRumble.label(rumble.getProgress() * ControllerRumble.STEP));
        Handler main = new Handler(Looper.getMainLooper());
        Runnable preview = () -> ControllerRumble.preview(rumble.getProgress() * ControllerRumble.STEP);
        rumble.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar bar, int progress, boolean fromUser) {
                value.setText(ControllerRumble.label(progress * ControllerRumble.STEP));
                // Touch drags and D-pad steps alike: pulse once the slider settles.
                if (!fromUser) return;
                main.removeCallbacks(preview);
                main.postDelayed(preview, 150);
            }
            @Override public void onStartTrackingTouch(SeekBar bar) {}
            @Override public void onStopTrackingTouch(SeekBar bar) {}
        });
        form.addView(rumble, new LinearLayout.LayoutParams(-1, -2));
        hint(form, "Scales the game's rumble; the controller pulses as you move it. Off disables rumble.");

        heading(form, "GPU driver");
        driver = text(form, 16, TEXT);
        driverNote = text(form, 13, MUTED);
        button(form, "Change GPU driver", () -> GpuDrivers.openMenu(activity, this::showDriver));
        showDriver();
        // The driver importer is an activity of its own: catch up when the dialog is back in front.
        form.getViewTreeObserver().addOnWindowFocusChangeListener(focused -> { if (focused) showDriver(); });
    }

    void save() throws IOException {
        String code = regions.get(region.getSelectedItemPosition());
        if (!Objects.equals(code, GameLocale.region(activity))) GameLocale.setRegion(activity, code);
        int percent = rumble.getProgress() * ControllerRumble.STEP;
        if (percent != ControllerRumble.strength(activity)) ControllerRumble.setStrength(activity, percent);
    }

    private void showDriver() {
        driver.setText(GpuDrivers.summary(activity));
        GpuDrivers.LastLaunch last = GpuDrivers.lastLaunch(activity);
        driverNote.setVisibility(last == null ? View.GONE : View.VISIBLE);
        if (last == null) return;
        driverNote.setText(last.text);
        driverNote.setTextColor(last.fallback ? GOLD : MUTED);
    }

    // The launcher's Settings card: say so when the selected driver failed to load at the last launch.
    static void addNote(Activity activity, LinearLayout card) {
        GpuDrivers.LastLaunch last = GpuDrivers.lastLaunch(activity);
        if (last == null || !last.fallback) return;
        TextView note = new TextView(activity);
        note.setText(last.text);
        note.setTextColor(GOLD);
        note.setTextSize(14);
        note.setPadding(0, Math.round(6 * activity.getResources().getDisplayMetrics().density), 0, 0);
        card.addView(note);
    }

    // ---- views, in the launcher's Settings style ----------------------------------------------------------

    private int dp(float n) { return Math.round(n * activity.getResources().getDisplayMetrics().density); }

    private TextView text(LinearLayout parent, int size, int color) {
        TextView text = new TextView(activity);
        text.setTextSize(size);
        text.setTextColor(color);
        parent.addView(text);
        return text;
    }

    private TextView heading(LinearLayout parent, String title) {
        TextView text = text(parent, 14, CYAN);
        text.setText(title);
        text.setPadding(0, dp(12), 0, 0);
        return text;
    }

    private void hint(LinearLayout parent, String value) {
        text(parent, 14, MUTED).setText(value);
    }

    private void button(LinearLayout parent, String title, Runnable click) {
        Button b = new Button(activity);
        b.setText(title);
        b.setAllCaps(false);
        b.setTextSize(16);
        b.setTextColor(TEXT);
        b.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        b.setMinHeight(dp(50));
        b.setPadding(dp(12), dp(8), dp(12), dp(8));
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[]{android.R.attr.state_focused}, shape(CYAN));
        states.addState(new int[0], shape(LINE));
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x447bcadd), states, null));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = dp(8);
        parent.addView(b, lp);
        b.setOnClickListener(v -> click.run());
    }

    private GradientDrawable shape(int stroke) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(0xff273946);
        d.setCornerRadius(dp(9));
        d.setStroke(dp(1), stroke);
        return d;
    }
}
