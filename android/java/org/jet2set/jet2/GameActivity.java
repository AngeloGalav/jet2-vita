package org.jet2set.jet2;

import android.os.Bundle;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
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
        if (pad != null && event.getAction() == KeyEvent.ACTION_DOWN && fromPad(event.getSource())) pad.padUsed();
        return super.dispatchKeyEvent(event);
    }

    // A stick, the D-pad or a trigger of a gamepad pushed over halfway is the gamepad used, as a button is (TouchPad's padUsed):
    // the touch controls go. The game has the motion all the same.
    private static final int[] AXES = { MotionEvent.AXIS_X, MotionEvent.AXIS_Y, MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ,
        MotionEvent.AXIS_HAT_X, MotionEvent.AXIS_HAT_Y, MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_RTRIGGER };

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (pad != null && fromPad(event.getSource()) && event.getActionMasked() == MotionEvent.ACTION_MOVE)
            for (int axis : AXES)
                if (Math.abs(event.getAxisValue(axis)) > 0.5f) {
                    pad.padUsed();
                    break;
                }
        return super.dispatchGenericMotionEvent(event);
    }

    private static boolean fromPad(int source) {
        return (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            || (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }
}
