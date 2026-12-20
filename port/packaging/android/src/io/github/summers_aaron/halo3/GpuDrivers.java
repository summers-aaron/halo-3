package io.github.summers_aaron.halo3;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.system.Os;
import android.util.Log;
import android.view.Gravity;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import org.json.JSONObject;

// Custom Vulkan driver support (Turnip/Mesa or Qualcomm adrenotools packages).
//
// Drivers are unpacked to <files>/gpu_drivers/<id>/ (dlopen needs app-private storage). The selection is a
// plain file so the :game and :prewarm processes read it fresh. applyToProcess() exports it to libhalo3_vulkan.so
// (vulkan_driver.cpp), the Vulkan loader the renderer opens, which loads the driver through libadrenotools.
final class GpuDrivers {
    private static final String TAG = "Halo3GPU";

    static final class Driver {
        final String id, name, version, vendor, library, description;
        final int minApi;
        final File dir;
        Driver(File dir, JSONObject meta) {
            this.dir = dir;
            id = dir.getName();
            name = meta.optString("name", id);
            String v = meta.optString("driverVersion", "");
            version = v.isEmpty() ? meta.optString("packageVersion", "") : v;
            vendor = meta.optString("vendor", "");
            library = meta.optString("libraryName", "");
            description = meta.optString("description", "");
            minApi = meta.optInt("minApi", 0);
        }
        File libraryFile() { return new File(dir, library); }
        boolean usable() { return !library.isEmpty() && libraryFile().isFile(); }
        String label() { return version.isEmpty() ? name : name + "\n" + (vendor.isEmpty() ? "" : vendor + " · ") + version; }
    }

    private GpuDrivers() {}

    static File root(Context c) { return new File(c.getFilesDir(), "gpu_drivers"); }
    private static File selectionFile(Context c) { return new File(root(c), "selected"); }
    private static File statusFile(Context c) { return new File(root(c), "status.txt"); }
    // Drop-in folder: zips copied here (adb push, file manager) are installed when the driver menu opens.
    static File inbox(Context c) {
        File external = c.getExternalFilesDir(null);
        return external == null ? null : new File(external, "gpu_drivers");
    }

    static List<Driver> installed(Context c) {
        List<Driver> drivers = new ArrayList<>();
        File[] dirs = root(c).listFiles(File::isDirectory);
        if (dirs == null) return drivers;
        Arrays.sort(dirs, (a, b) -> a.getName().compareToIgnoreCase(b.getName()));
        for (File dir : dirs) {
            if (dir.getName().startsWith(".")) continue;
            try {
                Driver d = new Driver(dir, new JSONObject(read(new File(dir, "meta.json"))));
                if (d.usable()) drivers.add(d);
            } catch (Exception ignored) {}
        }
        return drivers;
    }

    static Driver selected(Context c) {
        try {
            String id = read(selectionFile(c)).trim();
            if (id.isEmpty()) return null;
            for (Driver d : installed(c)) if (d.id.equals(id)) return d;
        } catch (IOException ignored) {}
        return null;
    }

    static void select(Context c, Driver d) throws IOException {
        write(selectionFile(c), d == null ? "" : d.id);
    }

    // Called at the start of the :game activity and :prewarm service, before libhalo3 opens Vulkan.
    static void applyToProcess(Context c) {
        try {
            File root = root(c);
            root.mkdirs();
            Os.setenv("HALO3_GPU_DRIVER_STATUS", statusFile(c).getAbsolutePath(), true);
            Driver d = selected(c);
            if (d == null) {
                for (String key : new String[]{"HALO3_GPU_DRIVER_DIR", "HALO3_GPU_DRIVER_LIB", "HALO3_GPU_DRIVER_NAME",
                        "HALO3_GPU_HOOK_DIR", "HALO3_GPU_REDIRECT_DIR"}) Os.unsetenv(key);
                Log.i(TAG, "Using the system Vulkan driver");
                return;
            }
            File redirect = new File(root, ".redirect");
            redirect.mkdirs();
            Os.setenv("HALO3_GPU_DRIVER_DIR", d.dir.getAbsolutePath() + "/", true);
            Os.setenv("HALO3_GPU_DRIVER_LIB", d.library, true);
            Os.setenv("HALO3_GPU_DRIVER_NAME", envLabel(d), true);
            Os.setenv("HALO3_GPU_HOOK_DIR", c.getApplicationInfo().nativeLibraryDir + "/", true);
            Os.setenv("HALO3_GPU_REDIRECT_DIR", redirect.getAbsolutePath() + "/", true);
            Log.i(TAG, "Selected Vulkan driver: " + d.name + " " + d.version + " (" + d.libraryFile() + ")");
        } catch (Throwable t) {
            Log.w(TAG, "Could not apply the GPU driver selection", t);
        }
    }

