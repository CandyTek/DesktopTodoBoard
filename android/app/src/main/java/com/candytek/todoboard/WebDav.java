package com.candytek.todoboard;

import android.util.Base64;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.function.BooleanSupplier;

import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;

final class WebDav implements Delta.Http {
    private final Account account;
    private final BooleanSupplier permitted;
    private final String auth;
    long sent, received;
    int requests;

    WebDav(Account account, BooleanSupplier permitted) {
        this.account = account;
        this.permitted = permitted;
        auth = "Basic " + Base64.encodeToString((account.user + ":" + account.password)
                .getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP);
    }

    @Override public Delta.Reply request(String method, String path, String body, String condition) throws IOException {
        if (Thread.currentThread().isInterrupted() || !permitted.getAsBoolean()) throw new IOException("Stopped");
        URL target = new URL(account.url + path);
        ++requests;
        if (method.equals("MKCOL") || method.equals("MOVE")) return extension(method, target, condition);
        HttpsURLConnection connection = (HttpsURLConnection) target.openConnection();
        try {
            connection.setInstanceFollowRedirects(false);
            connection.setUseCaches(false);
            connection.setConnectTimeout(8000);
            connection.setReadTimeout(18000);
            connection.setRequestMethod(method);
            connection.setRequestProperty("Authorization", auth);
            connection.setRequestProperty("Cache-Control", "no-cache");
            connection.setRequestProperty("Accept-Encoding", "identity");
            if (!condition.isEmpty()) {
                Board.check(Delta.safeTag(condition));
                connection.setRequestProperty(method.equals("GET") ? "If-None-Match" : "If-Match", condition);
            }
            if (method.equals("PUT")) {
                byte[] bytes = body.getBytes(StandardCharsets.UTF_8);
                connection.setDoOutput(true);
                connection.setFixedLengthStreamingMode(bytes.length);
                connection.setRequestProperty("Content-Type", "application/octet-stream");
                try (OutputStream out = connection.getOutputStream()) { out.write(bytes); }
                sent += bytes.length;
            }
            Delta.Reply reply = new Delta.Reply(connection.getResponseCode());
            String tag = connection.getHeaderField("ETag");
            if (tag != null) {
                Board.check(Delta.safeTag(tag));
                reply.tag = tag;
            }
            if (reply.code == 200 && method.equals("GET")) {
                try (InputStream in = connection.getInputStream()) {
                    byte[] data = Files.bytes(in, path.equals("head.dtb") ? 2048 : Board.MAX_BLOCK);
                    received += data.length;
                    reply.body = Files.decode(data);
                }
            }
            return reply;
        } finally {
            connection.disconnect();
        }
    }

    // Android's HttpURLConnection rejects DAV verbs. These two bodyless requests
    // use the platform TLS trust store and HTTPS hostname verification as well.
    private Delta.Reply extension(String method, URL url, String destination) throws IOException {
        int port = url.getPort() < 0 ? 443 : url.getPort();
        String headers = method + " " + url.getFile() + " HTTP/1.1\r\nHost: " + url.getAuthority()
                + "\r\nAuthorization: " + auth + "\r\nUser-Agent: DesktopTodoBoard/1.2\r\n"
                + (method.equals("MOVE") ? "Overwrite: F\r\nDestination: " + account.url + destination + "\r\n" : "")
                + "Content-Length: 0\r\nConnection: close\r\n\r\n";
        try (Socket tcp = new Socket()) {
            tcp.connect(new InetSocketAddress(url.getHost(), port), 8000);
            SSLSocketFactory factory = HttpsURLConnection.getDefaultSSLSocketFactory();
            try (SSLSocket ssl = (SSLSocket) factory.createSocket(tcp, url.getHost(), port, true)) {
                ssl.setSoTimeout(18000);
                SSLParameters parameters = ssl.getSSLParameters();
                parameters.setEndpointIdentificationAlgorithm("HTTPS");
                ssl.setSSLParameters(parameters);
                ssl.startHandshake();
                OutputStream out = ssl.getOutputStream();
                out.write(headers.getBytes(StandardCharsets.US_ASCII));
                out.flush();
                InputStream in = ssl.getInputStream();
                StringBuilder line = new StringBuilder();
                for (int i = 0; i < 1024; ++i) {
                    int b = in.read();
                    if (b < 0) throw new IOException("Missing status");
                    if (b == '\n') break;
                    line.append((char) b);
                }
                String status = line.toString().trim();
                if (!status.matches("HTTP/1\\.[01] [0-9]{3}( .*)?")) throw new IOException("Invalid DAV status");
                return new Delta.Reply(Integer.parseInt(status.substring(9, 12)));
            }
        }
    }
}
