package gg.anarchy.quest;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.*;

/** Looks into an app from outside the store: what it carries and what its code is about. The PC part weighs the same things (quest.cpp). */
final class Apk {
    static final Object[][] WORDS = { { "com.anotheraxiom.gorillatag", .45, "its code names Gorilla Tag's app" }, { "svc wifi", .5, "its code switches Wi-Fi off and on, as a lag switch does" }, { "debug.oculus.", .35, "its code changes hidden headset settings" }, { "process_vm_writev", .3, "its code writes into other programs' memory" }, { "/proc/%d/mem", .3, "its code opens other programs' memory" }, { "frida-", .4, "its code uses Frida" }, { "re.frida.", .4, "its code uses Frida" }, { "lspatch", .4, "its code patches other apps" }, { "lsplant", .4, "its code hooks other apps" }, { "xposedbridge", .4, "its code hooks other apps" }, { "gameguardian", .4, "its code is a memory editor" }, { "apksigner", .3, "its code signs apps again, which is needed to change a game" }, { "authsessionticket", .15, "its code handles Steam sign-in tickets" }, { "gorillalocomotion", .1, "it is built on Gorilla Tag's movement, as many fan games are" } };
    private static final String[] TOOLS = { "frida", "dobby", "substrate", "lsplant", "lspatch", "xposed", "beatsaber-hook", "modloader", "scotland2", "libsl2", "melonloader", "flamingo", "shadowhook", "bytehook" };
    final Set<String> words = new TreeSet<>(); String tool = "", inside = ""; boolean read;

    static Apk open(File f) {
        Apk a = new Apk(); try (ZipFile z = new ZipFile(f)) { int n = 0; for (Enumeration<? extends ZipEntry> e = z.entries(); e.hasMoreElements(); ) { ZipEntry x = e.nextElement(); String q = x.getName().toLowerCase(Locale.ROOT); if (a.tool.isEmpty()) for (String t : TOOLS) if (q.contains(t) && !(t.equals("frida") && q.contains("friday"))) a.tool = q.substring(q.lastIndexOf('/') + 1); if (q.endsWith(".apk")) a.inside = q.substring(q.lastIndexOf('/') + 1);
                boolean code = q.startsWith("classes") && q.endsWith(".dex") || q.endsWith("global-metadata.dat") || q.startsWith("lib/") && !q.contains("libunity") && !q.contains("libil2cpp") && !q.contains("libovr") && !q.contains("libvrapi") && !q.contains("openxr") || q.startsWith("assets/") && (q.endsWith(".js") || q.endsWith(".lua") || q.endsWith(".sh")); if (code && n++ < 60) try (InputStream i = z.getInputStream(x)) { a.search(i); } } a.read = true; } catch (IOException | RuntimeException e) { } return a;
    }
    /** Pieces overlap, so a word on the border between two is not missed. */
    void search(InputStream in) throws IOException { byte[] b = new byte[1 << 18]; int keep = 0; for (int n; (n = in.read(b, keep, b.length - keep)) > 0; ) { int all = keep + n; String s = new String(b, 0, all, StandardCharsets.ISO_8859_1).toLowerCase(Locale.ROOT); for (Object[] w : WORDS) if (!words.contains(w[0]) && s.contains((String) w[0])) words.add((String) w[0]); keep = Math.min(40, all); System.arraycopy(b, all - keep, b, 0, keep); } }

    static double risk(String pkg, Collection<String> perms, boolean debuggable, boolean claimsStore, Apk a, StringBuilder why) {
        double[] keep = { 1 }; String n = pkg.toLowerCase(Locale.ROOT); String p = perms.toString().toLowerCase(Locale.ROOT);
        if (claimsStore) add(keep, why, .55, "it was put here over the debug connection but claims to come from the store"); if (n.contains("gorillatag") || n.contains("anotheraxiom")) add(keep, why, .7, "it uses Gorilla Tag's name but is not the game");
        if (p.contains("shizuku") || p.contains("api_v23") || p.contains("rikka")) add(keep, why, .5, "it asks for debug rights"); if (p.contains("bind_vpn_service")) add(keep, why, .4, "it can act as a VPN"); if (p.contains("bind_accessibility_service")) add(keep, why, .35, "it can read and control other apps' screens"); if (p.contains("write_secure_settings")) add(keep, why, .3, "it wants to change protected settings"); if (p.contains("system_alert_window")) add(keep, why, .12, "it can draw over other apps"); if (p.contains("request_install_packages")) add(keep, why, .1, "it can install other apps"); if (p.contains("manage_external_storage")) add(keep, why, .08, "it can change any file"); if (debuggable) add(keep, why, .1, "it is a debug build");
        if (!a.tool.isEmpty()) add(keep, why, .5, "it carries a tool for changing other programs (" + a.tool + ")"); if (!a.inside.isEmpty()) add(keep, why, .3, "it carries another app inside (" + a.inside + ")"); for (Object[] w : WORDS) if (a.words.contains(w[0])) add(keep, why, (Double) w[1], (String) w[2]); return 1 - keep[0];
    }
    private static void add(double[] keep, StringBuilder why, double w, String t) { keep[0] *= 1 - w; if (why.length() > 0) why.append("; "); why.append(t); }
}