    // The launcher's shader-cache stamp (PipelinePrewarm.probe) hashes the identity of the file passed as the APK
    // path, and its driver probe sees only the system driver. Hand it a marker that is rewritten whenever the APK
    // or the selected driver changes, so a driver switch re-optimizes shaders.
    static String stampPath(Context c, String apk) {
        try {
            File apkFile = new File(apk);
            Driver d = selected(c);
            String identity = apk + "\n" + apkFile.length() + ":" + apkFile.lastModified() + "\n" +
                    (d == null ? "system" : d.id + "\n" + d.libraryFile().length() + ":" + d.libraryFile().lastModified());
            File marker = new File(root(c), ".stamp");
            String current = marker.isFile() ? read(marker) : null;
            if (!identity.equals(current)) write(marker, identity);
            return marker.getAbsolutePath();
        } catch (Throwable t) {
            Log.w(TAG, "Could not write the driver stamp", t);
            return apk;
        }
    }

    // ---- Settings row (DeviceSettings) -------------------------------------------------------------

    static String summary(Context c) {
        Driver d = selected(c);
        return d == null ? "System driver (Qualcomm)" : shortName(d) + (d.version.isEmpty() ? "" : " · " + d.version);
    }

    // What the last launch with the current selection actually ran (or that it fell back), from vulkan_driver.cpp.
    static final class LastLaunch {
        final String text;
        final boolean fallback;
        LastLaunch(String text, boolean fallback) { this.text = text; this.fallback = fallback; }
    }

    static LastLaunch lastLaunch(Context c) {
        Driver d = selected(c);
        String[] status = lastStatus(c);
        if (status == null || !(d == null ? "system".equals(status[0]) : status[1].startsWith(envLabel(d)))) return null;
        if ("fallback".equals(status[0])) return new LastLaunch("Last launch: " + status[1] + " — used the system driver.", true);
        if (status.length < 3 || status[2].isEmpty()) return null;
        // "<GPU> | Vulkan x.y.z | <driver name> | <driver info>": show the driver the game actually got.
        String[] parts = status[2].split(" \\| ");
        String shown = parts.length >= 3 && !parts[2].trim().isEmpty() ? parts[2].trim() + " · " + parts[1] : status[2];
        return new LastLaunch("Last launch: " + shown, false);
    }

    static String envLabel(Driver d) { return d.name + (d.version.isEmpty() ? "" : " (" + d.version + ")"); }

    static String shortName(Driver d) {
        if (d == null) return "System driver";
        String n = d.name.replaceAll("\\s*[\\(\\[].*$", "").trim();
        return n.isEmpty() ? d.name : n;
    }

    private static String[] lastStatus(Context c) {
        try {
            String[] lines = read(statusFile(c)).split("\n", -1);
            return lines.length >= 2 ? lines : null;
        } catch (IOException e) { return null; }
    }

    // changed: told when the selection changes (the launcher's own screen is refreshed too).
    private static void refresh(Activity a, Runnable changed) {
        if (a.isFinishing() || a.isDestroyed()) return;
        if (changed != null) changed.run();
        if (a instanceof LauncherModel.Listener) ((LauncherModel.Listener)a).changed(false);
    }

