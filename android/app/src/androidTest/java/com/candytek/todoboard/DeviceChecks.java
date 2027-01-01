package com.candytek.todoboard;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Bundle;
import android.view.ContextThemeWrapper;
import android.view.LayoutInflater;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.RemoteViews;

import com.rc.updater.Updater;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.atomic.AtomicReference;

import static com.candytek.todoboard.Board.Row;
import static com.candytek.todoboard.Board.check;

/** SDK-only instrumentation. Does not log in, publish data or modify the user's tasks. */
public final class DeviceChecks extends Instrumentation {
    private boolean render;

    @Override public void onCreate(Bundle args) {
        super.onCreate(args);
        render = args != null && "true".equals(args.getString("previews"));
        start();
    }

    @Override public void onStart() {
        Bundle result = new Bundle();
        try {
            Board sample = model();
            sync(sample);
            updater();
            previews(GalleryActivity.example(getTargetContext()));
            result.putString("checks", "local JSON, editing, merge, DAV, widgets, RC updater OK");
            finish(Activity.RESULT_OK, result);
        } catch (Throwable error) {
            result.putString("failure", error.getClass().getSimpleName() + " at " + error.getStackTrace()[0]);
            for (StackTraceElement frame : error.getStackTrace()) {
                if (frame.getClassName().equals(getClass().getName())) {
                    result.putString("where", frame.toString());
                    break;
                }
            }
            finish(Activity.RESULT_CANCELED, result);
        }
    }

    private void updater() throws Exception {
        Context c = getTargetContext();
        PackageInfo app = c.getPackageManager().getPackageInfo(c.getPackageName(), PackageManager.GET_META_DATA);
        Bundle metadata = app.applicationInfo.metaData;
        check("lite".equals(metadata.getString("com.rc.updater.edition")));
        check("universal".equals(metadata.getString("com.rc.updater.abi")));
        check(Updater.installed(c).contains(app.versionName));
        check(Updater.installed(c).contains(c.getString(R.string.universal_edition)));
        for (String text : new String[]{"LICENSE", "NOTICE"}) {
            try (InputStream asset = c.getAssets().open("rc-updater/" + text)) {
                check(asset.read() != -1);
            }
        }
    }

    private Board model() throws Exception {
        Board sample = new Board();
        String work = sample.add("-", "工作", 0).id;
        String home = sample.add("-", "生活", 0).id;
        Row row = sample.add(work, "测试 🚀\n第二行", Board.PIN | Board.LATER);
        sample.add(work, "测试 🚀\n第二行", Board.PIN | Board.LATER);
        sample.add(work, "已完成", Board.DONE);
        sample.move(row, 1);
        check(sample.tasks(work).get(1) == row);
        String neighbor = sample.tasks(work).get(0).id;
        long rank = sample.task(neighbor).rank;
        sample.place(row.id, neighbor, false);
        check(sample.tasks(work).get(0).id.equals(row.id) && sample.task(neighbor).rank == rank);
        Board same = sample.copy();
        sample.place(row.id, sample.tasks(work).get(2).id, true);
        check(sample.rows.equals(same.rows));
        check(row.group() == 0);
        row.flags ^= Board.DONE;
        check(row.group() == 3);
        sample.trash(row, true);
        check(sample.ordered(work, true).size() == 1);
        sample.trash(row, false);
        sample.transfer(row, home);
        check(row.has(Board.PIN) && row.has(Board.LATER) && row.has(Board.DONE));
        for (int i = 0; i < 25; ++i) sample.trash(sample.add(home, "record " + i, 0), true);
        check(sample.ordered(home, true).size() == 20);
        check(Board.decode(sample.encode()).rows.equals(sample.rows));
        String backup = sample.encode(false);
        check(!backup.contains("\"rank\""));
        Board restored = sample.copy();
        String imported = restored.importCopy(Board.decode(backup));
        restored.validate();
        check(restored.rows.size() == sample.rows.size() * 2);
        check(restored.rows.get(imported).text.equals("工作 (2)"));
        check(!restored.tasks(imported).get(0).id.equals(sample.tasks(work).get(0).id));
        for (String invalid : new String[]{backup + "true", backup.replaceFirst("true", "\"true\""),
                backup.replaceFirst("\"version\"", "\"version\": 1, \"version\""),
                backup.replaceFirst("生活", "工作"), backup.replaceFirst("生活", "\udfff")}) {
            try {
                Board.decode(invalid);
                throw new AssertionError("invalid backup");
            } catch (IllegalArgumentException | org.json.JSONException expected) { }
        }
        Board fromDesktop = Board.decode("{\"version\":1,\"workspaces\":[{\"name\":\"本地\","
                + "\"tasks\":[{\"text\":\"测试\",\"done\":true}]}]}");
        check(fromDesktop.tasks(fromDesktop.resolve(null)).get(0).has(Board.DONE));
        Board initial = new Board();
        String first = initial.add("-", "默认工作区", 0).id;
        Board during = initial.copy();
        String added = during.add(first, "added during first sync", 0).id;
        Board merged = Delta.rebase(initial, during, sample, true);
        check(merged.task(added).parent.equals(work) && merged.rows.size() == sample.rows.size() + 1);
        return sample;
    }

