#pragma once

#include <QObject>
#include <QString>
#include <QList>

class QWebSocket;
class QMediaPlayer;
class QAudioOutput;
class QTimer;

// Edge 在线神经语音（微软 Edge 朗读接口，免费、免 key）。
// 移植自 furuiPolyglot/src/core/edgetts，并做阅读器适配：
// · 中文优先语音表（zh/zh-TW/zh-HK），供书本文本朗读
// · speak/enqueue 支持语速（SSML prosody rate）
// · 每条播完发 paragraphDone(text) 信号，供 TtsController 推进段落/高亮
// 合成走 wss WebSocket（含 Sec-MS-GEC v2 DRM token，见 edgetoken.cpp），
// 产物为 mp3，写临时文件后用 QMediaPlayer 播放
// （Android 上 setSourceDevice(QBuffer) 常不出声）。speak() 清空队列立即播。
class EdgeTts : public QObject
{
    Q_OBJECT
public:
    static EdgeTts *instance();

    void speak(const QString &text, const QString &langCode, int ratePercent = 0);
    void enqueue(const QString &text, const QString &langCode, int ratePercent = 0);
    void stop();
    bool speaking() const { return m_speaking; }

    // 语言代码 → Edge 神经语音名
    static QString voiceFor(const QString &langCode);

signals:
    void speakingChanged();
    // 一条文本播放完毕（EndOfMedia），text 为该条内容
    void paragraphDone(const QString &text);
    // 本次合成/播放失败（网络断、DRM 拒绝、超时）。text 为失败的条目，
    // auto 模式下 TtsController 用它回退本机 TTS。
    void failed(const QString &text, const QString &reason);

private:
    explicit EdgeTts(QObject *parent = nullptr);
    void startNext();
    void synthesize(const QString &text, const QString &langCode, int ratePercent);
    void startPlayback();
    void clearTmp();
    void finishItem(bool success, const QString &reason = QString());
    void setSpeaking(bool on);

    QWebSocket *m_ws = nullptr;
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOut = nullptr;
    QTimer *m_timeout = nullptr;

    struct Item { QString text; QString lang; int rate = 0; };
    QList<Item> m_queue;
    Item m_current;
    QByteArray m_audio;
    QString m_tmpMp3;
    bool m_speaking = false;   // 合成或播放任一进行中
    bool m_busy = false;       // WebSocket 合成进行中
    bool m_playing = false;    // mp3 播放进行中
};
