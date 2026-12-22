package org.jet2set.jet2;

import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.provider.Settings;
import android.util.Log;
import android.widget.ProgressBar;
import android.widget.Toast;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.CompletableFuture;

// The launcher (launch/launcher.cpp, liblauncher.so), which calls the functions below.
public class LauncherActivity extends Jet2Activity {
    @Override
    protected String library() {
        return "launcher";
    }

    // A test starts the game through the launcher, the one activity another program can start (am start -n
    // org.jet2set.jet2/.LauncherActivity --es JSRF_SCRIPT ...): JSRF_... of its intent are the game's. On a phone with
    // USB debugging on alone: on any other the intent is another app's.
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Bundle extras = getIntent().getExtras();
        if (extras == null || Settings.Global.getInt(getContentResolver(), Settings.Global.ADB_ENABLED, 0) == 0) return;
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

    // A mod that was picked, copied into a folder under its own name
    public boolean copyPicked(String address, String folder) {
        Uri uri = Uri.parse(address);
        String name = null;
        try (Cursor found = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (found != null && found.moveToFirst()) name = found.getString(0);
        } catch (Exception e) {
            Log.w(TAG, "the picked file's name", e);
        }
        if (name == null) name = uri.getLastPathSegment();
        if (name == null) return false;
        name = name.substring(name.lastIndexOf('/') + 1).replaceAll("[\\\\:*?\"<>|]", "_");
        try (InputStream in = getContentResolver().openInputStream(uri); OutputStream out = new FileOutputStream(new File(folder, name))) {
            in.transferTo(out);
            return true;
        } catch (Exception e) {
            Log.e(TAG, "the picked file", e);
            return false;
        }
    }

    // A folder of mods in the system's Files app (ModsProvider)
    public boolean openFolder(String folder) {
        ComponentName files = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).resolveActivity(getPackageManager());
        String id = ModsProvider.idOf(this, new File(folder));
        Intent[] ways = {
            new Intent(Intent.ACTION_VIEW).setDataAndType(DocumentsContract.buildDocumentUri(ModsProvider.AUTHORITY, id), DocumentsContract.Document.MIME_TYPE_DIR),
            new Intent(Intent.ACTION_VIEW).setDataAndType(DocumentsContract.buildRootUri(ModsProvider.AUTHORITY, ModsProvider.ROOT), DocumentsContract.Root.MIME_TYPE_ITEM),
        };
        for (Intent way : ways) {
            if (files != null) way.setPackage(files.getPackageName());
            // (a Files window that is open already would stay where it was)
            way.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
            try {
                startActivity(way);
                return true;
            } catch (Exception e) {
                Log.w(TAG, "the Files app", e);
            }
        }
        return false;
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

    private static final String INSTALLED = "org.jet2set.jet2.INSTALLED";
    private AlertDialog note;
    private ProgressBar bar;
    private int shown;

    public void showNote(String tag) {
        runOnUiThread(() -> {
            bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
            bar.setMax(1000);
            bar.setPadding(64, 48, 64, 48);
            note = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert).setTitle("Updating Jet2 to " + tag + "...")
                .setView(bar).setCancelable(false).show();
        });
    }

    public void hideNote() {
        runOnUiThread(() -> {
            if (note != null) note.dismiss();
            note = null;
            bar = null;
        });
    }

    public void progress(long tenths) {   // of a percent
        if (tenths == shown) return;
        shown = (int) tenths;
        runOnUiThread(() -> { if (bar != null) bar.setProgress((int) tenths); });
    }

    // A file of the release, whole; size is GitHub's
    private void copy(String address, long size, OutputStream out) throws IOException {
        HttpURLConnection from = open(address, 20000);
        long length = from.getContentLengthLong(), done = 0;
        if (length <= 0) length = size;
        try (InputStream in = from.getInputStream()) {
            byte[] buffer = new byte[1 << 16];
            for (int n; (n = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, n);
                done += n;
                if (length > 0) progress(done * 1000 / length);
            }
        }
        if (length > 0 && done != length) throw new IOException("the app came short: " + done + " of " + length);
    }

    public boolean download(String address, String file, long size) {
        try (OutputStream out = new FileOutputStream(file)) {
            copy(address, size, out);
            return true;
        } catch (Exception e) {
            Log.e(TAG, "the update", e);
            return false;
        }
    }

    // The release's app, fetched into a session of the system's installer and handed to it: true once it has it all.
    // The system then asks the player (not at all, after the first time), and the app ends as it is replaced.
    public boolean update(String address, String tag, long size) {
        showNote(tag);
        boolean handed = install(size, out -> copy(address, size, out));
        if (!handed) hideNote();
        return handed;
    }

    private interface Writer {
        void write(OutputStream out) throws Exception;
    }

    private boolean install(long size, Writer app) {
        PackageInstaller installer = getPackageManager().getPackageInstaller();
        int id = -1;
        try {
            PackageInstaller.SessionParams how = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            how.setAppPackageName(getPackageName());
            how.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
            if (size > 0) how.setSize(size);
            id = installer.createSession(how);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (OutputStream out = session.openWrite("jet2.apk", 0, -1)) {
                    app.write(out);
                    session.fsync(out);
                }
                // what the installer says comes to the receiver below: it asks the player first, the first time
                registerReceiver(new BroadcastReceiver() {
                    @Override
                    public void onReceive(Context context, Intent said) {
                        hideNote();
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
                return true;
            }
        } catch (Exception e) {
            Log.e(TAG, "the update", e);
            if (id >= 0) {
                try {
                    installer.abandonSession(id);
                } catch (Exception gone) {
                }
            }
            return false;
        }
    }

    // An app the launcher makes itself (UpdatePacked): what it writes to the pipe goes into the installer, and is
    // installed if closeInstall says all of it was written
    private CompletableFuture<Boolean> whole, installed;

    public int openInstall(long size) {
        whole = new CompletableFuture<>();
        installed = new CompletableFuture<>();
        try {
            ParcelFileDescriptor[] pipe = ParcelFileDescriptor.createPipe();
            new Thread(() -> {
                try (InputStream in = new ParcelFileDescriptor.AutoCloseInputStream(pipe[0])) {
                    boolean handed = install(size, out -> {
                        in.transferTo(out);
                        if (!whole.get()) throw new IOException("the app was not written whole");
                    });
                    if (!handed) in.transferTo(OutputStream.nullOutputStream());   // (the writer would wait on a full pipe)
                    installed.complete(handed);
                } catch (Exception e) {
                    installed.complete(false);
                }
            }).start();
            return pipe[1].detachFd();
        } catch (IOException e) {
            installed.complete(false);
            return -1;
        }
    }

    public boolean closeInstall(long written) {
        whole.complete(written != 0);
        return installed.join();
    }
}
