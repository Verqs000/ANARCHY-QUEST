#!/bin/bash
# Builds AnarchyQuest.apk with Ubuntu's own tools: apt-get install aapt apksigner zipalign dalvik-exchange, plus a JDK.
# The APK is signed with a new throw-away key each time: the PC program carries the exact file and compares it byte for byte, so
# no signing key has to be kept secret. When the file changes, the PC program replaces the app.
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/anarchy-quest-apk}; rm -rf "$B/work"; mkdir -p "$B/work/c" "$B/work/t"
J="$B/android-14.jar"; [ -s "$J" ] || curl -sfL -o "$J" https://repo1.maven.org/maven2/org/robolectric/android-all/14-robolectric-10818077/android-all-14-robolectric-10818077.jar
export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-}"
javac -Xlint:-options -nowarn --release 8 -encoding UTF-8 -cp "$J" -d "$B/work/c" src/gg/anarchy/quest/*.java 2>"$B/work/javac.txt" || { grep -A2 "error:" "$B/work/javac.txt"; exit 1; }
javac -nowarn --release 8 -d "$B/work/t" src/gg/anarchy/quest/Rules.java src/gg/anarchy/quest/Wire.java src/gg/anarchy/quest/Apk.java test/RulesTest.java 2>"$B/work/javac2.txt" || { grep -A2 "error:" "$B/work/javac2.txt"; exit 1; }; java -cp "$B/work/t" gg.anarchy.quest.RulesTest 2>/dev/null
dalvik-exchange --dex --min-sdk-version=29 --output="$B/work/classes.dex" "$B/work/c" 2>&1 | grep -v "Picked up" || true
P=$(ls /usr/share/android-framework-res/framework-res.apk "$B/framework.apk" 2>/dev/null | head -1); aapt package -f -M AndroidManifest.xml -I "$P" -F "$B/work/a.apk"; (cd "$B/work"; aapt add a.apk classes.dex >/dev/null); zipalign -f 4 "$B/work/a.apk" "$B/work/b.apk"
keytool -genkeypair -keystore "$B/work/k.jks" -storepass throwaway -keypass throwaway -alias a -keyalg RSA -keysize 2048 -validity 9000 -dname "CN=Anarchy Quest" 2>/dev/null
apksigner sign --ks "$B/work/k.jks" --ks-pass pass:throwaway --min-sdk-version 29 --out ../prebuilt/AnarchyQuest.apk "$B/work/b.apk" 2>/dev/null; rm -f ../prebuilt/*.idsig "$B/work/k.jks"; apksigner verify --min-sdk-version 29 ../prebuilt/AnarchyQuest.apk && ls -l ../prebuilt/AnarchyQuest.apk
