package org.nolf.game;

import android.os.Bundle;
import android.system.Os;
import android.view.KeyEvent;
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

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
