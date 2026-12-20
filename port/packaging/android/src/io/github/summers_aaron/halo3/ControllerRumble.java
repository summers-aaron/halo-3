package io.github.summers_aaron.halo3;

import android.content.Context;
import android.os.Build;
import android.os.CombinedVibration;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import android.view.InputDevice;
import java.io.File;
import java.io.IOException;
import java.util.Arrays;

// Controller rumble. The game's two motor speeds (XINPUT_VIBRATION: left is the heavy low-frequency motor, right the
// light high-frequency one) reach vibrate() from the native rumble worker (input_android.c), already coalesced, and
// drive the controller's own vibrators (InputDevice). Handhelds with built-in controls (AYN Thor/Odin, ...) expose
// their motor that way too. The strength, set in the launcher's Settings, scales every motor; the game's own
// Controller Rumble setting still turns rumble off.
final class ControllerRumble {
    private static final String TAG = "Halo3Rumble";
    static final int DEFAULT_STRENGTH = 100, MAX_STRENGTH = 200, STEP = 10;
    private static volatile int strength = DEFAULT_STRENGTH;

    private ControllerRumble() {}

    private static File strengthFile(Context c) { return new File(c.getFilesDir(), "rumble_strength"); }

    // Percent of the game's rumble: 0 (off) to MAX_STRENGTH.
    static int strength(Context c) {
        try {
            File f = strengthFile(c);
            return f.isFile() ? clamp(Integer.parseInt(GpuDrivers.read(f).trim())) : DEFAULT_STRENGTH;
        } catch (IOException | NumberFormatException e) { return DEFAULT_STRENGTH; }
    }

    static void setStrength(Context c, int percent) throws IOException {
        GpuDrivers.write(strengthFile(c), Integer.toString(clamp(percent)));
    }

    static String label(int percent) { return percent == 0 ? "Off" : percent + "%"; }

    private static int clamp(int percent) { return Math.max(0, Math.min(MAX_STRENGTH, percent)); }

    // Called at the start of the :game activity.
    static void applyToProcess(Context c) {
        strength = strength(c);
        Log.i(TAG, "Rumble strength " + label(strength));
    }

    // From the native rumble worker: the motor speeds (0..65535) of the controller with this input device id, to
    // keep for holdMs unless called again. Returns false to have the worker retry.
    static boolean vibrate(int device, int left, int right, int holdMs) {
        try {
            InputDevice input = InputDevice.getDevice(device);
            if (input != null) drive(input, amplitude(left, strength), amplitude(right, strength), holdMs);
            return true;
        } catch (RuntimeException e) {
            Log.w(TAG, "Rumble failed on input device " + device, e);
            return false;
        }
    }

    // A short pulse on every controller with a motor, at what a strong hit feels like with this strength.
    static void preview(int percent) {
        int level = amplitude(0xc000, percent);
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice input = InputDevice.getDevice(id);
            if (input == null || (input.getSources() & (InputDevice.SOURCE_GAMEPAD | InputDevice.SOURCE_JOYSTICK)) == 0) continue;
            try { drive(input, level, level, 250); }
            catch (RuntimeException e) { Log.w(TAG, "Rumble preview failed on " + input.getName(), e); }
        }
    }

    // A motor speed as a vibrator amplitude: 0 (off) or 1..255.
    static int amplitude(int speed, int percent) {
        if (speed <= 0 || percent <= 0) return 0;
        long level = (speed * 255L * percent + 65535L * 50) / (65535L * 100);
        return (int)Math.max(1, Math.min(255, level));
    }

    @SuppressWarnings("deprecation") // InputDevice.getVibrator before Android 12
    private static void drive(InputDevice input, int strong, int weak, int holdMs) {
        if (Build.VERSION.SDK_INT >= 31) {
            VibratorManager manager = input.getVibratorManager();
            int[] ids = manager.getVibratorIds();
            if (ids.length == 0) return;
            if (strong == 0 && weak == 0) { manager.cancel(); return; }
            CombinedVibration.ParallelCombination motors = CombinedVibration.startParallel();
            if (ids.length == 1) {
                motors.addVibrator(ids[0], VibrationEffect.createOneShot(holdMs, Math.max(strong, weak)));
            } else {
                // Android numbers a rumble pad's strong motor before its weak one.
                Arrays.sort(ids);
                if (strong > 0) motors.addVibrator(ids[0], VibrationEffect.createOneShot(holdMs, strong));
                if (weak > 0) motors.addVibrator(ids[1], VibrationEffect.createOneShot(holdMs, weak));
            }
            manager.vibrate(motors.combine());
        } else {
            Vibrator vibrator = input.getVibrator();
            if (!vibrator.hasVibrator()) return;
            int level = Math.max(strong, weak);
            if (level == 0) vibrator.cancel();
            else vibrator.vibrate(VibrationEffect.createOneShot(holdMs, level));
        }
    }
}
