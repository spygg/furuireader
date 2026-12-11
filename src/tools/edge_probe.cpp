// EdgeTts 端到端自检：合成（WebSocket + Sec-MS-GEC）→ mp3 → QMediaPlayer 播放
// → paragraphDone 信号。扬声器出声；无网络/DRM 拒绝时打印失败原因。
#include "../core/edgetts.h"
#include <QCoreApplication>
#include <QTimer>
#include <cstdio>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    bool done = false;
    QTimer::singleShot(30000, [&]() {
        if (!done) {
            qWarning("TIMEOUT: EdgeTts 30s 内未完成");
            app.exit(2);
        }
    });

    EdgeTts *tts = EdgeTts::instance();
    QObject::connect(tts, &EdgeTts::paragraphDone, [&](const QString &text) {
        qInfo("PASS: paragraphDone '%s' (合成+播放闭环成功)", qPrintable(text.left(20)));
        done = true;
        QTimer::singleShot(200, [&]() { app.exit(0); });
    });
    QObject::connect(tts, &EdgeTts::failed, [&](const QString &, const QString &reason) {
        qWarning("FAIL: %s", qPrintable(reason));
        app.exit(1);
    });
    QObject::connect(tts, &EdgeTts::speakingChanged, [&]() {
        qInfo("speaking=%d", tts->speaking() ? 1 : 0);
    });

    tts->speak(QStringLiteral("你好，这是 FuruiReader 的在线语音朗读测试。"),
               QStringLiteral("zh"), 100);

    return app.exec();
}
