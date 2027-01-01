package com.candytek.todoboard;

import android.content.Context;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;

import org.json.JSONObject;

import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

final class Account {
    static final String DEFAULT = "https://dav.jianguoyun.com/dav/DesktopTodoBoard/";
    private static final String ALIAS = "todoboard.webdav.v1";
    final String url, user, password, key;
    final boolean automatic, unmetered;

    Account(String url, String user, String password, String key, boolean automatic) {
        this(url, user, password, key, automatic, false);
    }

    Account(String url, String user, String password, String key, boolean automatic, boolean unmetered) {
        url = url.trim();
        if (!url.endsWith("/")) url += "/";
        if ("https://dav.jianguoyun.com/dav/".equals(url)) url = DEFAULT;
        URI endpoint = URI.create(url);
        Board.check("https".equalsIgnoreCase(endpoint.getScheme()) && endpoint.getHost() != null
                && endpoint.getUserInfo() == null && endpoint.getQuery() == null && endpoint.getFragment() == null
                && endpoint.getPort() != 0 && endpoint.getPort() <= 65535 && Board.validId(key));
        Board.check(!user.trim().isEmpty() && user.indexOf(':') < 0 && !password.isEmpty()
                && !user.contains("\n") && !password.contains("\n") && !user.contains("\r") && !password.contains("\r"));
        this.url = endpoint.toASCIIString();
        this.user = user.trim();
        this.password = password;
        this.key = key;
        this.automatic = automatic;
        this.unmetered = unmetered;
    }

    private static SecretKey encryptionKey(boolean create) throws Exception {
        KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        if (store.containsAlias(ALIAS)) return (SecretKey) store.getKey(ALIAS, null);
        if (!create) throw new IllegalStateException("Missing key");
        KeyGenerator gen = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore");
        gen.init(new KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return gen.generateKey();
    }

    void save(Context context) throws Exception {
        String plain = new JSONObject().put("url", url).put("user", user).put("password", password)
                .put("key", key).put("auto", automatic).put("unmetered", unmetered).toString();
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE, encryptionKey(true));
        String encrypted = Base64.encodeToString(cipher.getIV(), Base64.NO_WRAP) + "." +
                Base64.encodeToString(cipher.doFinal(plain.getBytes(StandardCharsets.UTF_8)), Base64.NO_WRAP);
        Files.write(context, "account", encrypted);
    }

    static Account load(Context context) throws Exception {
        String data = Files.read(context, "account");
        if (data == null) return null;
        String[] pieces = data.split("\\.", 2);
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.DECRYPT_MODE, encryptionKey(false),
                new GCMParameterSpec(128, Base64.decode(pieces[0], Base64.NO_WRAP)));
        JSONObject o = new JSONObject(new String(cipher.doFinal(Base64.decode(pieces[1], Base64.NO_WRAP)), StandardCharsets.UTF_8));
        return new Account(o.getString("url"), o.getString("user"), o.getString("password"), o.getString("key"),
                o.getBoolean("auto"), o.optBoolean("unmetered"));
    }

    static void forget(Context context) throws Exception {
        KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        if (store.containsAlias(ALIAS)) store.deleteEntry(ALIAS);
        Files.delete(context, "account");
    }
}
