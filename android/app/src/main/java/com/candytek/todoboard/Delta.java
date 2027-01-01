package com.candytek.todoboard;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;

import static com.candytek.todoboard.Board.Row;
import static com.candytek.todoboard.Board.check;

/** The v1 wire format and merge rules are shared with src/sync.cpp. */
final class Delta {
    private static final int MAX_PARTS = 32;
    private static final String HEAD = "head.dtb";

    static final class State {
        Board board = new Board();
        List<String> parts = new ArrayList<>();
        String tag = "";

        String encode(String key) throws JSONException {
            return key + "\n" + tag + "\n" + manifest(parts) + changes(new Board(), board);
        }

        static State decode(String key, String data) throws JSONException {
            State s = new State();
            String[] lines = data.split("\n", 4);
            if (!key.equals(lines[0])) return s;
            check(lines.length == 4 && safeTag(lines[1]));
            s.tag = lines[1];
            s.parts = parseManifest(lines[2] + "\n");
            apply(s.board, lines[3]);
            return s;
        }
    }

    static final class Reply {
        final int code;
        String body = "", tag = "";
        Reply(int code) { this.code = code; }
    }

    static final class Failure extends IOException {
        final int code;
        Failure(int code) { super("WebDAV " + code); this.code = code; }
    }

    interface Http {
        Reply request(String method, String path, String body, String condition) throws IOException;
        default Reply call(String method, String path) throws IOException { return request(method, path, "", ""); }
    }

    static boolean safeTag(String s) {
        if (s.length() > 512 || s.equals("*") || (s.contains(",") && !s.startsWith("\""))) return false;
        for (int i = 0; i < s.length(); i++) if (s.charAt(i) <= 32 || s.charAt(i) >= 127) return false;
        return true;
    }

    private static boolean emptyDefault(Board local) {
        return local.rows.size() == 1 && Arrays.asList("默认工作区", "預設工作區", "Default")
                .contains(local.spaces().get(0).text);
    }

    private static Map<String, String> firstIds(Board local, Board remote) {
        Map<String, String> names = new HashMap<>(), ids = new HashMap<>();
        if (emptyDefault(local)) {
            String id = local.spaces().get(0).id;
            if (!remote.rows.containsKey(id)) ids.put(id, remote.spaces().get(0).id);
            return ids;
        }
        Map<String, List<String>> existing = new HashMap<>();
        for (Row row : remote.inOrder()) {
            if (row.space()) names.put(row.text, row.id);
            else if (!local.rows.containsKey(row.id))
                existing.computeIfAbsent(identity(row), key -> new ArrayList<>()).add(row.id);
        }
        for (Row space : local.spaces()) {
            if (!remote.rows.containsKey(space.id) && names.containsKey(space.text))
                ids.put(space.id, names.get(space.text));
        }
        List<Row> items = local.inOrder();
        for (int i = items.size() - 1; i >= 0; --i) {
            Row row = items.get(i).copy();
            if (row.space() || remote.rows.containsKey(row.id)) continue;
            row.parent = ids.getOrDefault(row.parent, row.parent);
            List<String> matches = existing.get(identity(row));
            if (matches != null && !matches.isEmpty()) ids.put(row.id, matches.remove(matches.size() - 1));
        }
        return ids;
    }

    private static Board remap(Board local, Map<String, String> ids) {
        Board linked = new Board();
        for (Row row : local.rows.values()) {
            String id = ids.getOrDefault(row.id, row.id);
            String parent = ids.getOrDefault(row.parent, row.parent);
            linked.rows.put(id, new Row(id, parent, row.rank, row.flags, row.text));
        }
        return linked;
    }

    static Board rebase(Board sent, Board now, Board published, boolean first) {
        if (sent == now) return published;
        if (!first) return merge(sent, now, published);
        Map<String, String> ids = firstIds(sent, published);
        return merge(remap(sent, ids), remap(now, ids), published);
    }

    private static String identity(Row row) { return row.parent + ":" + row.flags + ":" + row.text; }

