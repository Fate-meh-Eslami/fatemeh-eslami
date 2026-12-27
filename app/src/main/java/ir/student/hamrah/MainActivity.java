package ir.student.hamrah;
import android.app.Activity;
import android.os.Bundle;
import android.webkit.*;
import java.io.*;

public class MainActivity extends Activity {
    static boolean started;
    static { System.loadLibrary("hamrah"); }
    native void startServer(String dir);

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        try {
            for (String n : new String[]{"index.html", "map.osm", "leaflet.js", "leaflet.css"})
                try (InputStream in = getAssets().open(n); OutputStream out = new FileOutputStream(new File(getFilesDir(), n))) {
                    byte[] buf = new byte[8192];
                    for (int c; (c = in.read(buf)) > 0; ) out.write(buf, 0, c);
                }
        } catch (IOException e) { throw new RuntimeException(e); }
        if (!started) { started = true; new Thread(() -> startServer(getFilesDir().getPath())).start(); }
        WebView w = new WebView(this);
        w.getSettings().setJavaScriptEnabled(true);
        w.getSettings().setDomStorageEnabled(true);
        w.setWebChromeClient(new WebChromeClient());
        w.setWebViewClient(new WebViewClient() {
            @Override public void onReceivedError(WebView v, WebResourceRequest r, WebResourceError e) {
                if (r.isForMainFrame()) v.postDelayed(() -> v.loadUrl("http://127.0.0.1:8080"), 1000);
            }
        });
        setContentView(w);
        w.loadUrl("http://127.0.0.1:8080");
    }
}
