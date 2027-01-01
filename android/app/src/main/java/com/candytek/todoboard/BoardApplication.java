package com.candytek.todoboard;

import android.app.Application;

/** Activities, widgets and jobs share the same committed snapshots. */
public final class BoardApplication extends Application {
    private Repository repository;

    synchronized Repository repository() {
        if (repository == null) repository = new Repository(this);
        return repository;
    }
}
