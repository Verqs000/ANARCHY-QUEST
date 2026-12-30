package gg.anarchy.quest;

import java.util.*;

public final class RulesTest {
    static int pass, fail; static void is(String n, boolean ok) { if (ok) pass++; else { fail++; System.out.println("FAIL " + n); } }
    public static void main(String[] a) throws Exception {
        if (a.length == 2) { System.out.println("ANSWER " + new Wire(a[0]).ask(a[1])); return; }
        { byte[] k = new byte[16]; String t = "h\u00e9llo"; is("sealed message", Wire.open(k, Wire.seal(k, new byte[12], t)).equals(t)); byte[] b = Wire.seal(k, new byte[12], t); b[14] ^= 1; boolean threw = false; try { Wire.open(k, b); } catch (Exception e) { threw = true; } is("changed message is refused", threw); }
        Map<String, String> p = Rules.parseProps("[ro.a]: [b]\n[debug.oculus.cpuLevel]: [4]\r\n[debug.oculus.textureWidth]: [2560]\n[debug.oculus.foo]: []\n[wrap.com.AnotherAxiom.GorillaTag]: [LD_PRELOAD=/data/local/tmp/x.so]\nrubbish\n");
        is("plugged in", Rules.usbLevel(3, true) == 2 && Rules.usbLevel(8, false) == 1 && Rules.usbLevel(1, false) == 0 && Rules.usbKind(8).contains("stick"));
        is("watched only", p.size() == 4); is("bad ones", Rules.badSettings(p).size() == 2); is("60 Hz", Rules.settingAllowed("debug.oculus.refreshRate", "90") && !Rules.settingAllowed("debug.oculus.refreshRate", "120")); is("texture", !Rules.settingAllowed("debug.oculus.textureHeight", "3073") && !Rules.settingAllowed("debug.oculus.textureHeight", "x"));
        Map<String, String> w = new TreeMap<>(), n = new TreeMap<>(); w.put("a", "1"); w.put("b", "1"); w.put("c", "1"); n.put("a", "1"); n.put("b", "2"); n.put("d", "1"); is("free choices", Rules.settingAllowed("debug.oculus.foveation.level", "4") && Rules.settingAllowed("debug.oculus.forceChroma", "1") && !Rules.settingAllowed("debug.oculus.gpuLevel", "4") && !Rules.settingAllowed("debug.oculus.experimentalEnabled", "1") && !Rules.settingAllowed("debug.oculus.capture.fps", "60"));
        is("menu names", Rules.menuSetting("oculus_Travel_Mode") && !Rules.menuSetting("screen_brightness")); w.put("x", "1"); is("menu changes", Rules.menuChanges(w, new TreeMap<>()).size() == 4); w.remove("x"); is("streaming", Rules.streaming("com.oculus.xrstreamingclient") && !Rules.streaming(Rules.GAME)); is("package changes", Rules.packageChanges(w, n).equals(Arrays.asList("replaced b", "installed d", "removed c")));
        Rules.Stalls s = new Rules.Stalls(); is("silent router", s.add(false, 0) == 0 && s.add(false, 1) == 0 && s.add(false, 2) == 0 && s.count == 0); s.add(true, 3); is("one miss", s.add(false, 4) == 0 && s.add(true, 5) == 0 && s.count == 0); s.add(false, 1000); is("stall", s.add(false, 3000) == -1 && s.add(true, 6000) == 5000 && s.count == 1);
        byte[] k = new byte[32]; String l = Rules.line(k, "", 0, 1, 2, 3, "be|gin", 0, "x\ny"); is("line", l.startsWith("0|1|2|3|be/gin|0|x y|") && l.split("\\|").length == 8); System.out.println("VECTOR " + l); System.out.println("VECTOR " + Rules.line(k, l.substring(l.lastIndexOf('|') + 1), 1, 5, 6, 7, "beat", 0, "ok"));
        { byte[] big = new byte[(1 << 18) + 100]; byte[] sv = "Svc WiFi".getBytes(); System.arraycopy(sv, 0, big, (1 << 18) - 3, sv.length); Apk x = new Apk(); x.search(new java.io.ByteArrayInputStream(big)); is("word on a border", x.words.contains("svc wifi")); StringBuilder y = new StringBuilder(); is("lag app", Apk.risk("com.nice.game", new ArrayList<>(), false, false, x, y) >= .5 && y.toString().contains("lag switch")); is("ordinary app", Apk.risk("com.nice.game", Arrays.asList("android.permission.INTERNET"), false, false, new Apk(), y) == 0);
          java.io.File f = java.io.File.createTempFile("apk", ".zip"); try (java.util.zip.ZipOutputStream z = new java.util.zip.ZipOutputStream(new java.io.FileOutputStream(f))) { z.putNextEntry(new java.util.zip.ZipEntry("classes.dex")); z.write("xx com.AnotherAxiom.GorillaTag xx".getBytes()); z.putNextEntry(new java.util.zip.ZipEntry("lib/arm64-v8a/libdobby.so")); z.write(1); } Apk o = Apk.open(f); f.delete(); is("inside a file", o.read && o.words.size() == 1 && o.tool.equals("libdobby.so")); }
        System.out.println(pass + " passed, " + fail + " failed"); System.exit(fail);
    }
}
