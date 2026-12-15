package cn.furui.reader;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.provider.OpenableColumns;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import java.util.ArrayList;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

// 自定义 Activity：拦截音量键转发为 PageUp/PageDown（对应 legado 音量键翻页）。
// 开关由 Qt 侧 ReadConfig 通过 QJniObject 写入静态字段 sVolumeKeyPage。
public class FuruiActivity extends org.qtproject.qt.android.bindings.QtActivity
{
    // Qt 侧同步的"音量键翻页"开关；false 时音量键走系统默认（调音量）
    public static boolean sVolumeKeyPage = true;
    // 全面屏阅读开关（Qt 侧 PlatformAdapter.setImmersive 同步）
    public static boolean sImmersive = false;
    private static boolean sStatusBarHidden = false;
    // 阅读状态栏颜色：跟随阅读背景/顶部菜单；离开阅读页时由 Qt 侧恢复应用底色。
    private static int sStatusBarColor = 0xFFFAFAFA;
    private static boolean sDarkStatusIcons = true;
    // 底部系统导航栏底色（跟随 legado bottomBackground / 阅读页背景），0 表示不改。
    private static int sNavBarColor = 0;
    private static boolean sDarkNavIcons = true;
    // 当前 Activity 引用，供 Qt 侧静态方法使用（content URI 复制等）
    public static Activity sActivity;
    // 最近一次 WebView 登录的 URL（登录页 finish 前记录，供 Cookie 导出定位域名）。
    public static String sLastLoginUrl = null;

    // 启动内嵌 WebView 登录页；登录成功后由 LoginActivity 写 CookieManager 并回调这里。
    public static void openLoginPage(final String url)
    {
        if (sActivity == null || url == null || url.length() == 0)
            return;
        sLastLoginUrl = url;
        sActivity.runOnUiThread(new Runnable() {
            @Override public void run() {
                try {
                    Intent intent = new Intent(sActivity, LoginActivity.class);
                    intent.putExtra("url", url);
                    sActivity.startActivity(intent);
                } catch (Exception e) {
                    // 登录页启动失败不影响主流程，用户仍可在浏览器登录后手动粘贴 Cookie
                }
            }
        });
    }

    // 导出指定 URL 的 WebView Cookie（CookieManager 是进程级共享，登录页写入后这里可读）。
    public static String loginCookies(String url)
    {
        try {
            if (url == null || url.length() == 0)
                url = sLastLoginUrl;
            if (url == null || url.length() == 0)
                return "";
            android.webkit.CookieManager cm = android.webkit.CookieManager.getInstance();
            return cm.getCookie(url);
        } catch (Throwable t) {
            return "";
        }
    }

    // 清空指定 URL 域名下的登录 Cookie，便于重新登录。
    public static void clearLoginCookies(String url)
    {
        try {
            android.webkit.CookieManager cm = android.webkit.CookieManager.getInstance();
            if (url != null && url.length() > 0)
                cm.setCookie(url, null);
            else if (sLastLoginUrl != null)
                cm.setCookie(sLastLoginUrl, null);
        } catch (Throwable t) {
            // ignore
        }
    }

