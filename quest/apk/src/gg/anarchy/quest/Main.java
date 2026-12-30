package gg.anarchy.quest;

import android.app.*;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.view.*;
import android.widget.*;
import java.util.*;
import org.json.*;

/** The panel in the headset: is a match running, end it, or look at this headset without a PC. */
public final class Main extends Activity {
    private final Handler h = new Handler(Looper.getMainLooper()); private LinearLayout page; private TextView head, sub, list; private Button main; private String result = ""; private LinearLayout removes; private List<String> bad = new ArrayList<>();
    private int dp(int v) { return (int) (v * getResources().getDisplayMetrics().density + .5f); }
    private TextView text(int size, int color, boolean bold) { TextView t = new TextView(this); t.setTextSize(size); t.setTextColor(color); if (bold) t.setTypeface(Typeface.DEFAULT_BOLD); page.addView(t, new LinearLayout.LayoutParams(-1, -2)); t.setPadding(0, dp(6), 0, dp(6)); return t; }
    @Override public void onCreate(Bundle b) {
        super.onCreate(b); ScrollView s = new ScrollView(this); s.setBackgroundColor(0xFF07101F); s.setFillViewport(true); page = new LinearLayout(this); page.setOrientation(LinearLayout.VERTICAL); page.setPadding(dp(32), dp(28), dp(32), dp(28)); s.addView(page); setContentView(s); text(15, 0xFF5A9BFF, true).setText("ANARCHY QUEST"); head = text(28, 0xFFE8F0FF, true); sub = text(16, 0xFF8FA6C9, false);
        main = new Button(this); main.setTextColor(0xFFFFFFFF); main.setTextSize(17); main.setAllCaps(false); GradientDrawable g = new GradientDrawable(); g.setColor(0xFF2F7BFF); g.setCornerRadius(dp(10)); main.setBackground(g); LinearLayout.LayoutParams l = new LinearLayout.LayoutParams(-1, dp(56)); l.topMargin = dp(16); l.bottomMargin = dp(16); page.addView(main, l); list = text(15, 0xFFE8F0FF, false); removes = new LinearLayout(this); removes.setOrientation(LinearLayout.VERTICAL); page.addView(removes, new LinearLayout.LayoutParams(-1, -2));
        main.setOnClickListener(v -> { if (Record.active(this)) new AlertDialog.Builder(this).setTitle("End the match?").setMessage("Protection stops and USB debugging is turned back on. Then plug the headset into the PC to see the result.").setPositiveButton("End match", (d, w) -> { Record.end(this, "Ended in the headset"); stopService(new android.content.Intent(this, Guard.class)); show(); }).setNegativeButton("Keep playing", null).show(); else check(); });
    }
    @Override protected void onResume() { super.onResume(); if (Record.active(this) && !Guard.running) Guard.start(this); tick.run(); }
    @Override protected void onPause() { super.onPause(); h.removeCallbacks(tick); }
    private final Runnable tick = new Runnable() { @Override public void run() { show(); h.postDelayed(this, 1000); } };
    private void show() {
        boolean on = Record.active(this); int found = Record.prefs(this).getInt("found", 0); if (on) { long m = (System.currentTimeMillis() - Record.prefs(this).getLong("start", 0)) / 60000; head.setText(Guard.running ? "Match protected" : "Starting"); sub.setText("Match " + Record.prefs(this).getString("code", "") + ", " + m + " min. " + Guard.now + "Open Gorilla Tag and play. Come back here when you are done."); main.setText("End match"); list.setText(found == 0 ? "" : found + " thing(s) noted. Last: " + Record.prefs(this).getString("last", "")); }
        else { boolean done = Record.file(this).exists(); head.setText(done ? "Match ended" : "No match running"); sub.setText(done ? "Plug the headset into the PC and press Collect result in Anarchy Quest." : "A protected match is started from the PC. You can also check this headset here."); main.setText("Check this headset"); list.setText(result); }
    }
    private void check() {
        result = "Looking into every app. This can take a minute..."; show(); new Thread(() -> { String r; try { JSONObject j = Phone.check(this); JSONArray b = j.getJSONArray("bad"), k = j.getJSONArray("look"); StringBuilder s = new StringBuilder(b.length() + k.length() == 0 ? "Nothing found. The PC check looks deeper than this one." : ""); for (int i = 0; i < b.length(); i++) s.append("Not allowed: ").append(b.getString(i)).append("\n\n"); for (int i = 0; i < k.length(); i++) s.append("Worth a look: ").append(k.getString(i)).append("\n\n"); r = s.toString(); JSONArray m = j.getJSONArray("remove"); List<String> l = new ArrayList<>(); for (int i = 0; i < m.length(); i++) l.add(m.getString(i)); bad = l; } catch (Exception e) { r = "The check did not work: " + e; } String f = r; h.post(() -> { result = f; removes.removeAllViews(); for (String p : bad) { Button b = new Button(this); b.setAllCaps(false); b.setText("Uninstall " + p); b.setOnClickListener(v -> startActivity(new android.content.Intent(android.content.Intent.ACTION_DELETE, android.net.Uri.parse("package:" + p)))); removes.addView(b); } show(); }); }).start();
    }
}
