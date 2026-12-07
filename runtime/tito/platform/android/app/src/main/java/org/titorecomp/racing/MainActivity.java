package org.titorecomp.racing;

import android.os.Bundle;
import org.libsdl.app.SDLActivity;
import java.io.*;
import java.nio.charset.StandardCharsets;

public final class MainActivity extends SDLActivity {
    private void copyAssets(String asset, File target) throws IOException {
        String[] children = getAssets().list(asset);
        if (children != null && children.length > 0) {
            if (!target.isDirectory() && !target.mkdirs()) throw new IOException("Cannot create " + target);
            for (String child : children) copyAssets(asset + "/" + child, new File(target, child));
        } else {
            try (InputStream in = getAssets().open(asset); OutputStream out = new FileOutputStream(target)) {
                byte[] buffer = new byte[65536];
                int count;
                while ((count = in.read(buffer)) != -1) out.write(buffer, 0, count);
            }
        }
    }
    private String readText(InputStream in) throws IOException {
        try (InputStream input = in; ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[8192];
            int count;
            while ((count = input.read(buffer)) != -1) out.write(buffer, 0, count);
            return out.toString(StandardCharsets.UTF_8.name());
        }
    }
    @Override protected void onCreate(Bundle state) {
        try {
            File root = new File(getFilesDir(), "tito");
            File version = new File(root, ".media-version");
            String packaged = readText(getAssets().open("tito/manifest.json"));
            if (!version.exists() || !packaged.equals(readText(new FileInputStream(version)))) {
                copyAssets("tito", root);
                try (OutputStream out = new FileOutputStream(version)) {
                    out.write(packaged.getBytes(StandardCharsets.UTF_8));
                }
            }
        } catch (IOException e) { throw new IllegalStateException("Cannot prepare Tito media", e); }
        super.onCreate(state);
    }
    @Override protected String[] getArguments() {
        return new String[] {"--assets", new File(getFilesDir(), "tito").getAbsolutePath(),
                "--save", getFilesDir().getAbsolutePath(), "--buttons"};
    }
}
