package com.candytek.todoboard;

import android.app.Application;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.widget.Toast;

import com.rc.updater.Updater;

import java.util.Collections;

/** Activities, widgets and jobs share the same committed snapshots. */
public final class BoardApplication extends Application {
    static final String REPOSITORY = "CandyTek/DesktopTodoBoard";
    static final String APK_PREFIX = "desktoptodoboard";
    private Repository repository;

    @Override public void onCreate() {
        super.onCreate();
        Updater.init(this, REPOSITORY, APK_PREFIX, "lite", BuildConfig.VERSION_NAME,
                BoardApplication::openPage, Collections.singletonMap("lite", R.string.universal_edition));
    }

    static void openPage(Context context, String url) {
        try {
            context.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        } catch (ActivityNotFoundException missing) {
            Toast.makeText(context, R.string.no_browser, Toast.LENGTH_LONG).show();
        }
    }

    synchronized Repository repository() {
        if (repository == null) repository = new Repository(this);
        return repository;
    }
}
