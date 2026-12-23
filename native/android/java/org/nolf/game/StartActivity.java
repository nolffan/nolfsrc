package org.nolf.game;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * Finds the game's folder, which the player copies to the device, and starts
 * the game. Shows itself only when something is missing.
 */
public class StartActivity extends Activity {
    private static final int PICK = 1;
    private boolean started;

    @Override
    protected void onResume() {
        super.onResume();
        look();
    }

    private SharedPreferences prefs() {
        return getSharedPreferences("nolf", MODE_PRIVATE);
    }

    /** The folder has the game's main archive, in any case, all of it. */
    static boolean isGame(File dir) {
        File[] files = dir.listFiles();
        if (files == null)
            return false;
        for (File f : files)
            if (f.getName().equalsIgnoreCase("nolf.rez") && f.length() > 100000000L)
                return true;
        return false;
    }

    private File find() {
        String saved = prefs().getString("dir", null);
        if (saved != null && isGame(new File(saved)))
            return new File(saved);
        List<File> roots = new ArrayList<>();
        roots.add(Environment.getExternalStorageDirectory());
        for (File f : getExternalFilesDirs(null))
            if (f != null) {
                roots.add(f);
                int n = f.getPath().indexOf("/Android/");
                if (n > 0)
                    roots.add(new File(f.getPath().substring(0, n)));
            }
        for (File r : roots)
            for (String sub : new String[] { "", "Download", "Games", "ROMs", "Roms" }) {
                File d = sub.isEmpty() ? r : new File(r, sub);
                File[] kids = d.listFiles();
                if (kids == null)
                    continue;
                for (File k : kids)
                    if (k.isDirectory() && k.getName().toLowerCase().contains("nolf") && isGame(k))
                        return k;
            }
        return null;
    }

    private void look() {
        if (!Environment.isExternalStorageManager()) {
            show("One permission is needed to read the game's files.\n\n"
                 + "On the next screen, turn on access for No One Lives Forever, then come back.",
                 "Open settings", () -> {
                     try {
                         startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                                  Uri.parse("package:" + getPackageName())));
                     } catch (Exception e) {
                         startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                     }
                 }, null, null);
            return;
        }
        File dir = find();
        if (dir == null) {
            show("The game's files were not found.\n\n"
                 + "Copy your NOLF folder from the PC (the one with NOLF.REZ in it) to this device's storage "
                 + "or SD card, so that it is a folder named NOLF at the top. Then press Look again, or show "
                 + "where it is.",
                 "Look again", this::look, "Choose the folder",
                 () -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK));
            return;
        }
        if (started)
            return;
        started = true;
        startActivity(new Intent(this, NolfActivity.class).putExtra("dir", dir.getPath())
                      .putExtra("args", getIntent().getStringExtra("args")));   // more for the engine: tests
        finish();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK || result != RESULT_OK || data == null || data.getData() == null)
            return;
        // "primary:NOLF" or "1234-ABCD:Games/NOLF"
        String[] id = DocumentsContract.getTreeDocumentId(data.getData()).split(":", 2);
        String root = id[0].equals("primary") ? Environment.getExternalStorageDirectory().getPath() : "/storage/" + id[0];
        File dir = new File(root, id.length > 1 ? id[1] : "");
        if (isGame(dir))
            prefs().edit().putString("dir", dir.getPath()).apply();
        look();
    }

    private void show(String text, String b1, Runnable r1, String b2, Runnable r2) {
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        box.setPadding(pad * 2, pad, pad * 2, pad);
        box.setBackgroundColor(Color.rgb(20, 40, 110));
        TextView t = new TextView(this);
        t.setText(text);
        t.setTextSize(20);
        t.setTextColor(Color.WHITE);
        t.setGravity(Gravity.CENTER);
        t.setPadding(0, 0, 0, pad);
        box.addView(t);
        add(box, b1, r1).requestFocus();
        if (b2 != null)
            add(box, b2, r2);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(box);
        setContentView(scroll);
    }

    private Button add(LinearLayout box, String label, Runnable r) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextSize(18);
        b.setOnClickListener(v -> r.run());
        box.addView(b, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT,
                                                     LinearLayout.LayoutParams.WRAP_CONTENT));
        return b;
    }
}
