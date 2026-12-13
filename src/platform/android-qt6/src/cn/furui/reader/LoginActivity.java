package cn.furui.reader;

import android.app.Activity;
import android.os.Bundle;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.CookieManager;
import android.webkit.WebChromeClient;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

// 书源登录页：内嵌 WebView 打开书源 loginUrl，用户在页面内完成登录（含验证码），
// 点击「完成登录」后把 CookieManager 中的会话 Cookie 落库到当前书源并关闭页面。
public class LoginActivity extends Activity
{
    private WebView webView;
    private String loginUrl;

    @Override
    public void onCreate(Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);
        loginUrl = getIntent().getStringExtra("url");
        if (loginUrl == null || loginUrl.length() == 0) {
            finish();
            return;
        }
        setTitle("书源登录");

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setLayoutParams(new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        TextView tip = new TextView(this);
        tip.setText("在页面中完成登录（含验证码），然后点「完成登录」保存凭据");
        tip.setPadding(16, 12, 16, 12);
        root.addView(tip, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        webView = new WebView(this);
        WebSettings settings = webView.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setJavaScriptCanOpenWindowsAutomatically(true);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        settings.setUserAgentString("Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
                + "(KHTML, like Gecko) Chrome/120.0.0.0 Mobile Safari/537.36");
        webView.setWebViewClient(new WebViewClient());
        webView.setWebChromeClient(new WebChromeClient());
        try {
            webView.loadUrl(loginUrl);
        } catch (Throwable t) {
            Toast.makeText(this, "登录页加载失败，可用浏览器登录后手动粘贴 Cookie", Toast.LENGTH_LONG).show();
        }
        root.addView(webView, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));

        Button done = new Button(this);
        done.setText("完成登录");
        done.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { finishWithCookies(); }
        });
        root.addView(done, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        setContentView(root);
    }

    private void finishWithCookies()
    {
        try {
            String cookies = CookieManager.getInstance().getCookie(webView.getUrl());
            if (cookies == null || cookies.length() == 0)
                cookies = CookieManager.getInstance().getCookie(loginUrl);
            FuruiActivity.sLastLoginUrl = webView.getUrl();
            if (cookies != null && cookies.length() > 0)
                Toast.makeText(this, "已保存登录 Cookie", Toast.LENGTH_SHORT).show();
            else
                Toast.makeText(this, "未取到 Cookie，请确认已登录或手动粘贴", Toast.LENGTH_LONG).show();
        } catch (Throwable t) {
            // ignore
        }
        finish();
    }

    @Override
    public void onBackPressed()
    {
        finishWithCookies();
    }

    @Override
    protected void onDestroy()
    {
        if (webView != null) {
            webView.destroy();
            webView = null;
        }
        super.onDestroy();
    }
}
