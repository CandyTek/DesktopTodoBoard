package com.candytek.todoboard;

import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;

public final class SyncJob extends JobService {
    private static final int PERIODIC = 501, AFTER_EDIT = 502;
    private static JobScheduler scheduler(Context c) { return c.getSystemService(JobScheduler.class); }

    private static JobInfo.Builder job(Context c, int id, boolean unmetered) {
        return new JobInfo.Builder(id, new ComponentName(c, SyncJob.class))
                .setRequiredNetworkType(unmetered ? JobInfo.NETWORK_TYPE_UNMETERED : JobInfo.NETWORK_TYPE_ANY)
                .setPersisted(true)
                .setBackoffCriteria(60000, JobInfo.BACKOFF_POLICY_EXPONENTIAL);
    }

    static void configure(Context context, boolean enabled, boolean unmetered) {
        JobScheduler jobs = scheduler(context);
        jobs.cancel(AFTER_EDIT);
        if (enabled) jobs.schedule(job(context, PERIODIC, unmetered).setPeriodic(15 * 60 * 1000).build());
        else jobs.cancel(PERIODIC);
    }

    static void afterEdit(Context c, boolean unmetered) {
        scheduler(c).schedule(job(c, AFTER_EDIT, unmetered).setMinimumLatency(12000).build());
    }

    static void clearEdit(Context context) { scheduler(context).cancel(AFTER_EDIT); }

    @Override public boolean onStartJob(JobParameters params) {
        Repository repo = Repository.get(this);
        if (!repo.automatic()) return false;
        repo.sync(false, retry -> jobFinished(params, retry));
        return true;
    }

    @Override public boolean onStopJob(JobParameters params) { return true; }
}
