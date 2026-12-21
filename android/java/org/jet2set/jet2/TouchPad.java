package org.jet2set.jet2;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.hardware.input.InputManager;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import org.libsdl.app.SDLActivity;

// The touch controls: the game's pad drawn over the picture, laid out for how the game is played. The left thumb steers and
// does nothing else: the left half's free space is the left stick, which begins where the finger lands. Everything done
// while skating is under the right thumb, in a fan about Jump in the corner: Boost, the two tricks, Spray, the shuffle
// (the left stick's click, which a thumb on the stick could not hold) and the camera's centre. The right half's free
// space is the right stick, moved by as much as the finger moves. What play seldom asks for is along the top: the D-pad
// (the menus', and down joins a race), the free camera, the HUD, the next song, Back, the chat and Start. They are shown
// while no gamepad is plugged in, or since the screen was last touched, until the gamepad is used again (padUsed). Their
// state goes to the game as a pad's (host/posix/pads.cpp).
public class TouchPad extends View implements InputManager.InputDeviceListener {
    // host/pads.h's numbers of the buttons
    private static final int A = 0, B = 1, X = 2, Y = 3, LB = 4, RB = 5, LT = 6, RT = 7, BACK = 8, START = 9, L3 = 10, R3 = 11,
        UP = 12, DOWN = 13, LEFT = 14, RIGHT = 15, CHAT = 16;
    private static final int PAD = -1, MOVE = -2, LOOK = -3, NONE = -4;

    static native void nativeTouch(int buttons, int lx, int ly, int rx, int ry);
    static native void nativeDrag(float down);   // of the screen's height: the chat's, while a line of it is typed

    private static class Button {
        final int id;
        final String label;
        final float x, y, r;   // in units of the screen's height; x from the left, or from the right when negative
        final int colour;

        Button(int id, String label, float x, float y, float r, int colour) {
            this.id = id;
            this.label = label;
            this.x = x;
            this.y = y;
            this.r = r;
            this.colour = colour;
        }
    }

    private static final int WHITE = 0xFFFFFF;
    private static final Button[] BUTTONS = {
        // the right thumb's: the face buttons by the names the game's own hints have, the others by what they do
        new Button(A, "A", -0.17f, 0.80f, 0.105f, 0x7AD04A), new Button(B, "B", -0.115f, 0.56f, 0.080f, 0xE8503A),
        new Button(X, "X", -0.40f, 0.86f, 0.080f, 0x4A90E8), new Button(Y, "Y", -0.345f, 0.635f, 0.080f, 0xF2C230),
        new Button(RT, "SPRAY", -0.33f, 0.39f, 0.085f, WHITE), new Button(L3, "SHUFFLE", -0.56f, 0.70f, 0.080f, WHITE),
        new Button(LT, "CAM", -0.11f, 0.32f, 0.070f, WHITE),
        // the top's: the free camera (white), the HUD (black) and the next song (host/input.cpp), then Back, the chat, Start
        new Button(LB, "FLY", 0.40f, 0.08f, 0.050f, WHITE), new Button(RB, "HUD", 0.54f, 0.08f, 0.050f, WHITE),
        new Button(R3, "SONG", 0.68f, 0.08f, 0.050f, WHITE),
        new Button(BACK, "BACK", -0.37f, 0.08f, 0.050f, WHITE), new Button(CHAT, "CHAT", -0.23f, 0.08f, 0.050f, WHITE),
        new Button(START, "START", -0.09f, 0.08f, 0.050f, WHITE),
    };
    private static final float PAD_X = 0.16f, PAD_Y = 0.21f, PAD_R = 0.11f, STICK_R = 0.16f;

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final InputManager input;
    private final int[] what = new int[64];   // by pointer id: the button (its number), PAD, MOVE, LOOK or NONE
    private float moveX, moveY, moveToX, moveToY, lookX, lookY;
    private int padBits;
    private boolean moving, shown = true, chatDown, startHeld;
    private boolean pad, always = true;   // a gamepad is connected; a touch brings the controls back all the same (jsrf.ini's touch)

