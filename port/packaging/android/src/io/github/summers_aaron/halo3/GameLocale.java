package io.github.summers_aaron.halo3;

import android.content.Context;
import android.system.Os;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

// Game region (the Xbox console country the game reads, XGetLocale), beside the game language.
//
// Language: halo3.ini [display] language, the Settings dialog's Language row (port_config.c, XTLGetLanguage); text,
// subtitles and voices follow it where the disc has them. Region: the port takes it from HALO3_HOST_REGION, which
// Halo3GameActivity fills from the Android locale unless already set; applyToProcess() sets it first when a region
// is chosen (the Settings dialog's Region row). The region picks Spain vs Mexico Spanish and is the country the game
// reports online.
final class GameLocale {
    private static final String TAG = "Halo3Locale";

    // The Xbox console countries (XC_LOCALE_*), by area.
    private static final String[][] REGIONS = {
        {"AT", "Europe", "Austria"}, {"BE", "Europe", "Belgium"}, {"CZ", "Europe", "Czech Republic"},
        {"DK", "Europe", "Denmark"}, {"FI", "Europe", "Finland"}, {"FR", "Europe", "France"},
        {"DE", "Europe", "Germany"}, {"GR", "Europe", "Greece"}, {"HU", "Europe", "Hungary"},
        {"IE", "Europe", "Ireland"}, {"IT", "Europe", "Italy"}, {"NL", "Europe", "Netherlands"},
        {"NO", "Europe", "Norway"}, {"PL", "Europe", "Poland"}, {"PT", "Europe", "Portugal"},
        {"RU", "Europe", "Russia"}, {"SK", "Europe", "Slovakia"}, {"ES", "Europe", "Spain"},
        {"SE", "Europe", "Sweden"}, {"CH", "Europe", "Switzerland"}, {"GB", "Europe", "United Kingdom"},
        {"BR", "Americas", "Brazil"}, {"CA", "Americas", "Canada"}, {"CL", "Americas", "Chile"},
        {"CO", "Americas", "Colombia"}, {"MX", "Americas", "Mexico"}, {"US", "Americas", "United States"},
        {"AU", "Asia & Pacific", "Australia"}, {"CN", "Asia & Pacific", "China"}, {"HK", "Asia & Pacific", "Hong Kong"},
        {"IN", "Asia & Pacific", "India"}, {"JP", "Asia & Pacific", "Japan"}, {"KR", "Asia & Pacific", "Korea"},
        {"NZ", "Asia & Pacific", "New Zealand"}, {"SG", "Asia & Pacific", "Singapore"}, {"TW", "Asia & Pacific", "Taiwan"},
        {"ZA", "Africa", "South Africa"},
    };

    private GameLocale() {}

    private static File regionFile(Context c) { return new File(c.getFilesDir(), "game_region"); }
    private static GameIni ini(Context c) throws IOException { return new GameIni(new File(c.getFilesDir(), "halo3.ini")); }

    // ---- stored values ----------------------------------------------------------------------------------

    static String language(Context c) {
        try { return ini(c).get("display", "language", "auto").trim().toLowerCase(Locale.ROOT); }
        catch (IOException e) { return "auto"; }
    }

    // Two uppercase letters, or null for automatic (the Android locale's country).
    static String region(Context c) {
        try {
            File f = regionFile(c);
            String r = f.isFile() ? GpuDrivers.read(f).trim().toUpperCase(Locale.ROOT) : "";
            return find(REGIONS, r) != null ? r : null;
        } catch (IOException e) { return null; }
    }

    static void setRegion(Context c, String code) throws IOException {
        if (code == null) regionFile(c).delete();
        else GpuDrivers.write(regionFile(c), code);
    }

    // Called at the start of the :game activity, before Halo3GameActivity exports the Android locale.
    static void applyToProcess(Context c) {
        try {
            String region = region(c);
            if (region == null) {
                // Automatic: let Halo3GameActivity fill both from the Android locale.
                Os.unsetenv("HALO3_HOST_LANG");
                Os.unsetenv("HALO3_HOST_REGION");
                return;
            }
            // The port reads the region only next to a host language. With an explicit game language the
            // language comes from halo3.ini anyway, so the host language only matters for "auto".
            String code = language(c);
            String lang = "auto".equals(code) ? Locale.getDefault().getLanguage() : code.substring(0, Math.min(2, code.length()));
            if (lang == null || !lang.matches("[a-z]{2}")) lang = "en";
            Os.setenv("HALO3_HOST_LANG", lang, true);
            Os.setenv("HALO3_HOST_REGION", region, true);
            Log.i(TAG, "Game region " + region + ", host language " + lang + ", game language " + code);
        } catch (Throwable t) {
            Log.w(TAG, "Could not apply the game region", t);
        }
    }

    // ---- Settings row (DeviceSettings) ------------------------------------------------------------------

    private static String[] find(String[][] table, String code) {
        for (String[] row : table) if (row[0].equals(code)) return row;
        return null;
    }

    // The region choices: null (automatic) then every console country, by area.
    static List<String> regionCodes() {
        List<String> codes = new ArrayList<>();
        codes.add(null);
        for (String[] row : REGIONS) codes.add(row[0]);
        return codes;
    }

    // "Europe · France"; automatic shows what the Android locale resolves to.
    static String regionLabel(String code) {
        if (code == null) return "Auto (" + regionLabel(autoRegion()) + ")";
        String[] row = find(REGIONS, code);
        return row == null ? code : row[1] + " · " + row[2];
    }

    private static String autoRegion() {
        String country = Locale.getDefault().getCountry();
        return find(REGIONS, country) != null ? country : "US"; // the Xbox default for unlisted countries
    }
}
