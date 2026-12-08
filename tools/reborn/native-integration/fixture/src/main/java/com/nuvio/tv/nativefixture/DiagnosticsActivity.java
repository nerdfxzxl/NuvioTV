package com.nuvio.tv.nativefixture;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.List;

/** Reads only this fixture's own process history. No network, no extra permissions. */
public final class DiagnosticsActivity extends Activity {
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        StringBuilder report = new StringBuilder("Reborn Native Fixture 0.2\nAndroid API " + Build.VERSION.SDK_INT + "\n");
        try {
            File f = new File(getFilesDir(), "native-fixture-data-v2/last-stage.txt");
            if (f.isFile()) report.append(new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8));
        } catch (Exception e) { report.append("Stage unavailable\n"); }
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                ActivityManager manager = getSystemService(ActivityManager.class);
                List<ApplicationExitInfo> history = manager.getHistoricalProcessExitReasons(getPackageName(), 0, 8);
                for (ApplicationExitInfo info : history) {
                    if (!getPackageName().equals(info.getProcessName())) continue;
                    report.append("Exit timestamp=").append(info.getTimestamp())
                        .append(" reason=").append(info.getReason())
                        .append(" status=").append(info.getStatus())
                        .append(" description=").append(info.getDescription()).append('\n');
                }
            } catch (Exception e) { report.append("Exit history unavailable\n"); }
        } else report.append("System exit history requires Android 11 or later\n");
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setPadding(24, 24, 24, 24);
        TextView text = new TextView(this);
        text.setText(report.toString()); text.setTextIsSelectable(true);
        Button copy = new Button(this); copy.setText("Copy report");
        copy.setOnClickListener(v -> getSystemService(ClipboardManager.class)
            .setPrimaryClip(ClipData.newPlainText("Fixture diagnostic", report.toString())));
        Button retry = new Button(this); retry.setText("Open native fixture");
        retry.setOnClickListener(v -> startActivity(new Intent(this, FixtureActivity.class)));
        layout.addView(copy); layout.addView(retry); layout.addView(text);
        ScrollView scroll = new ScrollView(this); scroll.addView(layout); setContentView(scroll);
    }
}