    public TouchPad(Context context) {
        super(context);
        input = (InputManager) context.getSystemService(Context.INPUT_SERVICE);
        java.util.Arrays.fill(what, NONE);
        paint.setTypeface(Typeface.DEFAULT_BOLD);
        paint.setTextAlign(Paint.Align.CENTER);
        setFocusable(false);
        // the launcher's Touch Controls: touch=0, and the controls stay away while a gamepad is connected
        java.io.File home = context.getExternalFilesDir(null);
        if (home == null) home = context.getFilesDir();
        try (java.io.BufferedReader ini = new java.io.BufferedReader(new java.io.FileReader(new java.io.File(home, "jsrf.ini")))) {
            for (String line; (line = ini.readLine()) != null;)
                if (line.trim().equals("touch=0")) always = false;
        } catch (Exception e) {
            // (no settings yet)
        }
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        input.registerInputDeviceListener(this, null);
        lookForPads();
    }

    @Override
    protected void onDetachedFromWindow() {
        input.unregisterInputDeviceListener(this);
        super.onDetachedFromWindow();
    }

    @Override public void onInputDeviceAdded(int id) { lookForPads(); }
    @Override public void onInputDeviceRemoved(int id) { lookForPads(); }
    @Override public void onInputDeviceChanged(int id) { lookForPads(); }

    private void lookForPads() {
        pad = false;
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            pad |= device != null && !device.isVirtual() && device.isExternal() && (device.getSources() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD;
        }
        shown = !pad;
        release();
        invalidate();
    }

    // A gamepad's button or stick (GameActivity): the controls a touch brought up go again, and let go of what they held.
    void padUsed() {
        if (!shown) return;
        shown = false;
        release();
        invalidate();
    }

    private void release() {
        java.util.Arrays.fill(what, NONE);
        moving = false;
        padBits = 0;
        lookX = lookY = 0;
        send();
    }

    private float cx(Button b) { return b.x < 0 ? getWidth() + b.x * getHeight() : b.x * getHeight(); }

    private int find(float x, float y) {
        float h = getHeight();
        for (Button b : BUTTONS)
            if (Math.hypot(x - cx(b), y - b.y * h) < b.r * h * 1.15f) return b.id;
        if (Math.hypot(x - PAD_X * h, y - PAD_Y * h) < PAD_R * h * 1.1f) return PAD;
        return x < getWidth() / 2f ? MOVE : LOOK;
    }

    private void pad(float x, float y) {
        float h = getHeight(), dx = x - PAD_X * h, dy = y - PAD_Y * h;
        padBits = 0;
        if (Math.hypot(dx, dy) < 0.025f * h) return;
        double turn = Math.atan2(dy, dx) / (Math.PI / 4);
        int eighth = (int) Math.round(turn) & 7;   // 0 right, clockwise
        if (eighth == 7 || eighth <= 1) padBits |= 1 << RIGHT;
        if (eighth >= 1 && eighth <= 3) padBits |= 1 << DOWN;
        if (eighth >= 3 && eighth <= 5) padBits |= 1 << LEFT;
        if (eighth >= 5) padBits |= 1 << UP;
    }

    private static int axis(float v) { return Math.round(Math.max(-1, Math.min(1, v)) * 32767); }