    private void sync(Board sample) throws Exception {
        Account blocked = new Account("https://example.invalid/test/", "test", "placeholder", Board.id(), true, true);
        WebDav off = new WebDav(blocked, () -> false);
        try {
            off.call("GET", "head.dtb");
            throw new AssertionError("Network constraint bypassed");
        } catch (java.io.IOException expected) { check(off.requests == 0); }
        MemoryHttp http = new MemoryHttp();
        http.missingRoot = true;
        Delta.State a = Delta.sync(http, new Delta.State(), sample);
        check(!http.missingRoot && http.requests == 7);
        http.missingRoot = true;
        try {
            Delta.sync(http, a, sample);
            throw new AssertionError("reset an existing remote history");
        } catch (Delta.Failure expected) { check(expected.code == 409 && http.missingRoot); }
        http.missingRoot = false;
        Delta.State b = Delta.sync(http, new Delta.State(), sample.copy());
        check(a.board.rows.equals(b.board.rows));
        String key = Board.id();
        check(Delta.State.decode(key, a.encode(key)).board.rows.equals(a.board.rows));
        http.bytes = 0;
        http.requests = 0;
        b = Delta.sync(http, b, b.board);
        check(http.bytes == 0 && http.requests == 1);
        String task = sample.tasks(sample.resolve(null)).get(0).id;
        Board change = a.board.copy();
        change.task(task).flags ^= Board.DONE;
        String delta = Delta.changes(a.board, change);
        check(delta.length() < 64 && !delta.contains(change.task(task).text));
        Board before = sample.copy();
        String pad = new String(new char[4096]).replace('\0', 'x');
        before.task(task).text = "表" + pad + "🚀\n上海" + pad;
        for (String text : new String[]{"表" + pad + "🚁\n北京" + pad, "前" + pad, pad + "后", pad,
                pad + "🚁" + pad, "表" + pad + "🚀\n上涂" + pad}) {
            Board after = before.copy();
            Row row = after.task(task);
            row.text = text;
            row.flags ^= Board.DONE;
            row.rank += 123;
            String fragment = Delta.changes(before, after);
            Board rebuilt = before.copy();
            Delta.apply(rebuilt, fragment);
            check(rebuilt.rows.equals(after.rows));
            if (text.contains("北京")) check(fragment.contains("splice") && fragment.length() < 128);
        }
        for (String position : new String[]{"1,0", "0,1", "0,90000", "-1,0", "90000,0"}) {
            try {
                Delta.apply(before.copy(), "{\"v\":1,\"splice\":[[\"" + task + "\",0," + position + ",\"X\"]]}");
                throw new AssertionError("Invalid UTF-8 offset");
            } catch (IllegalArgumentException expected) { }
        }
        a = Delta.sync(http, a, change);
        String latest = http.files.put("head.dtb", Delta.manifest(b.parts));
        try {
            Delta.sync(http, a, a.board);
            throw new AssertionError("obsolete generation accepted");
        } catch (IllegalArgumentException expected) { }
        http.files.put("head.dtb", latest);
        change = b.board.copy();
        change.task(task).text = "phone";
        b = Delta.sync(http, b, change);
        check(b.board.task(task).has(Board.DONE));
        change = a.board.copy();
        change.task(task).text = "desktop";
        http.rejectNext = true;
        a = Delta.sync(http, a, change);
        check(a.board.rows.size() == sample.rows.size() + 1);
        for (int i = 0; i < 34; i++) {
            Board next = a.board.copy();
            next.task(task).flags ^= Board.PIN;
            a = Delta.sync(http, a, next);
        }
        b = Delta.sync(http, b, b.board);
        check(a.board.rows.equals(b.board.rows) && http.files.size() == a.parts.size() + 1);
        try {
            Delta.parseManifest("DTB1 ../../secrets\n");
            throw new AssertionError("unsafe path");
        } catch (IllegalArgumentException expected) { }
        try {
            Delta.apply(new Board(), "{\"v\":1,\"remove\":[\"bad\"]}");
            throw new AssertionError("bad block");
        } catch (IllegalArgumentException expected) { }
    }

