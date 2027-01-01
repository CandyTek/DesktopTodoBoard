package com.candytek.todoboard;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.TreeMap;
import java.util.UUID;

/** Device-independent board. Workspace, task and trash order are separate sequences. */
final class Board {
    static final int DONE = 1, LATER = 2, PIN = 4, TRASH = 8;
    static final long STEP = 1048576L, LIMIT = 9000000000000000L;
    static final int MAX_BLOCK = 32 * 1024 * 1024;

    static final class Row {
        final String id;
        String parent, text;
        long rank;
        int flags;

        Row(String id, String parent, long rank, int flags, String text) {
            this.id = id;
            this.parent = parent;
            this.rank = rank;
            this.flags = flags;
            this.text = text;
        }

        Row copy() { return new Row(id, parent, rank, flags, text); }
        boolean space() { return "-".equals(parent); }
        boolean has(int bits) { return (flags & bits) != 0; }
        int group() { return has(DONE) ? 3 : has(PIN) ? 0 : has(LATER) ? 2 : 1; }

        @Override public boolean equals(Object other) {
            if (!(other instanceof Row)) return false;
            Row r = (Row) other;
            return flags == r.flags && rank == r.rank && parent.equals(r.parent) && text.equals(r.text);
        }

        @Override public int hashCode() { return Objects.hash(parent, text, rank, flags); }
    }

    final Map<String, Row> rows = new TreeMap<>();
    private static final Comparator<Row> ORDER = Comparator.comparingLong((Row r) -> r.rank).thenComparing(r -> r.id);

    static String id() { return UUID.randomUUID().toString().replace("-", ""); }

    static boolean validId(String s) {
        if (s == null || s.length() != 32) return false;
        for (int i = 0; i < 32; i++) {
            char c = s.charAt(i);
            if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f')) return false;
        }
        return true;
    }

    static void check(boolean valid) {
        if (!valid) throw new IllegalArgumentException("Invalid board data");
    }

    Board copy() {
        Board copy = new Board();
        for (Row r : rows.values()) copy.rows.put(r.id, r.copy());
        return copy;
    }

    void validate() {
        check(rows.size() <= 100000);
        HashSet<String> names = new HashSet<>();
        long size = 0;
        for (Row r : rows.values()) {
            check(validId(r.id) && r.flags >= 0 && r.flags <= 15 && r.rank >= -LIMIT && r.rank <= LIMIT);
            for (int i = 0; i < r.text.length(); ++i) {
                char ch = r.text.charAt(i);
                if (Character.isSurrogate(ch)) {
                    check(i + 1 < r.text.length() && Character.isSurrogatePair(ch, r.text.charAt(i + 1)));
                    i++;
                    size += 4;
                } else size += ch < 128 ? 1 : ch < 2048 ? 2 : 3;
            }
            check(size <= MAX_BLOCK && !r.text.trim().isEmpty() && r.text.indexOf('\0') < 0 && r.text.indexOf('\r') < 0);
            if (r.space()) {
                check(r.flags == 0 && r.text.equals(r.text.trim()) && names.add(r.text)
                        && r.text.indexOf('\n') < 0 && r.text.indexOf('\t') < 0);
            } else check(isSpace(r.parent));
        }
        check(!names.isEmpty());
    }

    boolean isSpace(String id) { return id != null && rows.containsKey(id) && rows.get(id).space(); }
    String resolve(String id) { return isSpace(id) ? id : spaces().get(0).id; }
    Row task(String id) {
        Row row = id == null ? null : rows.get(id);
        return row == null || row.space() ? null : row;
    }

    List<Row> spaces() { return ordered("-", false); }

    List<Row> inOrder() {
        List<Row> all = new ArrayList<>(rows.values());
        all.sort(ORDER);
        return all;
    }

    List<Row> ordered(String parent, boolean trash) {
        List<Row> out = new ArrayList<>();
        for (Row row : rows.values()) {
            if (parent.equals(row.parent) && row.has(TRASH) == trash) out.add(row);
        }
        out.sort(ORDER);
        return out;
    }

    List<Row> tasks(String space) {
        List<Row> out = ordered(space, false);
        out.sort(Comparator.comparingInt(Row::group));
        return out;
    }

    private long next(String parent, boolean trash) {
        List<Row> list = ordered(parent, trash);
        if (list.isEmpty()) return STEP;
        if (list.get(list.size() - 1).rank > LIMIT - STEP) renumber(list);
        return list.get(list.size() - 1).rank + STEP;
    }

    private static void renumber(List<Row> list) {
        long rank = 0;
        for (Row row : list) row.rank = rank += STEP;
    }

    Row add(String parent, String text, int flags) {
        Row row = new Row(id(), parent, next(parent, (flags & TRASH) != 0), flags, text.trim());
        rows.put(row.id, row);
        return row;
    }

    void deleteSpace(String id) {
        check(isSpace(id) && spaces().size() > 1);
        rows.values().removeIf(row -> id.equals(row.id) || id.equals(row.parent));
    }

    void trash(Row row, boolean deleted) {
        if (row.has(TRASH) == deleted) return;
        row.rank = next(row.parent, deleted);
        row.flags ^= TRASH;
        if (deleted) prune(row.parent);
    }

    void prune(String parent) {
        List<Row> trash = ordered(parent, true);
        for (int i = 0; i < trash.size() - 20; i++) rows.remove(trash.get(i).id);
    }

