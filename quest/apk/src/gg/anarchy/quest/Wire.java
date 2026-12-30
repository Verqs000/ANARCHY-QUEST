package gg.anarchy.quest;

import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.*;
import javax.crypto.Cipher;
import javax.crypto.spec.*;

/** Talks to the referee. The join code holds the address and a secret, so nobody without it can read or send anything. */
final class Wire {
    final List<InetSocketAddress> at = new ArrayList<>(); final byte[] key; private int good;
    Wire(String code) {
        byte[] b = Base64.getUrlDecoder().decode(code.trim()); if (b.length < 20) throw new IllegalArgumentException("not a join code"); int port = (b[0] & 255) << 8 | b[1] & 255; key = Arrays.copyOfRange(b, 2, 18);
        for (String h : new String(b, 18, b.length - 18, StandardCharsets.UTF_8).split(",")) at.add(InetSocketAddress.createUnresolved(h, port));
    }
    static byte[] seal(byte[] key, byte[] nonce, String text) throws Exception { Cipher c = Cipher.getInstance("AES/GCM/NoPadding"); c.init(Cipher.ENCRYPT_MODE, new SecretKeySpec(key, "AES"), new GCMParameterSpec(128, nonce)); byte[] d = c.doFinal(text.getBytes(StandardCharsets.UTF_8)), r = Arrays.copyOf(nonce, 12 + d.length); System.arraycopy(d, 0, r, 12, d.length); return r; }
    static String open(byte[] key, byte[] b) throws Exception { Cipher c = Cipher.getInstance("AES/GCM/NoPadding"); c.init(Cipher.DECRYPT_MODE, new SecretKeySpec(key, "AES"), new GCMParameterSpec(128, b, 0, 12)); return new String(c.doFinal(b, 12, b.length - 12), StandardCharsets.UTF_8); }
    /** One question, one answer. The answer has to repeat the question's number, so an old one cannot be played back. */
    String ask(String json) throws Exception {
        Exception last = new IOException("no address"); for (int i = 0; i < at.size(); i++) { int k = (good + i) % at.size(); InetSocketAddress a = at.get(k); try (Socket s = new Socket()) {
            s.connect(new InetSocketAddress(a.getHostString(), a.getPort()), 3000); s.setSoTimeout(5000); byte[] n = new byte[12]; new SecureRandom().nextBytes(n); byte[] m = seal(key, n, json); DataOutputStream o = new DataOutputStream(s.getOutputStream()); ByteArrayOutputStream f = new ByteArrayOutputStream(); DataOutputStream d = new DataOutputStream(f); d.writeInt(m.length); d.write(m); o.write(f.toByteArray()); o.flush();
            DataInputStream in = new DataInputStream(s.getInputStream()); int l = in.readInt(); if (l < 28 || l > 1 << 20) throw new IOException("bad answer"); byte[] r = new byte[l]; in.readFully(r); String t = open(key, r), id = Rules.hex(n); if (!t.startsWith(id)) throw new IOException("answer to another question"); good = k; return t.substring(id.length());
        } catch (Exception e) { last = e; } } throw last;
    }
}