    static Board merge(Board base, Board input, Board remote) {
        if (remote.rows.isEmpty()) return input.copy();
        Board local = input;
        if (base.rows.isEmpty()) {
            if (emptyDefault(input)) return remote.copy();
            Map<String, String> ids = firstIds(input, remote);
            local = remap(input, ids);
            for (String id : ids.values()) local.rows.put(id, remote.rows.get(id).copy());
        }
        Board result = remote.copy();
        for (String id : base.rows.keySet()) if (!local.rows.containsKey(id)) result.rows.remove(id);
        for (Row here : local.rows.values()) {
            String id = here.id;
            Row old = base.rows.get(id), there = remote.rows.get(id);
            if (there == null) {
                if (old == null) result.rows.put(id, here.copy());
                continue;
            }
            check(here.space() == there.space() && (old == null || old.space() == here.space()));
            if (here.equals(there) || here.equals(old)) continue;
            if (there.equals(old)) {
                result.rows.put(id, here.copy());
                continue;
            }
            Row out = result.rows.get(id);
            if (old == null || !here.parent.equals(old.parent)) out.parent = here.parent;
            if (old == null || here.rank != old.rank) out.rank = here.rank;
            int changed = old != null ? here.flags ^ old.flags : here.flags;
            out.flags = (out.flags & ~changed) | (here.flags & changed);
            if (!here.text.equals(there.text) && (old == null || !here.text.equals(old.text))) {
                if (!here.space() && (old == null || !there.text.equals(old.text))) {
                    Row copy = new Row(Board.id(), out.parent, out.rank, out.flags, here.text);
                    if (!result.rows.containsValue(copy)) result.rows.put(copy.id, copy);
                } else out.text = here.text;
            }
        }
        if (result.spaces().isEmpty()) {
            Row space = remote.spaces().get(0);
            result.rows.put(space.id, space.copy());
        }
        result.rows.values().removeIf(row -> !row.space() && !result.rows.containsKey(row.parent));
        HashSet<String> names = new HashSet<>();
        for (Row space : result.spaces()) {
            String name = space.text;
            for (int n = 2; !names.add(space.text); n++) space.text = name + " (" + n + ")";
        }
        Map<String, Integer> trashCounts = new HashMap<>();
        List<Row> ordered = result.inOrder();
        for (int i = ordered.size() - 1; i >= 0; --i) {
            Row row = ordered.get(i);
            if (row.has(Board.TRASH) && trashCounts.merge(row.parent, 1, Integer::sum) > 20)
                result.rows.remove(row.id);
        }
        result.validate();
        return result;
    }

    private static boolean boundary(byte[] text, int position) {
        return position == text.length || (text[position] & 0xc0) != 0x80;
    }

    // The Windows client counts UTF-8 bytes. Keep both ends on character boundaries.
    private static boolean splice(JSONArray entry, String before, String after) {
        byte[] b = after.getBytes(StandardCharsets.UTF_8);
        if (b.length < 128) return false;
        byte[] a = before.getBytes(StandardCharsets.UTF_8);
        int n = Math.min(a.length, b.length), left = 0, right = 0;
        while (left < n && a[left] == b[left]) left++;
        while (left > 0 && !boundary(a, left)) left--;
        while (right < n - left && a[a.length - right - 1] == b[b.length - right - 1]) right++;
        while (right > 0 && !boundary(a, a.length - right)) right--;
        if (left + right < 80) return false;
        entry.put(left).put(a.length - left - right)
                .put(new String(b, left, b.length - left - right, StandardCharsets.UTF_8));
        return true;
    }