    private void send() {
        int buttons = padBits | (startHeld ? 1 << START : 0);
        boolean chat = false;
        for (int id : what) {
            if (id == CHAT) chat = true;
            else if (id >= 0) buttons |= 1 << id;
        }
        if (chat != chatDown) {   // T on a keyboard: a line of chat, which brings the phone's keyboard up
            chatDown = chat;
            if (chat) SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_T);
            else SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_T);
        }
        float reach = STICK_R * Math.max(getHeight(), 1), dx = 0, dy = 0;
        if (moving) {
            dx = (moveToX - moveX) / reach;
            dy = (moveToY - moveY) / reach;
            float far = (float) Math.hypot(dx, dy);
            if (far > 1) {
                dx /= far;
                dy /= far;
            }
        }
        nativeTouch(buttons, axis(dx), axis(-dy), axis(lookX), axis(-lookY));
    }

    void pressStart() {
        startHeld = true;
        send();
        postDelayed(() -> {
            startHeld = false;
            send();
        }, 120);
    }

    private final float[] lastX = new float[64], lastY = new float[64];
    // the right stick is as far over as the finger is fast, and back when it rests
    private final Runnable rest = () -> {
        lookX = lookY = 0;
        send();
    };

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int source = event.getSource();
        if ((source & InputDevice.SOURCE_MOUSE) == InputDevice.SOURCE_MOUSE) return false;   // (SDL's, for mouse look)
        if (!shown) {
            if (!always && pad) return true;   // (not the mouse's either)
            shown = true;   // a pad is plugged in, and the screen is touched all the same
            invalidate();
        }
        int index = event.getActionIndex(), id = event.getPointerId(index) & 63;
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                float x = event.getX(index), y = event.getY(index);
                int found = find(x, y);
                if (found == MOVE) {
                    if (moving) found = NONE;
                    else {
                        moving = true;
                        moveX = moveToX = x;
                        moveY = moveToY = y;
                    }
                }
                if (found == PAD) pad(x, y);
                what[id] = found;
                lastX[id] = x;
                lastY[id] = y;
                if (found >= 0) performHapticFeedback(android.view.HapticFeedbackConstants.KEYBOARD_TAP);
                break;
            }
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < event.getPointerCount(); i++) {
                    int p = event.getPointerId(i) & 63;
                    float x = event.getX(i), y = event.getY(i);
                    if (what[p] < 0) nativeDrag((y - lastY[p]) / Math.max(getHeight(), 1));
                    if (what[p] == MOVE) {
                        moveToX = x;
                        moveToY = y;
                    } else if (what[p] == PAD) {
                        pad(x, y);
                    } else if (what[p] == LOOK) {
                        float unit = 0.02f * getHeight();
                        lookX = (x - lastX[p]) / unit;
                        lookY = (y - lastY[p]) / unit;
                        removeCallbacks(rest);
                        postDelayed(rest, 50);
                    } else if (what[p] >= 0) {
                        int now = find(x, y);   // a thumb slides from one button to the next
                        if (now >= 0 && now != CHAT && what[p] != CHAT) what[p] = now;
                    }
                    lastX[p] = x;
                    lastY[p] = y;
                }
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                if (what[id] == MOVE) moving = false;
                if (what[id] == PAD) padBits = 0;
                if (what[id] == LOOK) lookX = lookY = 0;
                what[id] = NONE;
                break;
            case MotionEvent.ACTION_CANCEL:
                release();
                break;
        }
        send();
        invalidate();
        return true;
    }

    @Override
    protected void onDraw(Canvas canvas) {
        if (!shown) return;
        float h = getHeight();
        for (Button b : BUTTONS) {
            boolean down = false;
            for (int id : what) down |= id == b.id;
            circle(canvas, cx(b), b.y * h, b.r * h, b.colour, down);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor((down ? 0xFF000000 : 0xC0000000) | WHITE);
            paint.setTextSize(b.r * h * Math.min(0.9f, 2.3f / b.label.length()));
            canvas.drawText(b.label, cx(b), b.y * h - (paint.ascent() + paint.descent()) / 2, paint);
        }
        circle(canvas, PAD_X * h, PAD_Y * h, PAD_R * h, WHITE, false);
        int[] bits = { RIGHT, DOWN, LEFT, UP };
        for (int i = 0; i < 4; i++) {
            double turn = Math.PI / 2 * i;
            circle(canvas, PAD_X * h + (float) Math.cos(turn) * PAD_R * h * 0.62f, PAD_Y * h + (float) Math.sin(turn) * PAD_R * h * 0.62f,
                   PAD_R * h * 0.24f, WHITE, (padBits & 1 << bits[i]) != 0);
        }
        float x = moving ? moveX : 0.28f * h, y = moving ? moveY : 0.68f * h, r = STICK_R * h;
        circle(canvas, x, y, r, WHITE, false);
        float dx = moving ? moveToX - moveX : 0, dy = moving ? moveToY - moveY : 0, far = (float) Math.hypot(dx, dy);
        if (far > r) {
            dx *= r / far;
            dy *= r / far;
        }
        circle(canvas, x + dx, y + dy, r * 0.45f, WHITE, moving);
    }

    private void circle(Canvas canvas, float x, float y, float r, int colour, boolean down) {
        paint.setStyle(Paint.Style.FILL);
        paint.setColor((down ? 0x90000000 : 0x28000000) | colour);
        canvas.drawCircle(x, y, r, paint);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(Math.max(2, r * 0.05f));
        paint.setColor(0x90000000 | colour);
        canvas.drawCircle(x, y, r, paint);
    }
}
