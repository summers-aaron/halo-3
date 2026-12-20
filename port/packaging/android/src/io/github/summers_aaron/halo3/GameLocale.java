package io.github.summers_aaron.halo3;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.system.Os;
import android.util.Log;
import android.widget.Toast;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

// Game language and region (the Xbox console language and country the game reads).
//
// Language: halo3.ini [display] language, the setting the launcher's Settings dialog also edits (port_config.c,
// XTLGetLanguage); text, subtitles and voices follow it where the disc has them. Region: the console country (XGetLocale). The port takes it from HALO3_HOST_REGION, which
// Halo3GameActivity fills from the Android locale unless already set; applyToProcess() sets it first when a
// region is chosen. The region picks Spain vs Mexico Spanish and is the country the game reports online.
final class GameLocale {
    private static final String TAG = "Halo3Locale";

    // {ini code, e_language bit in the maps, native name, English name}
    private static final String[][] LANGUAGES = {
        {"en", "0", "English", "English"},
        {"fr", "3", "Français", "French"},
        {"de", "2", "Deutsch", "German"},
        {"es", "4", "Español (España)", "Spanish, Spain"},
        {"es-mx", "5", "Español (México)", "Spanish, Mexico"},
        {"it", "6", "Italiano", "Italian"},
        {"pt", "10", "Português", "Portuguese"},
        {"ja", "1", "日本語", "Japanese"},
        {"ko", "7", "한국어", "Korean"},
        {"zh-tw", "8", "繁體中文", "Chinese, Traditional"},
        {"zh-cn", "9", "简体中文", "Chinese, Simplified"},
        {"pl", "11", "Polski", "Polish"},
    };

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

    static void setLanguage(Context c, String code) throws IOException {
        GameIni ini = ini(c);
        ini.set("display", "language", code);
        ini.save();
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

    // ---- labels -----------------------------------------------------------------------------------------

    private static String[] find(String[][] table, String code) {
        for (String[] row : table) if (row[0].equals(code)) return row;
        return null;
    }

    private static String languageName(String code) {
        String[] row = find(LANGUAGES, code);
        return row == null ? code : row[2];
    }

    private static String regionName(String code) {
        String[] row = find(REGIONS, code);
        return row == null ? code : row[2] + " (" + row[1] + ")";
    }

    // What "auto" resolves to: the Android locale's language when the game has it, else English.
    private static String autoLanguage(int available) {
        Locale loc = Locale.getDefault();
        String lang = loc.getLanguage(), country = loc.getCountry();
        String code = lang;
        if ("zh".equals(lang)) code = "TW".equals(country) || "HK".equals(country) || "MO".equals(country) ? "zh-tw" : "zh-cn";
        else if ("es".equals(lang) && country.matches("CA|CL|CO|MX|US")) code = "es-mx";
        String[] row = find(LANGUAGES, code);
        return row != null && (available & (1 << Integer.parseInt(row[1]))) != 0 ? code : "en";
    }

    private static String autoRegion() {
        String country = Locale.getDefault().getCountry();
        return find(REGIONS, country) != null ? country : "US"; // the Xbox default for unlisted countries
    }

    // ---- launcher UI ------------------------------------------------------------------------------------

    // The card line: "<language>  ·  <country> (<area>)", with what "auto" resolves to.
    static String summary(Context c, int available) {
        String lang = language(c), region = region(c);
        String langText = "auto".equals(lang) ? "Auto (" + languageName(autoLanguage(available)) + ")" : languageName(lang);
        String regionText = region == null ? "Auto (" + regionName(autoRegion()) + ")" : regionName(region);
        return langText + "  ·  " + regionText;
    }

    private static void refresh(Activity a) {
        if (a instanceof LauncherModel.Listener && !a.isFinishing() && !a.isDestroyed())
            ((LauncherModel.Listener)a).changed(false);
    }

    private static void error(Activity a, String text) {
        new AlertDialog.Builder(a).setTitle("Language & Region").setMessage(text).setPositiveButton("Close", null).show();
    }

    // available: the languages in the game files (DiscImport.scanMapLanguages bits), as Settings lists them.
    static void languageMenu(Activity a, int available) {
        String current = language(a);
        List<String> codes = new ArrayList<>();
        List<String> items = new ArrayList<>();
        codes.add("auto");
        items.add("Auto: system language\n" + languageName(autoLanguage(available)));
        for (String[] row : LANGUAGES) {
            if ((available & (1 << Integer.parseInt(row[1]))) == 0 && !row[0].equals(current)) continue;
            codes.add(row[0]);
            items.add(row[2] + (row[2].equals(row[3]) ? "" : "\n" + row[3]));
        }
        int checked = Math.max(0, codes.indexOf(current));
        new AlertDialog.Builder(a).setTitle("Game language")
                .setSingleChoiceItems(items.toArray(new String[0]), checked, (dialog, which) -> {
                    dialog.dismiss();
                    String code = codes.get(which);
                    if (code.equals(current)) return;
                    try {
                        setLanguage(a, code);
                        Toast.makeText(a, "Game language: " + ("auto".equals(code) ? "automatic" : languageName(code)) +
                                ". Applies on the next Play.", Toast.LENGTH_LONG).show();
                    } catch (IOException e) { error(a, "Could not save halo3.ini: " + e.getMessage()); }
                    refresh(a);
                })
                .setNegativeButton("Close", null).show();
    }

    static void regionMenu(Activity a) {
        String current = region(a);
        List<String> codes = new ArrayList<>();
        List<String> items = new ArrayList<>();
        codes.add(null);
        items.add("Auto: system region\n" + regionName(autoRegion()));
        for (String[] row : REGIONS) {
            codes.add(row[0]);
            items.add(row[1] + " · " + row[2]);
        }
        int checked = Math.max(0, codes.indexOf(current));
        new AlertDialog.Builder(a).setTitle("Game region")
                .setSingleChoiceItems(items.toArray(new String[0]), checked, (dialog, which) -> {
                    dialog.dismiss();
                    String code = codes.get(which);
                    if (code == null ? current == null : code.equals(current)) return;
                    try {
                        setRegion(a, code);
                        Toast.makeText(a, "Game region: " + (code == null ? "automatic" : regionName(code)) +
                                ". Applies on the next Play.", Toast.LENGTH_LONG).show();
                    } catch (IOException e) { error(a, "Could not save the region: " + e.getMessage()); }
                    refresh(a);
                })
                .setNegativeButton("Close", null).show();
    }
}
