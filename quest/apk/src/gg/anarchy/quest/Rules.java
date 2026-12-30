package gg.anarchy.quest;

import java.nio.charset.StandardCharsets;
import java.util.*;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;

/** Every decision, on plain values: no Android types, so it is tested on a PC. */
final class Rules {
    static final String GAME = "com.AnotherAxiom.GorillaTag", ME = "gg.anarchy.quest";
    static final String GAME_CERT = "53FC84C076009020B9152F3C81ADD1EC1BE0A23E207FBCE48D124F7419F4EE98";
    static final Set<String> STORES = new HashSet<>(Arrays.asList("com.oculus.ocms", "com.oculus.store"));

    /** The league's rules. Empty means default, which is always fine. The PC part holds the same table. */
    static boolean settingAllowed(String name, String value) {
        if (value == null || value.isEmpty() || !watched(name)) return true; String n = name.startsWith("debug.oculus.") ? name.substring(13) : name;
        if (n.startsWith("foveation") || n.equals("forceChroma") || n.startsWith("guardian")) return true;
        switch (n) {
            case "refreshRate": return value.equals("60") || value.equals("72") || value.equals("90");
            case "textureWidth": case "textureHeight": return upTo(value, 3072);
            case "capture.width": return value.equals("640"); case "capture.height": return value.equals("480"); case "capture.fps": return value.equals("24"); case "capture.bitrate": return value.equals("5000000");
            case "fullRateCapture": case "experimentalEnabled": return value.equals("0") || value.equals("false");
            default: return false;
        }
    }
    static boolean upTo(String v, double max) { try { double d = Double.parseDouble(v); return d > 0 && d <= max; } catch (NumberFormatException e) { return false; } }
    static boolean watched(String n) { return n.startsWith("debug.oculus.") || n.equals("wrap." + GAME) || n.equals("debug.vulkan.layers") || n.equals("debug.gles.layers"); }

    private static final String[] MENU = { "refresh_rate", "refreshrate", "120hz", "timewarp", "time_warp", "multitask", "lying", "lay_down", "laying", "recline", "adjust_height", "height_adjust", "height_offset", "travel_mode", "travelmode", "airlink", "air_link", "remap", "swap_thumb", "swap_stick", "swap_menu", "switch_controller", "tracking_freq", "trackingfreq", "hand_tracking_freq", "experimental", "space_feature", "gpu_debug", "debug_app", "http_proxy" };
    /** A headset menu setting that matters in a match. Meta does not publish the names, so they are matched by what they are about. */
    static boolean menuSetting(String key) { String k = key.toLowerCase(Locale.ROOT); for (String w : MENU) if (k.contains(w)) return true; return false; }
    /** Setting -> value it had, for every one that is different now. */
    static Map<String, String> menuChanges(Map<String, String> was, Map<String, String> now) { Map<String, String> r = new TreeMap<>(); for (Map.Entry<String, String> e : now.entrySet()) if (!Objects.equals(was.get(e.getKey()), e.getValue())) r.put(e.getKey(), was.get(e.getKey())); for (String k : was.keySet()) if (!now.containsKey(k)) r.put(k, was.get(k)); return r; }

    /** Something plugged into the headset. Kinds are USB's own class numbers: 3 = keyboard or mouse, 8 = storage, 2 and 224 = network. */
    static int usbLevel(int kind, boolean during) { return kind == 3 || kind == 8 || kind == 2 || kind == 224 ? during ? 2 : 1 : during ? 1 : 0; }
    static String usbKind(int kind) { return kind == 3 ? "a keyboard or mouse" : kind == 8 ? "a USB stick or disk" : kind == 2 || kind == 224 ? "a network device" : kind == 1 ? "a sound device" : "a USB device"; }
    /** Apps that show a PC's picture in the headset. With one of them the game may not be running on the headset at all. */
    static boolean streaming(String p) { String n = p.toLowerCase(Locale.ROOT); return n.contains("xrstreaming") || n.contains("virtualdesktop") || n.contains("steamlink") || n.contains("alvr") || n.contains("moonlight") || n.contains("immersed"); }
    static boolean shell(String p) { return p.startsWith("com.oculus.") || p.startsWith("com.meta.") || p.startsWith("com.android.") || p.startsWith("com.facebook."); }

    static Map<String, String> parseProps(String text) {
        Map<String, String> m = new TreeMap<>();
        for (String l : text.split("\n")) { int a = l.indexOf("]: ["); l = l.trim(); if (l.startsWith("[") && a > 0 && l.endsWith("]")) { String k = l.substring(1, a), v = l.substring(Math.min(a + 4, l.length() - 1), l.length() - 1); if (watched(k)) m.put(k, v); } }
        return m;
    }
    static List<String> badSettings(Map<String, String> props) { List<String> r = new ArrayList<>(); for (Map.Entry<String, String> e : props.entrySet()) if (!settingAllowed(e.getKey(), e.getValue())) r.add(e.getKey() + " = " + e.getValue()); return r; }

    /** What changed between two lists of package -> version and signature. */
    static List<String> packageChanges(Map<String, String> was, Map<String, String> now) {
        List<String> r = new ArrayList<>();
        for (Map.Entry<String, String> e : now.entrySet()) { String o = was.get(e.getKey()); if (o == null) r.add("installed " + e.getKey()); else if (!o.equals(e.getValue())) r.add("replaced " + e.getKey()); }
        for (String k : was.keySet()) if (!now.containsKey(k)) r.add("removed " + k);
        return r;
    }

    /** One missed answer is ordinary Wi-Fi. A run of them is a stall, and only counts once the router has answered at all. */
    static final class Stalls {
        int count, misses; boolean works; long since, longest;
        /** @return milliseconds of a stall that just ended, -1 when one just began, 0 otherwise */
        long add(boolean answered, long now) {
            if (answered) { works = true; long r = 0; if (misses >= 2) { r = Math.max(1, now - since); longest = Math.max(longest, r); } misses = 0; return r; }
            if (!works) return 0; if (misses++ == 0) since = now; if (misses == 2) { count++; return -1; } return 0;
        }
    }

    /** Once can be an accident. Nobody switches Wi-Fi off again and again in the middle of a match. */
    static int wifiOffLevel(int times) { return times > 1 ? 3 : 2; }

    static String clean(String s) { return s == null ? "" : s.replace('|', '/').replace('\n', ' ').replace('\r', ' '); }
    static String hex(byte[] b) { StringBuilder s = new StringBuilder(); for (byte x : b) s.append(String.format("%02X", x)); return s.toString(); }
    static String mac(byte[] key, String text) {
        try { Mac m = Mac.getInstance("HmacSHA256"); m.init(new SecretKeySpec(key, "HmacSHA256")); return hex(m.doFinal(text.getBytes(StandardCharsets.UTF_8))); } catch (Exception e) { throw new RuntimeException(e); }
    }
    /** number|clock|since start-up|awake|kind|level|text|seal. Each seal covers the one before, so no line can be changed or taken out. */
    static String line(byte[] key, String prev, int n, long wall, long elapsed, long awake, String kind, int level, String text) {
        String s = n + "|" + wall + "|" + elapsed + "|" + awake + "|" + clean(kind) + "|" + level + "|" + clean(text); return s + "|" + mac(key, prev + "\n" + s);
    }
}