    static void openMenu(Activity a, Runnable changed) {
        File inbox = inbox(a);
        List<File> pending = new ArrayList<>();
        if (inbox != null) {
            inbox.mkdirs();
            File[] zips = inbox.listFiles((dir, name) -> name.toLowerCase(Locale.ROOT).endsWith(".zip"));
            if (zips != null) for (File zip : zips) if (!new File(root(a), idFor(zip.getName())).isDirectory()) pending.add(zip);
        }
        if (pending.isEmpty()) { showMenu(a, changed); return; }
        runWithProgress(a, "Installing " + pending.size() + " GPU driver" + (pending.size() == 1 ? "" : "s") + "…", () -> {
            StringBuilder errors = new StringBuilder();
            for (File zip : pending) {
                try (InputStream in = new FileInputStream(zip)) { install(a, in, zip.getName()); }
                catch (IOException e) { errors.append(zip.getName()).append(": ").append(e.getMessage()).append('\n'); }
            }
            return errors.toString();
        }, errors -> {
            if (!errors.isEmpty()) error(a, errors.trim());
            showMenu(a, changed);
        });
    }

    private static void showMenu(Activity a, Runnable changed) {
        List<Driver> drivers = installed(a);
        Driver current = selected(a);
        String[] items = new String[drivers.size() + 1];
        items[0] = "System driver (Qualcomm, default)";
        int checked = 0;
        for (int i = 0; i < drivers.size(); i++) {
            items[i + 1] = drivers.get(i).label();
            if (current != null && current.id.equals(drivers.get(i).id)) checked = i + 1;
        }
        AlertDialog.Builder builder = new AlertDialog.Builder(a).setTitle("GPU driver")
                .setSingleChoiceItems(items, checked, (dialog, which) -> {
                    dialog.dismiss();
                    Driver choice = which == 0 ? null : drivers.get(which - 1);
                    if (choice != null && choice.minApi > Build.VERSION.SDK_INT) {
                        error(a, choice.name + " needs Android API " + choice.minApi + " (this device runs " + Build.VERSION.SDK_INT + ").");
                        return;
                    }
                    try {
                        select(a, choice);
                        Toast.makeText(a, shortName(choice) +
                                " selected. Shaders are re-optimized on the next Play.", Toast.LENGTH_LONG).show();
                    } catch (IOException e) { error(a, "Could not save the selection: " + e.getMessage()); }
                    refresh(a, changed);
                })
                .setNeutralButton("Import .zip…", (d, w) -> {
                    try { a.startActivity(new Intent(a, GpuDriverImportActivity.class)); }
                    catch (ActivityNotFoundException e) { error(a, "Could not open the driver importer."); }
                })
                .setNegativeButton("Close", null);
        if (!drivers.isEmpty()) builder.setPositiveButton("Remove…", (d, w) -> removeMenu(a, drivers, changed));
        builder.show();
    }

    private static void removeMenu(Activity a, List<Driver> drivers, Runnable changed) {
        String[] items = new String[drivers.size()];
        for (int i = 0; i < items.length; i++) items[i] = drivers.get(i).label();
        new AlertDialog.Builder(a).setTitle("Remove GPU driver").setItems(items, (dialog, which) -> {
            Driver d = drivers.get(which);
            Driver current = selected(a);
            try { if (current != null && current.id.equals(d.id)) select(a, null); } catch (IOException ignored) {}
            delete(d.dir);
            File inbox = inbox(a);
            File[] zips = inbox == null ? null : inbox.listFiles();
            if (zips != null) for (File zip : zips) if (idFor(zip.getName()).equals(d.id)) zip.delete();
            Toast.makeText(a, "Removed " + d.name, Toast.LENGTH_SHORT).show();
            refresh(a, changed);
        }).setNegativeButton("Cancel", null).show();
    }

    static void error(Activity a, String text) {
        if (a.isFinishing() || a.isDestroyed()) {
            Toast.makeText(a.getApplicationContext(), text, Toast.LENGTH_LONG).show();
            return;
        }
        new AlertDialog.Builder(a).setTitle("GPU driver").setMessage(text).setPositiveButton("Close", null).show();
    }

    interface Work { String run() throws Exception; }
    interface Done { void done(String result); }