    @Override
    public void onCreate(android.os.Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);
        // 参考福瑞音乐 / legado：状态栏透明 + LAYOUT_FULLSCREEN，让 QML 窗口铺到
        // 状态栏与挖孔区下方，由 QML 自己画底色；否则全面屏手势机型上挖孔那条
        // 会露出一截系统底色（用户反馈「挖孔区域不能自绘」）。
        setupTransparentStatusBar();
        handleViewIntent(getIntent());
    }

    // 透明状态栏 + 挖孔 SHORT_EDGES：窗口可以延伸进挖孔区域，配合 QML 窗口底色
    // 把状态栏/挖孔条一起画出来。setDecorFitsSystemWindows(true) 与
    // LAYOUT_FULLSCREEN 的组合与福瑞音乐一致（真机验证过状态栏区域可由 QML 自绘）。
    @SuppressWarnings("deprecation")
    private void setupTransparentStatusBar()
    {
        try {
            Window window = getWindow();
            if (window == null)
                return;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                WindowManager.LayoutParams lp = window.getAttributes();
                lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
                window.setAttributes(lp);
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
                window.setDecorFitsSystemWindows(true);
            View decor = window.getDecorView();
            decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
            window.clearFlags(WindowManager.LayoutParams.FLAG_TRANSLUCENT_STATUS
                    | WindowManager.LayoutParams.FLAG_TRANSLUCENT_NAVIGATION);
            window.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.LOLLIPOP)
                window.setStatusBarColor(Color.TRANSPARENT);
        } catch (Throwable t) {
            // 个别 ROM 不支持时保持普通窗口，不影响使用
        }
    }

    @Override
    protected void onNewIntent(Intent intent)
    {
        super.onNewIntent(intent);
        handleViewIntent(intent);
    }

    // 文件关联：从文件管理器「用 FuruiReader 打开」时，把 TXT 复制到 files/incoming_book.txt，
    // 并把原始文件名写入 files/.incoming_book，Qt 启动后读取标记自动导入。
    private void handleViewIntent(Intent intent)
    {
        try {
            if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction()))
                return;
            Uri data = intent.getData();
            if (data == null)
                return;
            InputStream in;
            if ("content".equals(data.getScheme()))
                in = getContentResolver().openInputStream(data);
            else
                in = new FileInputStream(new File(data.getPath()));
            if (in == null)
                return;
            String name = data.getLastPathSegment();
            if (name == null || name.length() == 0)
                name = "导入书籍.txt";
            int dot = name.lastIndexOf('.');
            String ext = dot >= 0 ? name.substring(dot) : ".txt";
            File out = new File(getFilesDir(), "incoming_book" + ext);
            OutputStream fos = new FileOutputStream(out);
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0)
                fos.write(buf, 0, n);
            fos.close();
            in.close();
            FileOutputStream marker = new FileOutputStream(new File(getFilesDir(), ".incoming_book"));
            marker.write(name.getBytes("UTF-8"));
            marker.close();
        } catch (Throwable t) {
            // 文件关联失败不应影响正常启动
        }
    }

    @Override
    protected void onStart()
    {
        super.onStart();
        sActivity = this;
        applyImmersive(sImmersive);
        applyStatusBarVisibility(getWindow(), sStatusBarHidden);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus)
    {
        super.onWindowFocusChanged(hasFocus);
        // 切回前台 / 系统栏被手势唤出后，重新进入沉浸式
        if (hasFocus && sImmersive)
            applyImmersive(true);
        if (hasFocus)
            applyStatusBarVisibility(getWindow(), sStatusBarHidden);
    }

    // 全面屏阅读：保留顶部状态栏，只隐藏底部导航栏（对齐福瑞音乐的状态栏处理）。
    // 名称不能叫 setImmersive：Android API 35 的 Activity 已有同名实例方法，
    // Java 不允许子类用 static 方法隐藏它（javac: cannot override/hide）。
    public static void setImmersiveMode(final boolean enable)
    {
        sImmersive = enable;
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (activity instanceof FuruiActivity)
                    ((FuruiActivity) activity).applyImmersive(enable);
            }
        });
    }

    // Qt 侧在进入阅读页 / 切换阅读主题时传入当前背景色。
    public static void setReadingStatusBar(final int color)
    {
        sStatusBarColor = color;
        sDarkStatusIcons = isLightColor(color);
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (activity instanceof FuruiActivity)
                    ((FuruiActivity) activity).applyStatusBar();
            }
        });
    }

    // Qt 侧在切换主题 / 进入阅读页时传入底部 NavigationBar 底色。
    public static void setReadingNavBar(final int color)
    {
        sNavBarColor = color;
        sDarkNavIcons = isLightColor(color);
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (activity instanceof FuruiActivity)
                    ((FuruiActivity) activity).applyStatusBar();
            }
        });
    }

    private static boolean isLightColor(int color)
    {
        // sRGB 相对亮度：浅色背景用深色状态栏图标，夜间/深色背景用浅色图标。
        return androidx.core.graphics.ColorUtils.calculateLuminance(color) >= 0.5;
    }

    // 阅读时保持亮屏：0 默认 / 1-3 分钟 / 4 常亮。
    private static final Runnable clearKeepScreen = new Runnable() {
        @Override
        public void run() {
            Activity activity = sActivity;
            if (activity == null)
                return;
            Window window = activity.getWindow();
            if (window != null)
                window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }
    };

    public static void setKeepLight(final int mode)
    {
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Window window = activity.getWindow();
                if (window == null)
                    return;
                View decor = window.getDecorView();
                decor.removeCallbacks(clearKeepScreen);
                if (mode <= 0) {
                    window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                    return;
                }
                window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                if (mode <= 3)
                    decor.postDelayed(clearKeepScreen, mode * 60L * 1000L);
            }
        });
    }

    // 阅读时屏幕方向：0 跟随系统 / 1 竖屏 / 2 横屏 / 3 自动旋转 / 4 反向竖屏。
    public static void setScreenOrientation(final int mode)
    {
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                int orientation;
                switch (mode) {
                case 1:
                    orientation = ActivityInfo.SCREEN_ORIENTATION_PORTRAIT;
                    break;
                case 2:
                    orientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE;
                    break;
                case 3:
                    orientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR;
                    break;
                case 4:
                    orientation = ActivityInfo.SCREEN_ORIENTATION_REVERSE_PORTRAIT;
                    break;
                default:
                    orientation = ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED;
                    break;
                }
                activity.setRequestedOrientation(orientation);
            }
        });
    }

    // 选中正文分享：交给系统分享面板（微信/QQ/邮件等）。
    public static boolean shareText(final String text, final String title)
    {
        final Activity activity = sActivity;
        if (activity == null || text == null || text.length() == 0)
            return false;
        try {
            Intent intent = new Intent(Intent.ACTION_SEND);
            intent.setType("text/plain");
            intent.putExtra(Intent.EXTRA_TEXT, text);
            if (title != null && title.length() > 0)
                intent.putExtra(Intent.EXTRA_SUBJECT, title);
            activity.startActivity(Intent.createChooser(intent, "分享"));
            return true;
        } catch (Throwable t) {
            return false;
        }
    }

    private void applyStatusBar()
    {
        try {
            Window window = getWindow();
            if (window == null)
                return;
            View decor = window.getDecorView();
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.LOLLIPOP) {
                // 状态栏保持透明：底色由 QML 窗口背景统一绘制（含挖孔区），
                // sStatusBarColor 只用来决定图标明暗。若在这里重新涂成不透明色，
                // 全面屏手势机型上挖孔条又会变成系统底色。
                window.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
                window.setStatusBarColor(Color.TRANSPARENT);
                if (sNavBarColor != 0) {
                    window.setNavigationBarColor(sNavBarColor);
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
                        window.setNavigationBarContrastEnforced(false);
                }
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                WindowInsetsController controller = window.getInsetsController();
                if (controller != null) {
                    int mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                            | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
                    int appearance = (sDarkStatusIcons ? WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS : 0)
                            | (sDarkNavIcons ? WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS : 0);
                    controller.setSystemBarsAppearance(appearance, mask);
                }
            } else {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
                    int flags = decor.getSystemUiVisibility();
                    if (sDarkStatusIcons)
                        flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                    else
                        flags &= ~View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                        if (sDarkNavIcons)
                            flags |= View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                        else
                            flags &= ~View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                    }
                    decor.setSystemUiVisibility(flags);
                }
            }
        } catch (Throwable t) {
            // 个别 ROM 不支持时保持普通窗口，不影响阅读
        }
    }

    // 阅读「全屏」：单独控制顶部状态栏显隐。导航栏由 setImmersiveMode 控制。
    // WindowInsetsController.hide 在窗口失焦时会被系统撤销，因此记住目标状态，
    // onStart / onWindowFocusChanged 时重新应用。
    private static void applyStatusBarVisibility(Window window, boolean hidden)
    {
        if (window == null)
            return;
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                WindowInsetsController controller = window.getInsetsController();
                if (controller == null)
                    return;
                if (hidden)
                    controller.hide(WindowInsets.Type.statusBars());
                else
                    controller.show(WindowInsets.Type.statusBars());
            } else {
                View decor = window.getDecorView();
                int flags = decor.getSystemUiVisibility()
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN;
                if (hidden)
                    flags |= View.SYSTEM_UI_FLAG_FULLSCREEN;
                else
                    flags &= ~View.SYSTEM_UI_FLAG_FULLSCREEN;
                if (sDarkStatusIcons)
                    flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                decor.setSystemUiVisibility(flags);
            }
        } catch (Throwable t) {
            // 个别 ROM 不支持状态栏显隐时忽略
        }
    }

    public static void setStatusBarHidden(final boolean hidden)
    {
        sStatusBarHidden = hidden;
        final Activity activity = sActivity;
        if (activity == null)
            return;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (activity.getWindow() != null)
                        applyStatusBarVisibility(activity.getWindow(), hidden);
                } catch (Throwable t) {
                    // 个别 ROM 不支持状态栏显隐时忽略
                }
            }
        });
    }

    private void applyImmersive(boolean enable)
    {
        try {
            Window window = getWindow();
            if (window == null)
                return;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                // 内容始终避开状态栏；阅读时只隐藏导航栏，顶部系统信息栏保持可见。
                window.setDecorFitsSystemWindows(true);
                WindowInsetsController controller = window.getInsetsController();
                if (controller != null) {
                    if (sStatusBarHidden)
                        controller.hide(WindowInsets.Type.statusBars());
                    else
                        controller.show(WindowInsets.Type.statusBars());
                    if (enable) {
                        controller.setSystemBarsBehavior(
                            WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                        controller.hide(WindowInsets.Type.navigationBars());
                    } else {
                        controller.setSystemBarsBehavior(
                            WindowInsetsController.BEHAVIOR_DEFAULT);
                        controller.show(WindowInsets.Type.navigationBars());
                    }
                }
            } else {
                View decor = window.getDecorView();
                // LAYOUT_FULLSCREEN 必须保留：否则取消沉浸式时内容区会被系统
                // 重新挤回状态栏下方，挖孔条又露出来。
                int flags = View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN;
                if (enable)
                    flags |= View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                           | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY;
                if (sStatusBarHidden)
                    flags |= View.SYSTEM_UI_FLAG_FULLSCREEN;
                if (sDarkStatusIcons)
                    flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                decor.setSystemUiVisibility(flags);
            }
            applyStatusBar();
        } catch (Throwable t) {
            // 个别 ROM 不支持时保持普通窗口，不影响阅读
        }
    }

    // Android SAF 选择器返回 content:// URI，Qt/QML 无法直接读 —— 复制到应用 files 目录
    public static String copyUriToApp(String uriStr)
    {
        try {
            if (sActivity == null || uriStr == null || !uriStr.startsWith("content://"))
                return "";
            InputStream in = sActivity.getContentResolver().openInputStream(android.net.Uri.parse(uriStr));
            if (in == null)
                return "";
            File out = new File(sActivity.getFilesDir(), "bg_image");
            FileOutputStream fos = new FileOutputStream(out);
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0)
                fos.write(buf, 0, n);
            fos.close();
            in.close();
            return out.getAbsolutePath();
        } catch (Throwable t) {
            return "";
        }
    }

    // 本地书籍导入：SAF content://（或普通路径）复制到应用 files/imports/，
    // Qt/QML 侧拿到的永远是可用绝对路径；同名文件覆盖，重复导入同一本书不会堆积副本。
    public static String copyUriToBook(String uriStr)
    {
        try {
            if (sActivity == null || uriStr == null || uriStr.length() == 0)
                return "";
            InputStream in;
            String name = "import.txt";
            if (uriStr.startsWith("content://")) {
                Uri uri = Uri.parse(uriStr);
                in = sActivity.getContentResolver().openInputStream(uri);
                android.database.Cursor cursor = sActivity.getContentResolver().query(
                        uri, null, null, null, null);
                if (cursor != null) {
                    int idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                    if (idx >= 0 && cursor.moveToFirst()) {
                        String display = cursor.getString(idx);
                        if (display != null && display.length() > 0)
                            name = display;
                    }
                    cursor.close();
                }
            } else {
                File src = new File(uriStr);
                in = new FileInputStream(src);
                name = src.getName();
            }
            if (in == null)
                return "";
            name = name.replace('\\', '_').replace('/', '_');
            if (!name.contains("."))
                name += ".txt";
            File dir = new File(sActivity.getFilesDir(), "imports");
            if (!dir.exists())
                dir.mkdirs();
            File out = new File(dir, name);
            FileOutputStream fos = new FileOutputStream(out);
            byte[] buf = new byte[16384];
            int n;
            while ((n = in.read(buf)) > 0)
                fos.write(buf, 0, n);
            fos.close();
            in.close();
            return out.getAbsolutePath();
        } catch (Throwable t) {
            return "";
        }
    }

    // 意见反馈：把 SAF content:// 照片复制到应用 files/feedback/，供 FileProvider 分享。
    public static String copyUriToFeedback(String uriStr)
    {
        try {
            if (sActivity == null || uriStr == null || uriStr.length() == 0)
                return "";
            InputStream in;
            if (uriStr.startsWith("content://"))
                in = sActivity.getContentResolver().openInputStream(Uri.parse(uriStr));
            else
                in = new FileInputStream(new File(uriStr));
            if (in == null)
                return "";
            File dir = new File(sActivity.getFilesDir(), "feedback");
            if (!dir.exists())
                dir.mkdirs();
            File out = new File(dir, "photo_" + System.currentTimeMillis() + ".jpg");
            FileOutputStream fos = new FileOutputStream(out);
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0)
                fos.write(buf, 0, n);
            fos.close();
            in.close();
            return out.getAbsolutePath();
        } catch (Throwable t) {
            return "";
        }
    }

    // 意见反馈：把正文与附件（日志/照片）交给系统邮件应用发送。
    // joinedPaths 以 \n 分隔绝对路径，避免 JNI 侧构造 String[]。
    public static boolean sendFeedback(String body, String joinedPaths)
    {
        final Activity activity = sActivity;
        if (activity == null)
            return false;
        try {
            ArrayList<Uri> uris = new ArrayList<Uri>();
            if (joinedPaths != null && joinedPaths.length() > 0) {
                String[] paths = joinedPaths.split("\n");
                for (String p : paths) {
                    if (p == null || p.length() == 0)
                        continue;
                    File f = new File(p);
                    if (!f.exists())
                        continue;
                    uris.add(androidx.core.content.FileProvider.getUriForFile(
                        activity, activity.getPackageName() + ".qtprovider", f));
                }
            }
            Intent intent;
            if (uris.isEmpty())
                intent = new Intent(Intent.ACTION_SEND);
            else {
                intent = new Intent(Intent.ACTION_SEND_MULTIPLE);
                intent.putParcelableArrayListExtra(Intent.EXTRA_STREAM, uris);
            }
            intent.setType("message/rfc822");
            intent.putExtra(Intent.EXTRA_EMAIL, new String[] { "justrock@outlook.com" });
            intent.putExtra(Intent.EXTRA_SUBJECT, "福瑞阅读反馈");
            intent.putExtra(Intent.EXTRA_TEXT, body == null ? "" : body);
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            activity.startActivity(Intent.createChooser(intent, "选择邮件应用"));
            return true;
        } catch (Throwable t) {
            return false;
        }
    }

    // Qt 侧读取顶部安全区用：返回状态栏高度的物理像素值。
    // 比 WindowInsets 的首次上报更可靠（部分 ROM 冷启动会先给一个偏大的值）。
    public static int statusBarHeightPx()
    {
        Activity activity = sActivity;
        if (activity == null)
            return 0;
        try {
            int id = activity.getResources()
                    .getIdentifier("status_bar_height", "dimen", "android");
            if (id > 0)
                return activity.getResources().getDimensionPixelSize(id);
        } catch (Throwable t) {
            // 读取失败时由 Qt 侧回退到默认 24dp
        }
        return 0;
    }

    // Qt 侧读取底部导航栏高度用（三键导航机型）：沉浸阅读时导航栏已隐藏，返回 0。
    public static int navigationBarHeightPx()
    {
        Activity activity = sActivity;
        if (activity == null || sImmersive)
            return 0;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsets insets = activity.getWindow().getDecorView().getRootWindowInsets();
            if (insets != null)
                return insets.getInsets(WindowInsets.Type.navigationBars()).bottom;
        }
        try {
            int id = activity.getResources()
                    .getIdentifier("navigation_bar_height", "dimen", "android");
            if (id > 0)
                return activity.getResources().getDimensionPixelSize(id);
        } catch (Throwable t) {
            // 读取失败时不做底部留白，由窗口底色兜底
        }
        return 0;
    }

    private static KeyEvent replaceKey(KeyEvent event, int newKeyCode)
    {
        KeyEvent copy = new KeyEvent(event.getDownTime(), event.getEventTime(),
                                     event.getAction(), newKeyCode,
                                     event.getRepeatCount(), event.getMetaState());
        return copy;
    }

    private boolean forwardVolume(KeyEvent event)
    {
        if (!sVolumeKeyPage)
            return false;
        final int keyCode = event.getKeyCode();
        int newKey;
        if (keyCode == KeyEvent.KEYCODE_VOLUME_UP)
            newKey = KeyEvent.KEYCODE_PAGE_UP;
        else if (keyCode == KeyEvent.KEYCODE_VOLUME_DOWN)
            newKey = KeyEvent.KEYCODE_PAGE_DOWN;
        else
            return false;
        // 替换为翻页键后交给 QtActivityBase.dispatchKeyEvent（Qt 输入管线）
        try {
            return dispatchKeyEvent(replaceKey(event, newKey));
        } catch (Throwable t) {
            return false;
        }
    }

    @Override
    public boolean onKeyDown(int keyCode, KeyEvent event)
    {
        if (keyCode == KeyEvent.KEYCODE_VOLUME_UP
            || keyCode == KeyEvent.KEYCODE_VOLUME_DOWN) {
            if (forwardVolume(event))
                return true;
        }
        return super.onKeyDown(keyCode, event);
    }

    @Override
    public boolean onKeyUp(int keyCode, KeyEvent event)
    {
        if (keyCode == KeyEvent.KEYCODE_VOLUME_UP
            || keyCode == KeyEvent.KEYCODE_VOLUME_DOWN) {
            if (forwardVolume(event))
                return true;
        }
        return super.onKeyUp(keyCode, event);
    }
}
