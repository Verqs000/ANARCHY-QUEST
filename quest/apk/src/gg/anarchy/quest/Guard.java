package gg.anarchy.quest;

import android.app.*;
import android.app.usage.*;
import android.content.*;
import android.os.*;
import android.net.*;
import android.net.wifi.WifiManager;
import java.net.InetAddress;
import java.util.*;

/** Watches the headset while the match is played, with no PC connected. */
public final class Guard extends Service {
    static volatile boolean running; static volatile String now = ""; private volatile boolean stop; private Thread thread;
    static void start(Context c) { c.startForegroundService(new Intent(c, Guard.class)); }
    @Override public IBinder onBind(Intent i) { return null; }
    @Override public int onStartCommand(Intent i, int flags, int id) {
        getSystemService(NotificationManager.class).createNotificationChannel(new NotificationChannel("match", "Match", NotificationManager.IMPORTANCE_LOW)); PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, Main.class), PendingIntent.FLAG_IMMUTABLE);
        startForeground(1, new Notification.Builder(this, "match").setContentTitle("Anarchy Quest").setContentText("Your match is being protected").setSmallIcon(android.R.drawable.ic_lock_lock).setContentIntent(open).setOngoing(true).build());
        if (!Record.active(this)) { stopForeground(true); stopSelf(); return START_NOT_STICKY; } if (thread == null) { if (i == null) Record.add(this, "guard-restarted", 1, "The headset stopped the guard and it started again"); thread = new Thread(this::watch, "guard"); thread.start(); } return START_STICKY;
    }
    @Override public void onDestroy() { stop = true; if (thread != null) thread.interrupt(); running = false; }

    // ---- the connection: scripts switch Wi-Fi off for a second and on again to make other players miss their tags ----
    private int wifiOff; private long lostAt; private BroadcastReceiver radio; private ConnectivityManager.NetworkCallback net;
    /** A headset that was put down may switch Wi-Fi off by itself. */
    private boolean asleep() { return !getSystemService(PowerManager.class).isInteractive(); }
    private void watchConnection() {
        radio = new BroadcastReceiver() { @Override public void onReceive(Context c, Intent i) { if (isInitialStickyBroadcast() || !Record.active(c)) return;
            if (WifiManager.WIFI_STATE_CHANGED_ACTION.equals(i.getAction()) && i.getIntExtra(WifiManager.EXTRA_WIFI_STATE, -1) == WifiManager.WIFI_STATE_DISABLED) { if (asleep()) { Record.add(c, "wifi-asleep", 0, "Wi-Fi went off while the headset was asleep"); return; } wifiOff++; Record.add(c, "wifi-off", Rules.wifiOffLevel(wifiOff), "Wi-Fi was switched off during the match (" + wifiOff + ")"); }
            if (Intent.ACTION_AIRPLANE_MODE_CHANGED.equals(i.getAction()) && i.getBooleanExtra("state", false)) { wifiOff++; Record.add(c, "wifi-off", Rules.wifiOffLevel(wifiOff), "Airplane mode was switched on during the match (" + wifiOff + ")"); } } };
        IntentFilter f = new IntentFilter(WifiManager.WIFI_STATE_CHANGED_ACTION); f.addAction(Intent.ACTION_AIRPLANE_MODE_CHANGED); registerReceiver(radio, f);
        net = new ConnectivityManager.NetworkCallback() {
            @Override public void onLost(Network n) { lostAt = SystemClock.elapsedRealtime(); }
            @Override public void onAvailable(Network n) { if (lostAt != 0 && Record.active(Guard.this)) Record.add(Guard.this, "dropped", asleep() ? 0 : 1, "The connection was gone for " + (SystemClock.elapsedRealtime() - lostAt) / 1000.0 + " s"); lostAt = 0; } };
        getSystemService(ConnectivityManager.class).registerDefaultNetworkCallback(net);
    }
    private void unwatchConnection() { try { if (radio != null) unregisterReceiver(radio); if (net != null) getSystemService(ConnectivityManager.class).unregisterNetworkCallback(net); } catch (RuntimeException e) { } radio = null; net = null; }

    private void watch() {
        running = true; watchConnection(); PowerManager.WakeLock w = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "anarchy:match"); w.acquire(6 * 3600_000L);
        try {
            Map<String, String> apps = Phone.packages(this); Set<String> side = new HashSet<>(Phone.sideloaded(this)), said = new HashSet<>(); Rules.Stalls stalls = new Rules.Stalls(); long started = SystemClock.elapsedRealtime(), beat = 0, appsAt = 0, used = System.currentTimeMillis(), wall = System.currentTimeMillis() - started; boolean locked = false, lockSaid = false, vpn = false, inGame = false, readable = true, usage = usageAllowed(); int opened = 0; Map<String, String> menu = Phone.menu(this); Map<String, Integer> back = new HashMap<>(); long usbAt = 0; boolean usbFirst = true; long menuAt = 0, tamperAt = 0; startReporting();
            Record.add(this, "guard", 0, "Watching. App use " + (usage ? "is visible" : "is not visible")); { String g = Phone.gameProblem(this); if (!g.isEmpty()) Record.add(this, "game", 3, g); }
            // Looking into every app takes a while, so it happens next to the watching.
            new Thread(() -> { try { for (String n : Phone.sideloaded(this)) { if (n.equals(Rules.GAME)) continue; Phone.Seen s = Phone.weigh(this, n); if (s != null && s.risk >= .3) Record.add(this, "app-suspicious", s.risk >= .5 ? 3 : 2, "On this headset: " + n + ": " + s.why); } } catch (RuntimeException e) { } }, "apps").start();
            while (!stop && Record.active(this)) {
                long t = SystemClock.elapsedRealtime(); if (t - started > 5 * 3600_000L) { Record.end(this, "Ended by itself after five hours"); break; }
                // The debug connection is how settings are changed and how tools get extra rights. The first seconds are for the PC to finish.
                if (t - started > 6000) {
                    boolean on = Phone.global(this, "adb_enabled") != 0 || Phone.global(this, "adb_wifi_enabled") != 0; if (on && locked) Record.add(this, "debug-on", 2, "The debug connection was turned on during the match and turned off again");
                    if (on) { boolean ok = Phone.setGlobal(this, "adb_wifi_enabled", 0) & Phone.setGlobal(this, "adb_enabled", 0); if (!ok && !lockSaid) { lockSaid = true; Record.add(this, "lock-failed", 1, "The debug connection could not be turned off, so changes are only seen, not stopped"); } locked = ok; } else locked = true; if (locked && said.add("locked")) Record.add(this, "locked", 0, "The debug connection is off for the match");
                }
                try { for (String s : Rules.badSettings(Phone.props())) if (said.add("s" + s)) Record.add(this, "setting", 3, "Changed during the match: " + s); } catch (Exception e) { if (readable) { readable = false; Record.add(this, "settings-unreadable", 1, "Settings cannot be read on this headset"); } }
                if (t - menuAt > 4000) { menuAt = t; for (Map.Entry<String, String> e : Rules.menuChanges(menu, Phone.menu(this)).entrySet()) { int k = back.merge(e.getKey(), 1, Integer::sum); boolean ok = k <= 50 && Phone.putBack(this, e.getKey(), e.getValue()); if (k == 1 || k == 10) Record.add(this, "menu-setting", 2, "Changed during the match: " + e.getKey() + (ok ? ". It was put back to " + e.getValue() : ". It could not be put back")); if (!ok) { menu = Phone.menu(this); break; } } }
                if (t - usbAt > 4000) { usbAt = t; for (Map.Entry<String, Integer> e : Phone.plugged(this).entrySet()) if (said.add("usb" + e.getKey())) Record.add(this, "usb", Rules.usbLevel(e.getValue(), !usbFirst), (usbFirst ? "Connected when the match began: " : "Connected during the match: ") + Rules.usbKind(e.getValue()) + ", " + e.getKey()); usbFirst = false; }
                if (t - tamperAt > 20_000) { tamperAt = t; if (locked) for (int p : Phone.debugPorts()) if (said.add("p" + p)) Record.add(this, "debug-port", 2, "The debug connection still answers on port " + p + " although it was turned off"); for (String s : Phone.tampering()) if (said.add("t" + s)) Record.add(this, "tampering", 3, s); }
                if (t - appsAt > 10_000) { appsAt = t; Map<String, String> n = Phone.packages(this); for (String x : Rules.packageChanges(apps, n)) { boolean own = x.endsWith(" " + Rules.GAME) || x.endsWith(" " + Rules.ME); int lv = own || x.startsWith("installed") ? 2 : 1; String more = ""; String who = x.substring(x.indexOf(' ') + 1); if (!own && !x.startsWith("removed") && Phone.sideloaded(this).contains(who)) { Phone.Seen s = Phone.weigh(this, who); if (s != null && !s.why.isEmpty()) more = ": " + s.why; if (s != null && s.risk >= .5) lv = 3; } Record.add(this, "app-changed", lv, "During the match: " + x + more); } if (!n.equals(apps)) { apps = n; side = new HashSet<>(Phone.sideloaded(this)); String g = Phone.gameProblem(this); if (!g.isEmpty()) Record.add(this, "game", 3, g); } boolean v = Phone.vpn(this); if (v && !vpn) Record.add(this, "vpn", 2, "A VPN was active. It can hold back or change what the game sends"); vpn = v; }
                if (usage) { long to = System.currentTimeMillis(); UsageEvents ev = getSystemService(UsageStatsManager.class).queryEvents(used, to); used = to; UsageEvents.Event e = new UsageEvents.Event(); while (ev != null && ev.getNextEvent(e)) { if (e.getEventType() != UsageEvents.Event.ACTIVITY_RESUMED) continue; String p = e.getPackageName(); boolean g = Rules.GAME.equals(p); if (g != inGame) { inGame = g; if (g) opened++; if (g && opened == 1) Record.add(this, "game-opened", 0, "Gorilla Tag was opened"); } if (!g && Rules.streaming(p)) Record.add(this, "streaming", 3, "An app that shows a PC's picture was opened during the match: " + p); else if (!g && side.contains(p)) Record.add(this, "app-opened", 2, "An app from outside the store was opened during the match: " + p); else if (!g && !Rules.shell(p) && !p.equals(Rules.ME) && said.add("o" + p)) Record.add(this, "other-app", 1, "Another app was opened during the match: " + p); } }
                InetAddress r = Phone.router(this); if (r != null) { long s = stalls.add(Phone.answers(r, 1500), SystemClock.elapsedRealtime()); if (s > 0) Record.add(this, "stall", 1, "The connection to the router stopped for " + s / 1000.0 + " s"); }
                long drift = System.currentTimeMillis() - SystemClock.elapsedRealtime() - wall; if (Math.abs(drift) > 30_000) { wall += drift; Record.add(this, "clock", 1, "The headset's clock was moved by " + drift / 1000 + " s"); }
                if (t - beat > 30_000) { beat = t; Record.add(this, "beat", 0, (locked ? "locked" : "not locked") + ", stalls " + stalls.count + ", game " + (inGame ? "open" : usage ? "not open" : "unknown")); }
                now = (locked ? "Settings are locked. " : "Settings are being watched. ") + (stalls.count > 0 ? stalls.count + " connection stalls. " : "") + (Record.prefs(this).getString("host", "").isEmpty() ? "" : linked ? "The referee sees this headset. " : "The referee cannot be reached. "); try { Thread.sleep(2000); } catch (InterruptedException e) { }
            }
        } catch (Throwable e) { Record.add(this, "guard-error", 1, "The guard hit an error: " + e); } finally { running = false; unwatchConnection(); if (w.isHeld()) w.release(); if (!Record.active(this)) { stopForeground(true); stopSelf(); } }
    }
    /** Sends every line of the record to the referee as it happens. What does not arrive is sent again. */
    private void startReporting() {
        android.content.SharedPreferences p = Record.prefs(this); String host = p.getString("host", ""), code = p.getString("code", ""), player = p.getString("player", ""); if (host.isEmpty()) return;
        new Thread(() -> { Wire w; try { w = new Wire(host); } catch (Exception e) { return; } int sent = 0; long last = SystemClock.elapsedRealtime(); boolean lost = false; int extra = 0;
            for (;;) { boolean over = !Record.active(this); String[] all = Record.read(this).split("\n"); try { StringBuilder s = new StringBuilder(); int n = sent; for (; n < all.length && n < sent + 200; n++) if (!all[n].isEmpty()) s.append(all[n]).append('\n');
                    org.json.JSONObject a = new org.json.JSONObject(w.ask(new org.json.JSONObject().put("type", "live").put("code", code).put("player", player).put("from", sent).put("lines", s.toString()).toString())); sent = a.optInt("have", sent); linked = true; last = SystemClock.elapsedRealtime(); if (lost) { lost = false; Record.add(this, "referee", 0, "The referee can be reached again"); } if (over && (sent >= all.length || ++extra > 10)) return;
                } catch (Exception e) { linked = false; if (over && ++extra > 5) return; if (!lost && SystemClock.elapsedRealtime() - last > 30_000) { lost = true; Record.add(this, "referee", 1, "The referee could not be reached for 30 seconds"); } } try { Thread.sleep(over ? 500 : 3000); } catch (InterruptedException e) { } } }, "referee").start();
    }
    static volatile boolean linked;
    private boolean usageAllowed() { try { return getSystemService(AppOpsManager.class).unsafeCheckOpNoThrow(AppOpsManager.OPSTR_GET_USAGE_STATS, android.os.Process.myUid(), getPackageName()) == AppOpsManager.MODE_ALLOWED; } catch (Exception e) { return false; } }
}
