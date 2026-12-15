package cn.furui.reader;

import android.app.Activity;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.webkit.CookieManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentLinkedQueue;

// 识典古籍接口桥：识典站点接口受站点安全 SDK（verifyFp/a_bogus）保护，
// 直接 HTTP 请求会被拦截。这里用隐藏 WebView 载入同源页面，在页面上下文里
// 调用被站内 SDK 打过补丁的 window.fetch，再把 JSON 结果交回 Qt 侧轮询。
public class ShidianBridge
{
    private static final String TAG = "FuruiShidian";
    private static final String HOME = "https://www.shidianguji.com/";
    private static final String XSCM_VERSION = "1.0.1.3086";
    private static final String UA = "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
            + "(KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36";

    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final ConcurrentHashMap<Integer, String> RESULTS = new ConcurrentHashMap<>();
    private static final ConcurrentLinkedQueue<Pending> PENDING = new ConcurrentLinkedQueue<>();

    private static WebView sWebView;
    private static Activity sHost;
    private static volatile boolean sPageReady = false;

    private static class Pending
    {
        final int id;
        final String method;
        final String path;
        final String body;

        Pending(int id, String method, String path, String body)
        {
            this.id = id;
            this.method = method;
            this.path = path;
            this.body = body;
        }
    }

    private static class JsBridge
    {
        @JavascriptInterface
        public void post(String id, String payload)
        {
            try {
                int key = Integer.parseInt(id);
                RESULTS.put(key, payload == null ? "" : payload);
            } catch (Throwable t) {
                Log.w(TAG, "post failed", t);
            }
        }
    }

    public static void prewarm()
    {
        final Activity activity = FuruiActivity.sActivity;
        if (activity == null)
            return;
        MAIN.post(new Runnable() {
            @Override public void run()
            {
                try {
                    ensureWebView(activity);
                } catch (Throwable t) {
                    Log.e(TAG, "prewarm failed", t);
                }
            }
        });
    }

    public static boolean request(final int id, final String method, final String path,
                                  final String body)
    {
        final Activity activity = FuruiActivity.sActivity;
        if (activity == null)
            return false;
        MAIN.post(new Runnable() {
            @Override public void run()
            {
                try {
                    ensureWebView(activity);
                    if (sPageReady && sWebView != null) {
                        injectAndRun(id, method, path, body);
                    } else {
                        PENDING.add(new Pending(id, method, path, body));
                    }
                } catch (Throwable t) {
                    Log.e(TAG, "request failed", t);
                    RESULTS.put(id, "{\"status\":-1,\"error\":\"webview init failed\"}");
                }
            }
        });
        return true;
    }

    public static String pollResult(int id)
    {
        return RESULTS.remove(id);
    }

    public static void reload()
    {
        MAIN.post(new Runnable() {
            @Override public void run()
            {
                try {
                    sPageReady = false;
                    if (sWebView != null) {
                        Log.i(TAG, "reload");
                        sWebView.loadUrl(HOME);
                    }
                } catch (Throwable t) {
                    Log.w(TAG, "reload failed", t);
                }
            }
        });
    }

    private static void ensureWebView(Activity activity)
    {
        if (sWebView != null && sHost == activity)
            return;
        if (sWebView != null) {
            try {
                sWebView.destroy();
            } catch (Throwable ignored) {
            }
            sWebView = null;
        }
        sHost = activity;
        sPageReady = false;
        if (Looper.myLooper() != Looper.getMainLooper()) {
            // ensureWebView 只在主线程调用
            return;
        }
        final WebView wv = new WebView(activity);
        WebSettings st = wv.getSettings();
        st.setJavaScriptEnabled(true);
        st.setDomStorageEnabled(true);
        st.setDatabaseEnabled(true);
        st.setJavaScriptCanOpenWindowsAutomatically(true);
        st.setLoadWithOverviewMode(true);
        st.setUseWideViewPort(true);
        st.setUserAgentString(UA);
        if (Build.VERSION.SDK_INT >= 21) {
            st.setMixedContentMode(WebSettings.MIXED_CONTENT_ALWAYS_ALLOW);
            CookieManager.getInstance().setAcceptThirdPartyCookies(wv, true);
        }
        CookieManager.getInstance().setAcceptCookie(true);
        wv.addJavascriptInterface(new JsBridge(), "FuruiShidian");
        wv.setWebViewClient(new WebViewClient() {
            @Override public void onPageFinished(WebView view, String url)
            {
                if (view != sWebView)
                    return;
                Log.i(TAG, "page finished: " + url);
                sPageReady = true;
                // 等站点安全 SDK 完成初始化补丁后再放行排队请求
                MAIN.postDelayed(new Runnable() {
                    @Override public void run()
                    {
                        flushPending();
                    }
                }, 1200);
            }

            @Override public void onReceivedError(WebView view, int errorCode,
                                                  String description, String failingUrl)
            {
                Log.w(TAG, "page error " + errorCode + " " + description);
            }
        });
        sWebView = wv;
        wv.loadUrl(HOME);
    }

    private static void flushPending()
    {
        if (!sPageReady || sWebView == null)
            return;
        if (!PENDING.isEmpty())
            Log.i(TAG, "flush pending " + PENDING.size());
        Pending p;
        while ((p = PENDING.poll()) != null)
            injectAndRun(p.id, p.method, p.path, p.body);
    }

    private static void injectAndRun(int id, String method, String path, String body)
    {
        if (sWebView == null)
            return;
        String js = "(function(){"
                + "var id=" + id + ";"
                + "var method=" + org.json.JSONObject.quote(method == null ? "GET" : method) + ";"
                + "var url=" + org.json.JSONObject.quote(path == null ? "" : path) + ";"
                + "var body=" + org.json.JSONObject.quote(body == null ? "" : body) + ";"
                + "var report=function(p){try{window.FuruiShidian.post(String(id),p);}catch(e){}};"
                + "try{"
                + "if(!window.__furuiShidianCall){"
                + "window.__furuiShidianCall=function(id,method,url,body){"
                + "var headers={'Client-Type':'web','x-scm-version':"
                + org.json.JSONObject.quote(XSCM_VERSION) + ",'accept':'application/json'};"
                + "var opts={method:method,headers:headers,credentials:'include'};"
                + "if(method!=='GET'&&body){headers['Content-Type']='application/json';opts.body=body;}"
                + "return fetch(url,opts).then(function(r){return r.text().then(function(t){"
                + "window.FuruiShidian.post(String(id),JSON.stringify({status:r.status,body:t}));"
                + "});}).catch(function(e){window.FuruiShidian.post(String(id),"
                + "JSON.stringify({status:0,error:String(e)}));});"
                + "};"
                + "}"
                + "window.__furuiShidianCall(id,method,url,body);"
                + "}catch(e){report(JSON.stringify({status:-1,error:String(e)}));}"
                + "})();";
        sWebView.evaluateJavascript(js, null);
        Log.i(TAG, "dispatch id=" + id + " " + method + " " + path);
    }
}
