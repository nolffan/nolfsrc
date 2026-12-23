package org.nolf.game;

import android.os.Bundle;
import android.system.Os;
import android.util.SparseArray;
import android.view.InputDevice;
import android.view.MotionEvent;
import org.libsdl.app.SDLActivity;

/** The game: SDL's activity, told where the game's folder is. */
public class NolfActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle state) {
        try {
            Os.setenv("NOLF_DIR", getIntent().getStringExtra("dir"), true);
            String args = getIntent().getStringExtra("args");
            if (args != null)
                Os.setenv("NOLF_ARGS", args, true);
            Os.setenv("TMPDIR", getCacheDir().getPath(), true);
            Os.setenv("NOLF_KEEPFOCUS", "1", true);     // SDL holds the game while it is away
        } catch (Exception e) {
            android.util.Log.e("nolf", "setenv", e);
        }
        super.onCreate(state);
    }

    private static native void nativeSticks(float lx, float ly, float rx, float ry, float lt, float rt);
    private static native void nativeLog(String s);

    /** Which axes a controller's sticks and triggers are. */
    private static class Pad {
        int rx = -1, ry = -1;
        int[] left = {}, right = {};            // the triggers'
    }
    private final SparseArray<Pad> pads = new SparseArray<>();

    private static boolean has(InputDevice d, int axis) {
        return d.getMotionRange(axis, InputDevice.SOURCE_JOYSTICK) != null;
    }
    /** An axis that goes both ways is a stick's; a trigger's starts at 0. */
    private static boolean twoWay(InputDevice d, int axis) {
        InputDevice.MotionRange r = d.getMotionRange(axis, InputDevice.SOURCE_JOYSTICK);
        return r != null && r.getMin() < -0.5f;
    }

    private Pad pad(InputDevice d) {
        Pad p = pads.get(d.getId());
        if (p != null)
            return p;
        p = new Pad();
        // Android's rule: the right stick is Z and RZ, the triggers their own
        // axes. Some pads have it on RX and RY, with triggers on Z and RZ.
        boolean own = has(d, MotionEvent.AXIS_LTRIGGER) || has(d, MotionEvent.AXIS_BRAKE);
        boolean z = has(d, MotionEvent.AXIS_Z) && has(d, MotionEvent.AXIS_RZ);
        boolean r = has(d, MotionEvent.AXIS_RX) && has(d, MotionEvent.AXIS_RY);
        boolean zStick = z && (!r || own || twoWay(d, MotionEvent.AXIS_Z) || !twoWay(d, MotionEvent.AXIS_RX));
        if (zStick) {
            p.rx = MotionEvent.AXIS_Z;
            p.ry = MotionEvent.AXIS_RZ;
        } else if (r) {
            p.rx = MotionEvent.AXIS_RX;
            p.ry = MotionEvent.AXIS_RY;
        }
        if (own) {
            p.left = new int[] { MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE };
            p.right = new int[] { MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS };
        } else if (z && r) {
            p.left = new int[] { zStick ? MotionEvent.AXIS_RX : MotionEvent.AXIS_Z };
            p.right = new int[] { zStick ? MotionEvent.AXIS_RY : MotionEvent.AXIS_RZ };
        }
        pads.put(d.getId(), p);
        StringBuilder s = new StringBuilder("sticks from " + d.getName() + ":");
        for (InputDevice.MotionRange m : d.getMotionRanges())
            s.append(" ").append(MotionEvent.axisToString(m.getAxis()).replace("AXIS_", "")).append("[")
             .append(m.getMin()).append("..").append(m.getMax()).append("]");
        nativeLog(s + "; the right one is " + (p.rx < 0 ? "missing" : MotionEvent.axisToString(p.rx)));
        return p;
    }

    private static float stick(MotionEvent e, InputDevice d, int axis) {
        if (axis < 0)
            return 0;
        InputDevice.MotionRange r = d.getMotionRange(axis, InputDevice.SOURCE_JOYSTICK);
        if (r == null || r.getRange() <= 0)
            return 0;
        return (e.getAxisValue(axis) - r.getMin()) / r.getRange() * 2 - 1;
    }
    private static float trigger(MotionEvent e, InputDevice d, int[] axes) {
        float v = 0;
        for (int a : axes) {
            InputDevice.MotionRange r = d.getMotionRange(a, InputDevice.SOURCE_JOYSTICK);
            if (r != null && r.getRange() > 0)
                v = Math.max(v, r.getMin() < -0.5f ? e.getAxisValue(a) : (e.getAxisValue(a) - r.getMin()) / r.getRange());
        }
        return v;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (e.isFromSource(InputDevice.SOURCE_JOYSTICK) && e.getActionMasked() == MotionEvent.ACTION_MOVE) {
            InputDevice d = e.getDevice();
            if (d != null && has(d, MotionEvent.AXIS_X)) {
                Pad p = pad(d);
                nativeSticks(stick(e, d, MotionEvent.AXIS_X), stick(e, d, MotionEvent.AXIS_Y), stick(e, d, p.rx),
                             stick(e, d, p.ry), trigger(e, d, p.left), trigger(e, d, p.right));
            }
        }
        return super.dispatchGenericMotionEvent(e);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
