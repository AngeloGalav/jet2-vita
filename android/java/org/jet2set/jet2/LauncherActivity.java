package org.jet2set.jet2;

import android.content.Intent;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.util.Log;

// The launcher (launch/launcher.cpp, liblauncher.so), which calls the two functions below.
public class LauncherActivity extends Jet2Activity {
    @Override
    protected String library() {
        return "launcher";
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
