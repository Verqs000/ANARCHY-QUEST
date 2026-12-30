package gg.anarchy.quest;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.*;
import java.nio.charset.StandardCharsets;
import java.util.Base64;
import org.json.JSONObject;

/** The PC's way in, over the USB connection the player allowed. Other apps are turned away. */
public final class Door extends ContentProvider {
    @Override public Bundle call(String method, String arg, Bundle x) {
        int u = Binder.getCallingUid(); if (u != 2000 && u != 0) throw new SecurityException("only for Anarchy Quest on the PC");
        String out; long id = Binder.clearCallingIdentity(); try { Context c = getContext(); switch (method) {
            case "check": out = Phone.check(c).toString(); break;
            case "begin": { JSONObject j = new JSONObject(new String(Base64.getDecoder().decode(arg), StandardCharsets.UTF_8)); if (Record.active(c)) Record.end(c, "Replaced by a new match"); c.stopService(new Intent(c, Guard.class)); Record.begin(c, j.getString("code"), j.getString("key"), j.optString("host"), j.optString("player")); Record.add(c, "begin", 0, "Match " + j.getString("code")); Guard.start(c); out = "{\"ok\":true}"; break; }
            case "end": Record.end(c, "Ended from the PC"); c.stopService(new Intent(c, Guard.class)); out = "{\"ok\":true}"; break;
            case "status": out = new JSONObject().put("active", Record.active(c)).put("running", Guard.running).put("code", Record.prefs(c).getString("code", "")).put("lines", Record.prefs(c).getInt("n", 0)).put("found", Record.prefs(c).getInt("found", 0)).toString(); break;
            case "log": out = Record.read(c); break;
            default: out = "{}"; } } catch (Exception e) { out = "{\"error\":" + JSONObject.quote(String.valueOf(e)) + "}"; } finally { Binder.restoreCallingIdentity(id); }
        Bundle b = new Bundle(); b.putString("r", Base64.getEncoder().encodeToString(out.getBytes(StandardCharsets.UTF_8))); return b;
    }
    @Override public boolean onCreate() { return true; }
    @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) { return null; }
    @Override public String getType(Uri u) { return null; }
    @Override public Uri insert(Uri u, ContentValues v) { return null; }
    @Override public int delete(Uri u, String s, String[] a) { return 0; }
    @Override public int update(Uri u, ContentValues v, String s, String[] a) { return 0; }
}
