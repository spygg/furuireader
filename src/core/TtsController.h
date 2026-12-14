#pragma once
// 语音朗读控制器 —— 对应 legado ReadAloudService / TTSReadAloudService。
// 本机走 QtTextToSpeech（Windows SAPI / Android 系统 TTS / macOS AVSpeech），
// 无引擎或用户选择"在线"时走 Edge 在线神经语音（edgetts，免费免 key）。
// 段落由分页器提供，朗读进度回传 QML 同步翻页 + 段落高亮。
#include <QObject>
#include <QStringList>
#include <QVector>

class QTextToSpeech;
class QTimer;

class TtsController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool speaking READ speaking NOTIFY stateChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY stateChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged) // 0.5~2.5，1 为原速
    Q_PROPERTY(int currentParagraph READ currentParagraph NOTIFY paragraphChanged)
    Q_PROPERTY(QString engineName READ engineName NOTIFY stateChanged)
    // 引擎模式：auto=本机优先（无引擎回退在线）/ local=仅本机 / edge=仅在线（对应 legado 系统/在线朗读）
    Q_PROPERTY(QString ttsMode READ ttsMode WRITE setTtsMode NOTIFY ttsModeChanged)

public:
    explicit TtsController(QObject *parent = nullptr);

    bool available() const;
    bool speaking() const;
    bool paused() const;
    double speed() const { return m_speed; }
    void setSpeed(double v);
    int currentParagraph() const { return m_currentParagraph; }
    QString engineName() const { return m_engineName; }
    QString ttsMode() const;
    void setTtsMode(const QString &mode);
    // 本机引擎是否存在（朗读面板据此提示）
    Q_INVOKABLE bool localAvailable() const { return m_localAvailable; }
    Q_INVOKABLE bool edgeAvailable() const;
    Q_INVOKABLE QString edgeVoiceName() const;

    // 载入章节段落并从 fromParagraph 开始朗读
    Q_INVOKABLE void speakParagraphs(const QStringList &paragraphs, int fromParagraph);
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void prevParagraph();
    Q_INVOKABLE void nextParagraph();

signals:
    void stateChanged();
    void speedChanged();
    void paragraphChanged(int paragraph);
    void ttsModeChanged();
    void finished();
    void error(const QString &message);

private:
    void speakCurrent();
    void speakLocalCurrent();
    void initEngine();
    // 本段落走 Edge 在线：mode=edge，或 auto 且本机无引擎
    bool preferEdge() const;

    QTextToSpeech *m_speech = nullptr;
    QTimer *m_sayWatchdog = nullptr;
    QStringList m_paragraphs;
    int m_currentParagraph = -1;
    double m_speed = 1.0;
    bool m_localAvailable = false;
    bool m_paused = false;
    bool m_pendingStart = false;
    bool m_sessionActive = false;
    bool m_onEdge = false;         // 当前段落正在用 Edge 播放
    bool m_edgePaused = false;     // Edge 播放中执行了暂停（无暂停能力，记住待续）
    QString m_engineName;
};