    private void previews(Board sample) throws Exception {
        AtomicReference<Exception> failure = new AtomicReference<>();
        runOnMainSync(() -> {
            try {
                Context c = getTargetContext();
                FrameLayout root = new FrameLayout(c);
                Bitmap gallery = render ? Bitmap.createBitmap(Ui.dp(c, 352), Ui.dp(c, 626), Bitmap.Config.ARGB_8888) : null;
                Canvas sheet = render ? new Canvas(gallery) : null;
                if (render) sheet.drawColor(c.getColor(R.color.background));
                int y = 13;
                for (Widgets.Kind kind : Widgets.Kind.values()) {
                    RemoteViews views = Widgets.build(c, kind, 0, sample, sample.resolve(null), true);
                    View preview = views.apply(c, root);
                    check(preview != null);
                    if (render) {
                        render(c, kind, preview);
                        sheet.save();
                        sheet.translate((gallery.getWidth() - preview.getWidth()) / 2f, Ui.dp(c, y));
                        preview.draw(sheet);
                        sheet.restore();
                        y += kind.height + 10;
                    }
                    check(new RemoteViews(c.getPackageName(), kind.layout).apply(c, root) != null);
                }
                if (render) png(c, gallery, "widgets.png");
                for (int layout : new int[]{R.layout.widget_task, R.layout.widget_progress_wide, R.layout.widget_capture_wide})
                    check(new RemoteViews(c.getPackageName(), layout).apply(c, root) != null);
                for (Locale language : new Locale[]{Locale.US, Locale.SIMPLIFIED_CHINESE, Locale.TAIWAN}) {
                    for (int night : new int[]{Configuration.UI_MODE_NIGHT_YES, Configuration.UI_MODE_NIGHT_NO}) {
                        measureVariants(c, language, night);
                    }
                }
            } catch (Exception error) { failure.set(error); }
        });
        if (failure.get() != null) throw failure.get();
    }