    // Runs work off the main thread behind a modal spinner, then hands its result to done on the main thread.
    static void runWithProgress(Activity a, String message, Work work, Done done) {
        int pad = Math.round(24 * a.getResources().getDisplayMetrics().density);
        LinearLayout row = new LinearLayout(a);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(pad, pad, pad, pad);
        ProgressBar spinner = new ProgressBar(a);
        spinner.setIndeterminate(true);
        row.addView(spinner);
        TextView text = new TextView(a);
        text.setText(message);
        text.setTextSize(16);
        text.setPadding(pad, 0, 0, 0);
        row.addView(text);
        AlertDialog progress = new AlertDialog.Builder(a, android.R.style.Theme_Material_Dialog_Alert)
                .setView(row).setCancelable(false).show();
        Handler main = new Handler(Looper.getMainLooper());
        new Thread(() -> {
            String result;
            try { result = work.run(); }
            catch (Exception e) { result = "!" + (e.getMessage() == null ? e.toString() : e.getMessage()); }
            final String r = result;
            main.post(() -> {
                try { progress.dismiss(); } catch (RuntimeException ignored) {}
                if (!a.isDestroyed()) done.done(r);
            });
        }, "halo3-gpu-driver-install").start();
    }

    // ---- Installation -------------------------------------------------------------------------------

    static String idFor(String fileName) {
        String base = fileName.replaceAll("(?i)(\\.adpkg)?\\.zip$", "");
        String id = base.replaceAll("[^A-Za-z0-9._-]+", "_");
        if (id.startsWith(".")) id = "_" + id.substring(1);
        return id.isEmpty() ? "driver" : id;
    }

    // Unpacks an adrenotools driver package (meta.json + library, flat zip) and returns it.
    static Driver install(Context c, InputStream source, String fileName) throws IOException {
        File root = root(c);
        root.mkdirs();
        String id = idFor(fileName);
        File staging = new File(root, ".staging-" + id);
        delete(staging);
        if (!staging.mkdirs()) throw new IOException("Cannot create " + staging);
        try {
            int files = 0;
            try (ZipInputStream zip = new ZipInputStream(source)) {
                byte[] buffer = new byte[1 << 16];
                for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
                    if (e.isDirectory()) continue;
                    String name = new File(e.getName()).getName();
                    if (name.isEmpty() || name.startsWith(".") || name.contains("..")) continue;
                    File out = new File(staging, name);
                    try (OutputStream o = new FileOutputStream(out)) {
                        for (int n; (n = zip.read(buffer)) > 0; ) o.write(buffer, 0, n);
                    }
                    files++;
                }
            }
            if (files == 0) throw new IOException("The file is not a driver zip.");
            File metaFile = new File(staging, "meta.json");
            JSONObject meta;
            try {
                if (metaFile.isFile()) meta = new JSONObject(read(metaFile));
                else {
                    // Bare driver zips: accept a single Vulkan library.
                    File[] libs = staging.listFiles((d, n) -> n.endsWith(".so") && n.contains("vulkan"));
                    if (libs == null || libs.length != 1) throw new IOException("The zip has no meta.json and no single Vulkan library.");
                    meta = new JSONObject().put("name", id).put("libraryName", libs[0].getName());
                    write(metaFile, meta.toString(2));
                }
            } catch (org.json.JSONException e) { throw new IOException("meta.json is invalid: " + e.getMessage()); }
            String library = meta.optString("libraryName", "");
            if (library.isEmpty() || !new File(staging, library).isFile())
                throw new IOException("The driver library " + (library.isEmpty() ? "" : library + " ") + "is missing from the zip.");
            File target = new File(root, id);
            delete(target);
            if (!staging.renameTo(target)) throw new IOException("Cannot install the driver files.");
            Driver d = new Driver(target, meta);
            Log.i(TAG, "Installed GPU driver " + d.name + " " + d.version + " in " + target);
            return d;
        } finally {
            delete(staging);
        }
    }

    // ---- Files --------------------------------------------------------------------------------------

    static String read(File f) throws IOException {
        try (InputStream in = new FileInputStream(f)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
            return new String(out.toByteArray(), StandardCharsets.UTF_8);
        }
    }

    static void write(File f, String text) throws IOException {
        File parent = f.getParentFile();
        if (parent != null) parent.mkdirs();
        File tmp = new File(f.getPath() + ".tmp");
        try (OutputStream out = new FileOutputStream(tmp)) { out.write(text.getBytes(StandardCharsets.UTF_8)); }
        if (!tmp.renameTo(f)) throw new IOException("Cannot write " + f);
    }

    static void delete(File f) {
        File[] children = f.listFiles();
        if (children != null) for (File child : children) delete(child);
        f.delete();
    }

}
