package gg.anarchy.quest;

import android.content.ContentResolver;
import android.content.Context;
import android.content.pm.*;
import android.net.*;
import android.os.Build;
import android.provider.Settings;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;
import org.json.*;

/** What an ordinary app may read about the headset. */
final class Phone {
    /** What is plugged into the headset: name -> USB class. Needs no permission. */
    static Map<String, Integer> plugged(Context c) {
        Map<String, Integer> r = new TreeMap<>(); try { android.hardware.usb.UsbManager m = c.getSystemService(android.hardware.usb.UsbManager.class); if (m != null) for (android.hardware.usb.UsbDevice d : m.getDeviceList().values()) { int k = d.getDeviceClass(); for (int i = 0; i < d.getInterfaceCount(); i++) { int x = d.getInterface(i).getInterfaceClass(); if (k == 0 || k == 239 || x == 3 || x == 8) k = x; } String n = d.getProductName(); r.put((n == null ? "device" : n) + String.format(" (%04x:%04x)", d.getVendorId(), d.getProductId()), k); } } catch (RuntimeException e) { }
        try { for (int i : android.view.InputDevice.getDeviceIds()) { android.view.InputDevice d = android.view.InputDevice.getDevice(i); if (d != null && d.isExternal() && !d.isVirtual() && d.getKeyboardType() == android.view.InputDevice.KEYBOARD_TYPE_ALPHABETIC) r.put(d.getName(), 3); } } catch (RuntimeException e) { }
        return r;
    }
    static Map<String, String> props() throws IOException {
        Process p = new ProcessBuilder("getprop").redirectErrorStream(true).start(); ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[16384]; try (InputStream i = p.getInputStream()) { for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n); } String t = new String(o.toByteArray(), StandardCharsets.UTF_8); if (t.length() < 500) throw new IOException("settings are not readable"); return Rules.parseProps(t);
    }
    static List<String> certs(PackageInfo p) {
        List<String> r = new ArrayList<>(); if (p.signingInfo == null) return r; Signature[] s = p.signingInfo.hasMultipleSigners() ? p.signingInfo.getApkContentsSigners() : p.signingInfo.getSigningCertificateHistory(); if (s == null || s.length == 0) return r; if (!p.signingInfo.hasMultipleSigners()) s = new Signature[] { s[s.length - 1] };
        for (Signature x : s) try { r.add(Rules.hex(MessageDigest.getInstance("SHA-256").digest(x.toByteArray()))); } catch (Exception e) { } return r;
    }
    static boolean system(PackageInfo p) { return p.applicationInfo != null && (p.applicationInfo.flags & (ApplicationInfo.FLAG_SYSTEM | ApplicationInfo.FLAG_UPDATED_SYSTEM_APP)) != 0; }
    static Map<String, String> packages(Context c) { Map<String, String> m = new TreeMap<>(); for (PackageInfo p : c.getPackageManager().getInstalledPackages(PackageManager.GET_SIGNING_CERTIFICATES)) m.put(p.packageName, p.getLongVersionCode() + " " + p.lastUpdateTime + " " + certs(p)); return m; }
    /** Who put an app here. An install over the debug connection can name the store as its installer, but not as who started it. */
    static String origin(Context c, String pkg) {
        try { if (Build.VERSION.SDK_INT >= 30) { InstallSourceInfo s = c.getPackageManager().getInstallSourceInfo(pkg); String i = s.getInstallingPackageName(), w = s.getInitiatingPackageName(); if (Rules.STORES.contains(i) && "com.android.shell".equals(w)) return "debug connection, claiming to be the store"; return i == null ? "" : i; } String i = c.getPackageManager().getInstallerPackageName(pkg); return i == null ? "" : i; } catch (Exception e) { return ""; }
    }
    static List<String> sideloaded(Context c) { List<String> r = new ArrayList<>(); for (PackageInfo p : c.getPackageManager().getInstalledPackages(0)) if (!system(p) && !p.packageName.equals(Rules.ME) && !Rules.STORES.contains(origin(c, p.packageName))) r.add(p.packageName); return r; }
    static final class Seen { String pkg = "", why = ""; double risk; File file; }
    private static Seen weigh(Context c, PackageInfo p, File f, boolean installed) {
        Seen s = new Seen(); s.pkg = p.packageName; s.file = installed ? null : f; List<String> perms = new ArrayList<>(); if (p.requestedPermissions != null) perms.addAll(Arrays.asList(p.requestedPermissions)); if (p.services != null) for (ServiceInfo v : p.services) if (v.permission != null) perms.add(v.permission); StringBuilder w = new StringBuilder(); Apk a = Apk.open(f);
        if (!installed && p.packageName.equals(Rules.GAME)) { List<String> k = certs(p); boolean real = k.size() == 1 && k.get(0).equals(Rules.GAME_CERT); s.risk = real ? .3 : .97; s.why = real ? "the real Gorilla Tag kept as a file, maybe an older version" : "a changed copy of Gorilla Tag, ready to install"; return s; }
        boolean debug = p.applicationInfo != null && (p.applicationInfo.flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0; s.risk = Apk.risk(p.packageName, perms, debug, installed && origin(c, p.packageName).startsWith("debug connection"), a, w); if (!a.read) w.append(w.length() > 0 ? "; " : "").append("its file could not be opened"); s.why = w.toString(); return s;
    }
    static final int DEEP = PackageManager.GET_PERMISSIONS | PackageManager.GET_SERVICES | PackageManager.GET_SIGNING_CERTIFICATES;
    static Seen weigh(Context c, String pkg) { try { PackageInfo p = c.getPackageManager().getPackageInfo(pkg, DEEP); return weigh(c, p, new File(p.applicationInfo.sourceDir), true); } catch (Exception e) { return null; } }
    /** App files in the shared storage, also renamed ones: they are recognised by how they begin. */
    static List<Seen> files(Context c) {
        List<Seen> r = new ArrayList<>(); if (Build.VERSION.SDK_INT >= 30 && !android.os.Environment.isExternalStorageManager()) return r; ArrayDeque<File> d = new ArrayDeque<>(); d.add(android.os.Environment.getExternalStorageDirectory()); int seen = 0, opened = 0;
        while (!d.isEmpty() && seen < 20000 && opened < 80) { File[] l = d.poll().listFiles(); if (l == null) continue; for (File f : l) { seen++; if (f.isDirectory()) { if (!f.getName().equals("obb")) d.add(f); continue; } if (f.length() < 8192) continue; try (FileInputStream i = new FileInputStream(f)) { if (i.read() != 'P' || i.read() != 'K') continue; } catch (IOException e) { continue; }
                PackageInfo p = null; try { p = c.getPackageManager().getPackageArchiveInfo(f.getPath(), DEEP); } catch (RuntimeException e) { } if (p == null) continue; opened++; Seen s = weigh(c, p, f, false); if (!f.getName().toLowerCase(Locale.ROOT).endsWith(".apk")) { s.risk = 1 - (1 - s.risk) * .6; s.why += (s.why.isEmpty() ? "" : "; ") + "its file name hides that it is an app"; } r.add(s); } } return r;
    }
    static String gameProblem(Context c) {
        try { PackageInfo p = c.getPackageManager().getPackageInfo(Rules.GAME, PackageManager.GET_SIGNING_CERTIFICATES); List<String> k = certs(p); if (k.isEmpty()) return "Gorilla Tag's signature could not be read"; for (String x : k) if (!x.equals(Rules.GAME_CERT)) return "Gorilla Tag is a changed copy: it is not signed by its makers"; if ((p.applicationInfo.flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) return "Gorilla Tag is a debug copy"; return ""; } catch (PackageManager.NameNotFoundException e) { return "Gorilla Tag is not installed"; }
    }
    static int global(Context c, String k) { return Settings.Global.getInt(c.getContentResolver(), k, 0); }
    static boolean setGlobal(Context c, String k, int v) { try { ContentResolver r = c.getContentResolver(); return Settings.Global.putInt(r, k, v) && Settings.Global.getInt(r, k, -1) == v; } catch (SecurityException e) { return false; } }
    static boolean vpn(Context c) { ConnectivityManager m = c.getSystemService(ConnectivityManager.class); for (Network n : m.getAllNetworks()) { NetworkCapabilities k = m.getNetworkCapabilities(n); if (k != null && k.hasTransport(NetworkCapabilities.TRANSPORT_VPN)) return true; } return false; }
    /** Every readable menu setting that matters, as "table key" -> value. */
    static Map<String, String> menu(Context c) {
        Map<String, String> m = new TreeMap<>(); for (String t : new String[] { "global", "secure", "system" }) try (android.database.Cursor q = c.getContentResolver().query(Uri.parse("content://settings/" + t), new String[] { "name", "value" }, null, null, null)) { while (q != null && q.moveToNext()) if (q.getString(0) != null && Rules.menuSetting(q.getString(0))) m.put(t + " " + q.getString(0), String.valueOf(q.getString(1))); } catch (RuntimeException e) { } return m;
    }
    static boolean putBack(Context c, String key, String value) {
        int i = key.indexOf(' '); String t = key.substring(0, i), k = key.substring(i + 1), v = "null".equals(value) ? null : value; ContentResolver r = c.getContentResolver(); try { return t.equals("global") ? Settings.Global.putString(r, k, v) && Objects.equals(Settings.Global.getString(r, k), v) : t.equals("secure") ? Settings.Secure.putString(r, k, v) && Objects.equals(Settings.Secure.getString(r, k), v) : Settings.System.putString(r, k, v) && Objects.equals(Settings.System.getString(r, k), v); } catch (RuntimeException e) { return false; }
    }
    private static boolean listens(int port) { try (Socket s = new Socket()) { s.connect(new InetSocketAddress("127.0.0.1", port), 200); return true; } catch (IOException e) { return false; } }
    /** Ports `adb tcpip` opens, which let scripts reach the headset over Wi-Fi without a cable. */
    static List<Integer> debugPorts() { List<Integer> r = new ArrayList<>(); for (int p : new int[] { 5555, 5000 }) if (listens(p)) r.add(p); return r; }
    /** Signs of root and of Frida that an app without any rights can see. */
    static List<String> tampering() {
        List<String> r = new ArrayList<>(); for (String f : new String[] { "/system/bin/su", "/system/xbin/su", "/sbin/su", "/vendor/bin/su", "/product/bin/su", "/data/local/su", "/data/local/bin/su", "/data/local/xbin/su", "/debug_ramdisk/magisk", "/sbin/magisk", "/data/adb/ksud", "/system/bin/magisk" }) if (new File(f).exists()) r.add("Root tool found: " + f);
        String t = String.valueOf(Build.TAGS); if (t.contains("test-keys")) r.add("The headset's system is signed with test keys"); for (int p : new int[] { 27042, 27043 }) if (listens(p)) r.add("Something answers on Frida's port " + p);
        try (BufferedReader b = new BufferedReader(new FileReader("/proc/self/maps"))) { for (String l; (l = b.readLine()) != null; ) { String x = l.toLowerCase(Locale.ROOT); if (x.contains("frida") || x.contains("gadget") || x.contains("zygisk") || x.contains("riru") || x.contains("lspd") || x.contains("magisk")) { r.add("A tool for changing programs is loaded on this headset: " + l.substring(Math.max(0, l.lastIndexOf('/')))); break; } } } catch (IOException e) { }
        return r;
    }
    static InetAddress router(Context c) { ConnectivityManager m = c.getSystemService(ConnectivityManager.class); Network n = m.getActiveNetwork(); LinkProperties l = n == null ? null : m.getLinkProperties(n); if (l != null) for (RouteInfo r : l.getRoutes()) if (r.isDefaultRoute() && r.getGateway() instanceof Inet4Address) return r.getGateway(); return null; }
    /** A refused connection is an answer too. */
    static boolean answers(InetAddress a, int ms) { try (Socket s = new Socket()) { s.connect(new InetSocketAddress(a, 53), ms); return true; } catch (ConnectException e) { String t = String.valueOf(e.getMessage()); return t.contains("ECONNREFUSED") || t.contains("refused"); } catch (IOException e) { return false; } }

    static JSONObject check(Context c) throws JSONException {
        JSONArray bad = new JSONArray(), look = new JSONArray(); String g = gameProblem(c); if (!g.isEmpty()) bad.put(g); else if (!Rules.STORES.contains(origin(c, Rules.GAME))) look.put("Gorilla Tag was not installed by the store");
        try { for (String s : Rules.badSettings(props())) bad.put("Setting outside the rules: " + s); } catch (IOException e) { look.put("Settings could not be read"); }
        for (String s : tampering()) bad.put(s);
        JSONArray remove = new JSONArray(), fine = new JSONArray(); for (String n : sideloaded(c)) { if (n.equals(Rules.GAME)) continue; Seen s = weigh(c, n); if (s == null) continue; if (s.risk >= .3) { (s.risk >= .5 ? bad : look).put((s.risk >= .5 ? "Suspicious app " : "Unusual app ") + n + ": " + s.why); remove.put(n); } else fine.put(n); }
        for (Seen s : files(c)) if (s.risk >= .3) (s.risk >= .5 ? bad : look).put("App file " + s.file.getPath() + ": " + s.why); if (fine.length() > 0) look.put("From outside the store, nothing suspicious inside: " + fine.join(", ").replace("\"", "")); if (vpn(c)) look.put("A VPN is active"); InetAddress r = router(c); if (r != null && r.getHostAddress().startsWith("192.168.137.")) look.put("Connected through a PC hotspot");
        return new JSONObject().put("bad", bad).put("look", look).put("remove", remove).put("time", System.currentTimeMillis());
    }
}