    static String changes(Board before, Board after) throws JSONException {
        JSONArray put = new JSONArray(), remove = new JSONArray(), edit = new JSONArray(), splices = new JSONArray();
        for (Row r : after.rows.values()) {
            Row old = before.rows.get(r.id);
            if (r.equals(old)) continue;
            JSONArray entry = new JSONArray().put(r.id).put(r.flags);
            if (old == null || (!r.text.equals(old.text) && !splice(entry, old.text, r.text))) {
                put.put(new JSONArray().put(r.id).put(r.parent).put(r.rank).put(r.flags).put(r.text));
            } else {
                if (r.rank != old.rank || !r.parent.equals(old.parent)) entry.put(r.rank);
                if (!r.parent.equals(old.parent)) entry.put(r.parent);
                (r.text.equals(old.text) ? edit : splices).put(entry);
            }
        }
        for (String id : before.rows.keySet()) if (!after.rows.containsKey(id)) remove.put(id);
        JSONObject document = new JSONObject().put("v", 1);
        if (put.length() > 0) document.put("put", put);
        if (remove.length() > 0) document.put("remove", remove);
        if (edit.length() > 0) document.put("edit", edit);
        if (splices.length() > 0) document.put("splice", splices);
        if (document.length() == 1) return "";
        String body = document.toString();
        check(body.getBytes(StandardCharsets.UTF_8).length <= Board.MAX_BLOCK);
        return body;
    }

    static void apply(Board data, String body) throws JSONException {
        JSONObject root = DataJson.read(body);
        check(Integer.valueOf(1).equals(root.get("v")));
        java.util.Iterator<String> keys = root.keys();
        while (keys.hasNext()) check(Arrays.asList("v", "remove", "put", "edit", "splice").contains(keys.next()));
        JSONArray remove = root.has("remove") ? root.getJSONArray("remove") : new JSONArray();
        JSONArray put = root.has("put") ? root.getJSONArray("put") : new JSONArray();
        HashSet<String> touched = new HashSet<>();
        for (int i = 0; i < remove.length(); i++) {
            String id = remove.getString(i);
            check(Board.validId(id) && touched.add(id) && data.rows.remove(id) != null);
        }
        for (int i = 0; i < put.length(); ++i) {
            JSONArray a = put.getJSONArray(i);
            check(a.length() == 5 && a.get(0) instanceof String && a.get(1) instanceof String
                    && (a.get(2) instanceof Long || a.get(2) instanceof Integer)
                    && a.get(3) instanceof Integer && a.get(4) instanceof String);
            String id = a.getString(0);
            check(Board.validId(id) && touched.add(id));
            data.rows.put(id, new Row(id, a.getString(1), a.getLong(2), a.getInt(3), a.getString(4)));
        }
        for (String op : new String[]{"edit", "splice"}) {
            if (!root.has(op)) continue;
            JSONArray entries = root.getJSONArray(op);
            int fixed = op.equals("edit") ? 2 : 5;
            for (int i = 0; i < entries.length(); ++i) {
                JSONArray a = entries.getJSONArray(i);
                check(a.length() >= fixed && a.length() <= fixed + 2 &&
                        a.get(0) instanceof String && a.get(1) instanceof Integer);
                String id = a.getString(0);
                Row row = data.rows.get(id);
                check(row != null && touched.add(id));
                row.flags = a.getInt(1);
                if (fixed == 5) {
                    check(a.get(2) instanceof Integer && a.get(3) instanceof Integer && a.get(4) instanceof String);
                    byte[] old = row.text.getBytes(StandardCharsets.UTF_8);
                    int start = a.getInt(2), cut = a.getInt(3);
                    check(start >= 0 && start <= old.length && cut >= 0 && cut <= old.length - start
                            && boundary(old, start) && boundary(old, start + cut));
                    row.text = new String(old, 0, start, StandardCharsets.UTF_8) + a.getString(4) +
                            new String(old, start + cut, old.length - start - cut, StandardCharsets.UTF_8);
                }
                if (a.length() > fixed) {
                    check(a.get(fixed) instanceof Long || a.get(fixed) instanceof Integer);
                    row.rank = a.getLong(fixed);
                }
                if (a.length() == fixed + 2) {
                    check(a.get(fixed + 1) instanceof String);
                    row.parent = a.getString(fixed + 1);
                }
            }
        }
        check(!touched.isEmpty());
        data.validate();
    }

    static String manifest(List<String> parts) { return "DTB1 " + String.join(" ", parts) + "\n"; }

