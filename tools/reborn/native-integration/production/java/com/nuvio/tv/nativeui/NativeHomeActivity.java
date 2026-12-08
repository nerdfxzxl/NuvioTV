package com.nuvio.tv.nativeui;

import android.os.Bundle;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import org.libsdl.app.SDLActivity;
import java.io.*;

/** Native Home surface in the Reborn APK; official Kotlin services own all user data. */
public final class NativeHomeActivity extends SDLActivity {
    private File root, data;
    private NativeHomeSession session;
    @Override protected String[] getLibraries() {
        return new String[]{"SDL2", "main", "reborn_legacy_home"};
    }
    @Override protected String getMainFunction() { return "reborn_fixture_main"; }
    @Override protected String[] getArguments() {
        return new String[]{root.getAbsolutePath(), data.getAbsolutePath(), session != null && session.getGestureMode() ? "live-dpad" : "live-touch"};
    }
    @Override public void onCreate(Bundle state) {
        session = NativeHomeSessions.INSTANCE.getActive();
        if (session == null) {
            // SDL must not start with missing arguments after process recreation.
            root = getFilesDir(); data = getFilesDir();
        }
        if (session == null) { super.onCreate(state); finish(); return; }
        root = new File(getFilesDir(), "reborn-native-home-resources-v1");
        data = new File(getFilesDir(), "reborn-native-home-profile-" + session.getProfileId());
        try {
            copyTree("fixture", root);
            if (!data.isDirectory() && !data.mkdirs()) throw new IOException("data directory");
            File settings = new File(data, "ajustes.txt");
            if (!settings.exists()) try (FileOutputStream out = new FileOutputStream(settings)) {
                out.write(("idioma 1\nidiomaAutoLocal 0\nhomeLayoutLocal 2\nheroSectionEnabled 0\ntrailerHero 1\n" +
                    "focusedPosterBackdropExpandEnabled 0\nfocusedPosterBackdropExpandDelaySeconds 0\n" +
                    "fundoDinamicaLocal 4\nvidroLocal 1\nsocialLocal 1\nrelogio12hLocal 1\n").getBytes("UTF-8"));
            }
        } catch (IOException e) { throw new IllegalStateException("Cannot stage native Home", e); }
        super.onCreate(state);
        immersive();
        if (session != null) session.attach(this);
    }
    /** Required by Legacy jpegrapido.c. Same bounds and subsampling policy
     * as the pinned original NuvioActivity.decodeArtwork, without player or account services. */
    public Bitmap decodeArtwork(byte[] bytes, int width, int[] original) {
        if (bytes == null || original == null || original.length < 2 || width <= 0) return null;
        BitmapFactory.Options options = new BitmapFactory.Options();
        options.inJustDecodeBounds = true;
        BitmapFactory.decodeByteArray(bytes, 0, bytes.length, options);
        if (options.outWidth <= 0 || options.outHeight <= 0) return null;
        original[0] = options.outWidth;
        original[1] = options.outHeight;
        int sample = 1;
        while (options.outWidth / ((long)sample * 2) >= width) sample *= 2;
        long pixels = ((options.outWidth + (long)sample - 1) / sample) *
            ((options.outHeight + (long)sample - 1) / sample);
        if (pixels > 2L * 1024 * 1024) return null;
        options.inSampleSize = sample;
        options.inJustDecodeBounds = false;
        options.inScaled = false;
        options.inPremultiplied = false;
        options.inPreferredConfig = Bitmap.Config.ARGB_8888;
        try {
            return BitmapFactory.decodeByteArray(bytes, 0, bytes.length, options);
        } catch (OutOfMemoryError error) { return null; }
    }

    // Legacy's optional metadata enrichment may invoke HTTP despite the fixture
    // having no network permission. Return its documented offline error envelope.
    public byte[] httpPedir(String method, String url, String headers, byte[] body, int timeout) {
        NativeHomeSession current = session;
        return current == null ? new byte[8] : current.fetchArtwork(method, url, timeout);
    }

    @Override protected void onDestroy() {
        if (session != null) session.detach();
        super.onDestroy();
    }

    public void interfaceModo(boolean mobile) {
        runOnUiThread(this::immersive);
    }

    private void copyTree(String asset, File dest) throws IOException {
        String[] children = getAssets().list(asset);
        if (children != null && children.length > 0) {
            if (!dest.isDirectory() && !dest.mkdirs()) throw new IOException("directory: " + dest);
            for (String name : children) copyTree(asset + "/" + name, new File(dest, name));
        } else {
            try (InputStream in = getAssets().open(asset); OutputStream out = new FileOutputStream(dest)) {
                byte[] buffer = new byte[65536];
                for (int n; (n = in.read(buffer)) >= 0;) out.write(buffer, 0, n);
            }
        }
    }
    private void immersive() {
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
        } else getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) immersive();
    }
}