    private static void measureVariants(Context base, Locale locale, int night) {
        Configuration config = new Configuration(base.getResources().getConfiguration());
        config.setLocale(locale);
        config.uiMode = (config.uiMode & ~Configuration.UI_MODE_NIGHT_MASK) | night;
        config.fontScale = 1.15f;
        Context c = new ContextThemeWrapper(base.createConfigurationContext(config), R.style.AppTheme);
        Board example = GalleryActivity.example(c);
        check(c.getString(R.string.default_space).equals(locale.equals(Locale.TAIWAN) ? "預設工作區" :
                locale.equals(Locale.US) ? "Default" : "默认工作区"));
        FrameLayout root = new FrameLayout(c);
        for (int layout : new int[]{R.layout.main, R.layout.sync, R.layout.gallery, R.layout.editor, R.layout.updates}) {
            View v = LayoutInflater.from(c).inflate(layout, root, false);
            place(v, Ui.dp(c, 320), Ui.dp(c, 560));
            if (layout == R.layout.main) check(v.findViewById(R.id.add).getHeight() > 0);
            if (layout == R.layout.updates) {
                check(v.findViewById(R.id.check_updates).getHeight() >= Ui.dp(c, 48));
                check(v.findViewById(R.id.weekly).getWidth() > 0);
            }
        }
        for (Widgets.Kind kind : Widgets.Kind.values()) {
            for (boolean narrow : new boolean[]{true, false}) {
                int w = narrow ? (kind == Widgets.Kind.PROGRESS ? 98 : 190) : 440;
                int h = narrow ? (kind == Widgets.Kind.CAPTURE ? 42 : 106) : kind.height;
                View v = Widgets.build(c, kind, 0, example, example.resolve(null), true, w, h).apply(c, root);
                place(v, Ui.dp(c, w), Ui.dp(c, h));
                if (kind == Widgets.Kind.FOCUS) {
                    check(v.findViewById(R.id.w_text).getHeight() > 0);
                    check(v.findViewById(R.id.w_complete).getWidth() >= Ui.dp(c, 44));
                }
                if (kind == Widgets.Kind.PROGRESS) check(v.findViewById(R.id.w_ring).getHeight() >= Ui.dp(c, 40));
                if (kind == Widgets.Kind.CAPTURE) check(v.findViewById(R.id.w_space).getWidth() > 0);
            }
        }
    }

    private static void place(View v, int width, int height) {
        v.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        v.layout(0, 0, width, height);
    }

    /** Optional -e previews true generates launcher previews from the actual RemoteViews. */
    private static void render(Context context, Widgets.Kind kind, View view) throws Exception {
        int width = Ui.dp(context, kind == Widgets.Kind.PROGRESS ? 156 : 320);
        int height = Ui.dp(context, kind.height);
        place(view, width, height);
        Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        view.draw(new Canvas(bitmap));
        png(context, bitmap, "preview_" + kind.name().toLowerCase(Locale.ROOT) + ".png");
    }

    private static void png(Context context, Bitmap bitmap, String name) throws Exception {
        try (FileOutputStream out = new FileOutputStream(new File(context.getCacheDir(), name))) {
            check(bitmap.compress(Bitmap.CompressFormat.PNG, 100, out));
        }
    }

    private static final class MemoryHttp implements Delta.Http {
        final Map<String, String> files = new HashMap<>();
        int requests, bytes, revision;
        boolean rejectNext, missingRoot;
        String tag() { return "server-" + revision; }
        @Override public Delta.Reply request(String method, String path, String body, String guard) {
            ++requests;
            bytes += body.length();
            switch (method) {
                case "MKCOL":
                    if (path.isEmpty()) missingRoot = false;
                    return new Delta.Reply(201);
                case "GET":
                    if (missingRoot) return new Delta.Reply(409);
                    if (!files.containsKey(path)) return new Delta.Reply(404);
                    if (guard.equals(tag())) return new Delta.Reply(304);
                    Delta.Reply r = new Delta.Reply(200);
                    r.tag = tag();
                    r.body = files.get(path);
                    bytes += r.body.length();
                    return r;
                case "PUT":
                    if (path.equals("head.dtb")) {
                        if (rejectNext) { rejectNext = false; return new Delta.Reply(412); }
                        check(tag().equals(guard));
                        revision++;
                    }
                    files.put(path, body);
                    return new Delta.Reply(204);
                case "MOVE":
                    check("head.dtb".equals(guard) && !files.containsKey(guard));
                    files.put(guard, files.remove(path));
                    revision++;
                    return new Delta.Reply(201);
                case "DELETE":
                    check(path.startsWith("dtb-"));
                    files.keySet().removeIf(name -> name.startsWith(path));
                    return new Delta.Reply(204);
                default: throw new AssertionError(method);
            }
        }
    }
}
