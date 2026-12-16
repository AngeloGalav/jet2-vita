package org.jet2set.jet2;

import android.os.Bundle;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.ViewGroup;

// The game (libJet2.so), with the touch controls over its picture.
public class GameActivity extends Jet2Activity {
    private TouchPad pad;

    @Override
    protected String library() {
        return "Jet2";
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout == null) return;   // (SDL could not start, and says why)
        pad = new TouchPad(this);
        mLayout.addView(pad, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
    }

    // The phone's Back is Start: the pause menu. The system sends the key down and up at once, which a game that reads its
    // pad every tick would not see.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getKeyCode() == KeyEvent.KEYCODE_BACK && pad != null && (event.getSource() & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD) {
            if (event.getAction() == KeyEvent.ACTION_UP) pad.pressStart();
            return true;
        }
        return super.dispatchKeyEvent(event);
    }
}
