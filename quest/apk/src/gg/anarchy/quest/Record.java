package gg.anarchy.quest;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.SystemClock;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Base64;

/** The match and its sealed record, in this app's private storage where no other app or the PC can write. */
final class Record {
    static SharedPreferences prefs(Context c) { return c.getSharedPreferences("match", Context.MODE_PRIVATE); }
    static File file(Context c) { return new File(c.getFilesDir(), "match.log"); }
    static boolean active(Context c) { return prefs(c).getBoolean("active", false); }
    static synchronized void begin(Context c, String code, String key, String host, String player) {
        file(c).delete(); prefs(c).edit().clear().putBoolean("active", true).putString("code", code).putString("key", key).putString("host", host).putString("player", player).putLong("start", System.currentTimeMillis()).putInt("adb", Phone.global(c, "adb_enabled")).putInt("wifi", Phone.global(c, "adb_wifi_enabled")).commit();
    }
    static synchronized void add(Context c, String kind, int level, String text) {
        SharedPreferences p = prefs(c); String k = p.getString("key", ""); if (k.isEmpty()) return; int n = p.getInt("n", 0); String prev = p.getString("prev", ""), l = Rules.line(Base64.getDecoder().decode(k), prev, n, System.currentTimeMillis(), SystemClock.elapsedRealtime(), SystemClock.uptimeMillis(), kind, level, text);
        try (FileOutputStream o = new FileOutputStream(file(c), true)) { o.write((l + "\n").getBytes(StandardCharsets.UTF_8)); } catch (IOException e) { return; }
        SharedPreferences.Editor e = p.edit().putInt("n", n + 1).putString("prev", l.substring(l.lastIndexOf('|') + 1)); if (level > 0) e.putInt("found", p.getInt("found", 0) + 1).putString("last", text); e.commit();
    }
    static String read(Context c) { try { return new String(Files.readAllBytes(file(c).toPath()), StandardCharsets.UTF_8); } catch (IOException e) { return ""; } }
    /** Ends the match and gives the debug connection back the way it was. */
    static synchronized void end(Context c, String why) {
        if (!active(c)) return; SharedPreferences p = prefs(c); boolean ok = (p.getInt("adb", 1) == 0 || Phone.setGlobal(c, "adb_enabled", 1)) & (p.getInt("wifi", 0) == 0 || Phone.setGlobal(c, "adb_wifi_enabled", 1)); add(c, "end", 0, why + (ok ? "" : ". USB debugging could not be turned back on")); p.edit().putBoolean("active", false).commit();
    }
}