    static List<String> parseManifest(String text) {
        check(text.length() <= 2048 && text.startsWith("DTB1 ") && text.endsWith("\n"));
        List<String> parts = new ArrayList<>(Arrays.asList(text.substring(5, text.length() - 1).split(" ", -1)));
        check(!parts.isEmpty() && parts.size() <= MAX_PARTS && new HashSet<>(parts).size() == parts.size());
        for (String id : parts) check(Board.validId(id));
        return parts;
    }

    private static String folder(List<String> parts) { return "dtb-" + parts.get(0) + "/"; }

    private static String path(List<String> parts, int i) {
        return folder(parts) + (i == 0 ? "base" : parts.get(i)) + ".json";
    }

    private static void expect(Reply reply) throws Failure {
        if (reply.code != 200 && reply.code != 201 && reply.code != 204) throw new Failure(reply.code);
    }

    private static void cleanup(Http http, String name) {
        try { http.call("DELETE", name); } catch (IOException ignored) { }
    }

    static State sync(Http http, State cache, Board local) throws IOException, JSONException {
        local.validate();
        for (int attempt = 0; attempt < 4; attempt++) {
            Reply response = http.request("GET", HEAD, "", attempt == 0 ? cache.tag : "");
            State current = new State();
            if (response.code == 404 || response.code == 409) {
                if (!cache.parts.isEmpty()) throw new Failure(response.code);
                Reply dir = http.call("MKCOL", "");
                if (dir.code != 405) expect(dir);
                // Nutstore uses 409 when the top-level collection is absent.
                if (response.code == 409) response = http.call("GET", HEAD);
            }
            boolean first = response.code == 404;
            if (response.code == 304) {
                check(attempt == 0 && !cache.tag.isEmpty() && !cache.parts.isEmpty());
                current = cache;
            } else if (!first) {
                expect(response);
                current.parts = parseManifest(response.body);
                current.tag = response.tag;
                int start = 0;
                if (!cache.parts.isEmpty() && current.parts.get(0).equals(cache.parts.get(0))) {
                    // An existing generation can only grow. Refuse a stale or forked history.
                    check(current.parts.size() >= cache.parts.size()
                            && current.parts.subList(0, cache.parts.size()).equals(cache.parts));
                    start = cache.parts.size();
                    current.board = cache.board.copy();
                }
                boolean obsolete = false;
                for (int i = start; i < current.parts.size(); i++) {
                    Reply block = http.call("GET", path(current.parts, i));
                    if (block.code == 404) { obsolete = true; break; }
                    expect(block);
                    apply(current.board, block.body);
                }
                if (obsolete) continue;
            }
            Board rows = merge(cache.board, local, current.board);
            if (rows.rows.equals(current.board.rows)) return current;
            if (!first && (current.tag.isEmpty() || current.tag.startsWith("W/"))) throw new Failure(428);
            boolean compact = current.parts.size() >= MAX_PARTS;
            State next = new State();
            next.board = rows;
            if (!compact) next.parts.addAll(current.parts);
            next.parts.add(Board.id());
            String body = changes(compact ? new Board() : current.board, rows);
            boolean newFolder = next.parts.size() == 1;
            if (newFolder) expect(http.call("MKCOL", folder(next.parts)));
            String block = path(next.parts, next.parts.size() - 1);
            expect(http.request("PUT", block, body, ""));
            Reply published;
            if (first) {
                String staging = "init-" + next.parts.get(0) + ".dtb";
                expect(http.request("PUT", staging, manifest(next.parts), ""));
                published = http.request("MOVE", staging, "", HEAD);
                if (published.code == 409 || published.code == 412) cleanup(http, staging);
                published.tag = "";
            } else published = http.request("PUT", HEAD, manifest(next.parts), current.tag);
            if (published.code == 409 || published.code == 412) {
                cleanup(http, newFolder ? folder(next.parts) : block);
                continue;
            }
            expect(published);
            next.tag = published.tag;
            if (compact) cleanup(http, folder(current.parts));
            return next;
        }
        throw new Failure(409);
    }
}