    void transfer(Row row, String target) {
        check(isSpace(target));
        if (target.equals(row.parent)) return;
        row.rank = next(target, row.has(TRASH));
        row.parent = target;
    }

    void move(Row row, int direction) {
        List<Row> list = tasks(row.parent);
        int index = -1;
        for (int i = 0; i < list.size(); ++i) if (list.get(i).id.equals(row.id)) index = i;
        int other = index + direction;
        if (index < 0 || other < 0 || other >= list.size() || list.get(other).group() != row.group()) return;
        place(row.id, list.get(other).id, direction > 0);
    }

    // Normally only the dragged row needs a new position in the sync patch.
    void place(String source, String target, boolean after) {
        Row row = task(source), anchor = task(target);
        if (row == null || anchor == null || row == anchor || row.has(TRASH) || anchor.has(TRASH)
                || !row.parent.equals(anchor.parent) || row.group() != anchor.group()) return;
        List<Row> order = ordered(row.parent, false);
        order.removeIf(item -> item.id.equals(source));
        int index = 0;
        while (!order.get(index).id.equals(target)) index++;
        if (after) index++;
        long left = index == 0 ? order.get(0).rank - 2 * STEP : order.get(index - 1).rank;
        long right = index == order.size() ? left + 2 * STEP : order.get(index).rank;
        if (row.rank > left && row.rank < right) return;
        long middle = left + (right - left) / 2;
        if (middle > left && middle < right && middle >= -LIMIT && middle <= LIMIT) row.rank = middle;
        else {
            order.add(index, row);
            renumber(order);
        }
    }

    String encode() throws JSONException { return encode(true); }

    // Exports use array order, just like board.json on Windows. Only the
    // private on-device file needs sparse ranks for the next sync.
    String encode(boolean keepRanks) throws JSONException {
        JSONArray workspaces = new JSONArray();
        Map<String, JSONObject> byId = new HashMap<>();
        for (Row space : spaces()) {
            JSONObject entry = new JSONObject().put("id", space.id).put("name", space.text);
            if (keepRanks) entry.put("rank", space.rank);
            entry.put("tasks", new JSONArray()).put("trash", new JSONArray());
            byId.put(space.id, entry);
            workspaces.put(entry);
        }
        for (Row row : inOrder()) {
            if (row.space()) continue;
            JSONObject item = new JSONObject().put("id", row.id).put("text", row.text).put("done", row.has(DONE))
                    .put("unplanned", row.has(LATER)).put("pinned", row.has(PIN));
            if (keepRanks) item.put("rank", row.rank);
            byId.get(row.parent).getJSONArray(row.has(TRASH) ? "trash" : "tasks").put(item);
        }
        return new JSONObject().put("version", 1).put("workspaces", workspaces).toString(2) + "\n";
    }

    /** Import as separate workspaces. Existing rows, even with identical IDs, are never overwritten. */
    String importCopy(Board source) {
        check(rows.size() + source.rows.size() <= 100000);
        HashSet<String> names = new HashSet<>();
        List<Row> old = spaces();
        for (Row row : old) names.add(row.text);
        List<Row> incoming = source.spaces();
        long rank = old.get(old.size() - 1).rank;
        if (rank > LIMIT - STEP * incoming.size()) {
            renumber(old);
            rank = old.get(old.size() - 1).rank;
        }
        Map<String, String> parents = new HashMap<>();
        for (Row space : incoming) {
            String name = space.text;
            for (int n = 2; !names.add(name); n++) name = space.text + " (" + n + ")";
            String id = id();
            parents.put(space.id, id);
            insert(new Row(id, "-", rank += STEP, 0, name));
        }
        long taskRank = 0;
        for (Row row : source.inOrder()) {
            if (!row.space()) insert(new Row(id(), parents.get(row.parent), taskRank += STEP, row.flags, row.text));
        }
        return parents.get(incoming.get(0).id);
    }

    private void insert(Row row) {
        check(rows.put(row.id, row) == null);
    }

    static Board decode(String json) throws JSONException {
        JSONObject root = DataJson.read(json);
        check(Integer.valueOf(1).equals(root.get("version")));
        Board result = new Board();
        JSONArray spaces = root.getJSONArray("workspaces");
        for (int i = 0; i < spaces.length(); ++i) {
            JSONObject item = spaces.getJSONObject(i);
            Row space = new Row(item.has("id") ? DataJson.text(item, "id") : id(), "-", DataJson.rank(item, STEP * (i + 1)),
                    0, DataJson.text(item, "name"));
            result.insert(space);
            for (boolean deleted : new boolean[]{false, true}) {
                if (deleted && !item.has("trash")) continue;
                JSONArray tasks = item.getJSONArray(deleted ? "trash" : "tasks");
                for (int n = 0; n < tasks.length(); ++n) {
                    JSONObject task = tasks.getJSONObject(n);
                    int flags = (deleted ? TRASH : 0) | (DataJson.flag(task, "done") ? DONE : 0)
                            | (DataJson.flag(task, "unplanned") ? LATER : 0) | (DataJson.flag(task, "pinned") ? PIN : 0);
                    result.insert(new Row(task.has("id") ? DataJson.text(task, "id") : id(), space.id,
                            DataJson.rank(task, STEP * (n + 1)), flags, DataJson.text(task, "text").replace("\r\n", "\n")));
                }
            }
        }
        result.validate();
        return result;
    }
}
