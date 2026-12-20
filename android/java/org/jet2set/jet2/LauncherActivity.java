package org.jet2set.jet2;

import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import android.widget.ProgressBar;
import android.widget.Toast;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

// The launcher (launch/launcher.cpp, liblauncher.so), which calls the functions below.
public class LauncherActivity extends Jet2Activity {
    @Override
    protected String library() {
        return "launcher";
    }

    // A test starts the game through the launcher, the one activity another program can start (am start -n
    // org.jet2set.jet2/.LauncherActivity --es JSRF_SCRIPT ...): JSRF_... of its intent are the game's.
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Bundle extras = getIntent().getExtras();
        if (extras == null) return;
        Intent intent = new Intent(this, GameActivity.class);
        for (String name : extras.keySet())
            if (name.startsWith("JSRF_")) intent.putExtra(name, String.valueOf(extras.get(name)));
        if (intent.getExtras() != null) startActivity(intent);
    }

    public void startGame(String start) {
        Intent intent = new Intent(this, GameActivity.class);
        if (start != null) intent.putExtra("JSRF_START", start);
        startActivity(intent);
    }

    public int openPicked(String address) {
        try {
            ParcelFileDescriptor file = getContentResolver().openFileDescriptor(Uri.parse(address), "r");
            return file == null ? -1 : file.detachFd();
        } catch (Exception e) {
            Log.e(TAG, "the disc image", e);
            return -1;
        }
    }

    // An update (launch/launcher.cpp's Update, on SDL's thread): GitHub's answer of the latest release, or null
    public String fetch(String address) {
        try {
            HttpURLConnection from = open(address, 8000);
            try (InputStream in = from.getInputStream()) {
                return new String(in.readAllBytes(), StandardCharsets.UTF_8);
            }
        } catch (Exception e) {
            return null;
        }
    }

    private HttpURLConnection open(String address, int wait) throws IOException {
        HttpURLConnection from = (HttpURLConnection) new URL(address).openConnection();
        from.setConnectTimeout(wait);
        from.setReadTimeout(wait);
        from.setRequestProperty("User-Agent", "Jet2 launcher");
        if (from.getResponseCode() != 200) throw new IOException(address + ": " + from.getResponseCode());
        return from;
    }

    // whether the player's game is in the app (launch/apk.h): such an app is signed with the player's key, not a release's
    public boolean packedGame() {
        try {
            String[] inside = getAssets().list("game");
            return inside != null && inside.length > 0;
        } catch (IOException e) {
            return false;
        }
    }

    private static final String INSTALLED = "org.jet2set.jet2.INSTALLED";
    private AlertDialog note;
    private ProgressBar bar;

    // The release's app, fetched into a session of the system's installer and handed to it: true once it has it all.
    // The system then asks the player (not at all, after the first time), and the app ends as it is replaced.
    public boolean update(String address, String tag, long size) {
        runOnUiThread(() -> {
            bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
            bar.setMax(1000);
            bar.setPadding(64, 48, 64, 48);
            note = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert).setTitle("Updating Jet2 to " + tag + "...")
                .setView(bar).setCancelable(false).show();
        });
        PackageInstaller installer = getPackageManager().getPackageInstaller();
        int id = -1;
        boolean handed = false;
        try {
            PackageInstaller.SessionParams how = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            how.setAppPackageName(getPackageName());
            how.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
            if (size > 0) how.setSize(size);
            id = installer.createSession(how);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                HttpURLConnection from = open(address, 20000);
                long length = from.getContentLengthLong(), done = 0;
                if (length <= 0) length = size;
                try (InputStream in = from.getInputStream(); OutputStream out = session.openWrite("jet2.apk", 0, length > 0 ? length : -1)) {
                    byte[] buffer = new byte[1 << 16];
                    int shown = -1;
                    for (int n; (n = in.read(buffer)) > 0; ) {
                        out.write(buffer, 0, n);
                        done += n;
                        int now = length > 0 ? (int) (done * 1000 / length) : 0;
                        if (now != shown) {
                            shown = now;
                            runOnUiThread(() -> { if (bar != null) bar.setProgress(now); });
                        }
                    }
                    session.fsync(out);
                }
                if (length > 0 && done != length) throw new IOException("the app came short: " + done + " of " + length);
                // what the installer says comes to the receiver below: it asks the player first, the first time
                registerReceiver(new BroadcastReceiver() {
                    @Override
                    public void onReceive(Context context, Intent said) {
                        int status = said.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                            Intent ask = said.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class);
                            if (ask != null) startActivity(ask);
                        } else if (status != PackageInstaller.STATUS_SUCCESS) {
                            Log.e(TAG, "the update: " + said.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
                            if (status != PackageInstaller.STATUS_FAILURE_ABORTED)
                                Toast.makeText(context, "The update could not be installed.", Toast.LENGTH_LONG).show();
                        }
                    }
                }, new IntentFilter(INSTALLED), Context.RECEIVER_NOT_EXPORTED);
                PendingIntent result = PendingIntent.getBroadcast(this, id, new Intent(INSTALLED).setPackage(getPackageName()),
                    PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
                session.commit(result.getIntentSender());
                handed = true;
            }
        } catch (Exception e) {
            Log.e(TAG, "the update", e);
            if (id >= 0 && !handed) {
                try {
                    installer.abandonSession(id);
                } catch (Exception gone) {
                }
            }
        }
        runOnUiThread(() -> {
            if (note != null) note.dismiss();
            note = null;
            bar = null;
        });
        return handed;
    }
}
