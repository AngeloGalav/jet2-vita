package org.jet2set.jet2;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.util.Log;

// The launcher (launch/launcher.cpp, liblauncher.so), which calls the two functions below.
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
}
