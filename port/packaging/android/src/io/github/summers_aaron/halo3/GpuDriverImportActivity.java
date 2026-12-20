package io.github.summers_aaron.halo3;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.widget.Toast;
import java.io.IOException;
import java.io.InputStream;

// Transparent helper: picks a driver zip with the system document picker, installs and selects it.
public final class GpuDriverImportActivity extends Activity {
    private static final int PICK = 1;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null) return;
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
                .putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"application/zip", "application/x-zip-compressed",
                        "application/octet-stream"});
        try { startActivityForResult(pick, PICK); }
        catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Install or enable an Android document picker to import drivers.", Toast.LENGTH_LONG).show();
            finish();
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        Uri uri = request == PICK && result == RESULT_OK && data != null ? data.getData() : null;
        if (uri == null) { finish(); return; }
        String name = displayName(uri);
        GpuDrivers.runWithProgress(this, "Installing " + name + "…", () -> {
            try (InputStream in = getContentResolver().openInputStream(uri)) {
                if (in == null) throw new IOException("Cannot open " + name);
                GpuDrivers.Driver d = GpuDrivers.install(this, in, name);
                GpuDrivers.select(this, d);
                return GpuDrivers.shortName(d);
            }
        }, r -> {
            if (r.startsWith("!")) {
                Toast.makeText(getApplicationContext(), "Driver import failed: " + r.substring(1), Toast.LENGTH_LONG).show();
            } else {
                Toast.makeText(getApplicationContext(), r + " installed and selected. Shaders are re-optimized on the next Play.",
                        Toast.LENGTH_LONG).show();
            }
            finish();
        });
    }

    private String displayName(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getString(0);
        } catch (RuntimeException ignored) {}
        String last = uri.getLastPathSegment();
        return last == null ? "driver.zip" : last.substring(last.lastIndexOf('/') + 1);
    }
}
