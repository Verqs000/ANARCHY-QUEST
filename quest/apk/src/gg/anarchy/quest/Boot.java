package gg.anarchy.quest;

import android.content.*;

/** A restart ends the match: everything the guard held may have changed meanwhile. */
public final class Boot extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) { if (!Intent.ACTION_BOOT_COMPLETED.equals(i.getAction()) || !Record.active(c)) return; Record.add(c, "restart", 2, "The headset was restarted during the match"); Record.end(c, "Ended by a restart"); }
}
