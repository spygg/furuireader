#include "TtsController.h"
#include "Settings.h"
#include <QSettings>
#include <QTimer>
#if FURUI_HAS_TTS
#include <QTextToSpeech>
#endif
#if FURUI_HAVE_EDGE_TTS
#include "edgetts.h"
#endif

// 无 TextToSpeech 模块时本机降级：仍可用 Edge 在线朗读（见下）

namespace {
// 阅读文本语言 → Edge 语音代码（简繁粗判）
QString langForText(const QString &text)
{
    for (const QChar &ch : text) {
        // 常见繁体字特征区段：數/書/語/讀 等（U+4E00 起散布，粗判即可）
        if (ch.unicode() == 0x8B80 || ch.unicode() == 0x7B46 || ch.unicode() == 0x53E3
            || ch.unicode() == 0x7063 || ch.unicode() == 0x9F8D)
            return QStringLiteral("zh-TW");
    }
    return QStringLiteral("zh");
}
} // namespace

TtsController::TtsController(QObject *parent)
    : QObject(parent)
{
#if FURUI_HAS_TTS
    initEngine();
#endif
#if FURUI_HAVE_EDGE_TTS
    if (EdgeTts::instance()) {
        connect(EdgeTts::instance(), &EdgeTts::paragraphDone, this, [this](const QString &text) {
            Q_UNUSED(text);
            // 一段播完，推进下一段（与 stateChanged(Ready) 同逻辑）
            if (!m_sessionActive)
                return;
            if (m_currentParagraph + 1 < m_paragraphs.size()) {
                ++m_currentParagraph;
                speakCurrent();
            } else {
                m_sessionActive = false;
                emit finished();
            }
            emit stateChanged();
        });
        connect(EdgeTts::instance(), &EdgeTts::failed, this, [this](const QString &text, const QString &reason) {
            if (!m_sessionActive || !m_onEdge)
                return;
            // auto 模式回退本机；edge 模式仅报错
            qWarning("[TTS] Edge 在线失败：%s", qPrintable(reason));
            m_onEdge = false;
#if FURUI_HAS_TTS
            if (ttsMode() != QStringLiteral("edge") && m_speech) {
                speakLocalCurrent();
                return;
            }
#endif
            m_sessionActive = false;
            emit error(QStringLiteral("在线朗读失败：") + reason);
            emit stateChanged();
        });
        connect(EdgeTts::instance(), &EdgeTts::speakingChanged, this, [this] {
            emit stateChanged();
        });
    }
#endif
}

#if FURUI_HAS_TTS
void TtsController::initEngine()
{
    // Android 上 TextToSpeech 引擎异步初始化，且 APK 可能同时带 mock 插件：
    // 显式优先选 android 引擎；voices 可能为空不能判定不可用（say 时再试）。
    const QStringList engines = QTextToSpeech::availableEngines();
    QString pick;
#ifdef Q_OS_ANDROID
    if (engines.contains(QStringLiteral("android")))
        pick = QStringLiteral("android");
#endif
    if (pick.isEmpty() && !engines.isEmpty())
        pick = engines.first();
    m_speech = pick.isEmpty() ? nullptr : new QTextToSpeech(pick, this);
    m_engineName = m_speech ? m_speech->engine() : pick;
    m_localAvailable = m_speech != nullptr;
    if (!m_localAvailable)
        qWarning("[TTS] 本机无可用语音引擎: engines=%s", qPrintable(engines.join(u',')));

    connect(m_speech, &QTextToSpeech::stateChanged, this,
            [this](QTextToSpeech::State state) {
        if (state == QTextToSpeech::Speaking && m_sayWatchdog)
            m_sayWatchdog->stop();
        // 本机模式：一段读完自动进入下一段（暂停/手动停止除外）
        if (!m_onEdge && state == QTextToSpeech::Ready && m_sessionActive) {
            if (m_currentParagraph + 1 < m_paragraphs.size()) {
                ++m_currentParagraph;
                speakCurrent();
                return;
            }
            m_sessionActive = false;
            emit finished();
        }
        emit stateChanged();
    });
    connect(m_speech, &QTextToSpeech::errorOccurred, this,
            [this](QTextToSpeech::ErrorReason, const QString &msg) {
        if (m_sayWatchdog)
            m_sayWatchdog->stop();
        if (m_onEdge)
            return;
        // 本机合成失败（常见：Android 引擎绑定失败）——标记不可用，后续段落走在线
        m_localAvailable = false;
        emit stateChanged();
#if FURUI_HAVE_EDGE_TTS
        if (ttsMode() == QStringLiteral("auto") && m_sessionActive
                && EdgeTts::instance()) {
            m_onEdge = true;
            emit paragraphChanged(m_currentParagraph);
            EdgeTts::instance()->speak(m_paragraphs.at(m_currentParagraph),
                                       langForText(m_paragraphs.at(m_currentParagraph)),
                                       int(m_speed * 100.0));
            return;
        }
#endif
        m_sessionActive = false;
        emit error(msg);
        emit stateChanged();
    });

    // 部分 ROM 上本机引擎初始化/绑定失败时 Qt 不一定会发 errorOccurred（日志里
    // 只有 "say() result: -1"）。用看门狗兜底：say 后迟迟不进入 Speaking 就判定
    // 本机不可用，auto 模式自动切到 Edge 在线朗读。
    m_sayWatchdog = new QTimer(this);
    m_sayWatchdog->setSingleShot(true);
    m_sayWatchdog->setInterval(2200);
    connect(m_sayWatchdog, &QTimer::timeout, this, [this] {
        if (!m_sessionActive || m_onEdge)
            return;
        if (m_speech && m_speech->state() == QTextToSpeech::Speaking)
            return;
        qWarning("[TTS] 本机引擎无响应，尝试在线朗读");
        m_localAvailable = false;
        emit stateChanged();
#if FURUI_HAVE_EDGE_TTS
        if (ttsMode() != QStringLiteral("local") && EdgeTts::instance()
                && m_currentParagraph >= 0 && m_currentParagraph < m_paragraphs.size()) {
            m_onEdge = true;
            emit paragraphChanged(m_currentParagraph);
            EdgeTts::instance()->speak(m_paragraphs.at(m_currentParagraph),
                                       langForText(m_paragraphs.at(m_currentParagraph)),
                                       int(m_speed * 100.0));
            return;
        }
#endif
        m_sessionActive = false;
        emit error(QStringLiteral("本机语音引擎无响应，可切换到在线语音"));
        emit stateChanged();
    });
}
#endif

QString TtsController::ttsMode() const
{
    const QString mode = Settings::string(QStringLiteral("ttsMode"), QStringLiteral("auto"));
    if (mode == QLatin1String("local") || mode == QLatin1String("edge"))
        return mode;
    return QStringLiteral("auto");
}

void TtsController::setTtsMode(const QString &mode)
{
    Settings::setValue(QStringLiteral("ttsMode"),
                       mode == QLatin1String("local") || mode == QLatin1String("edge")
                           ? mode : QStringLiteral("auto"));
    emit ttsModeChanged();
}

bool TtsController::edgeAvailable() const
{
#if FURUI_HAVE_EDGE_TTS
    return true;
#else
    return false;
#endif
}

QString TtsController::edgeVoiceName() const
{
#if FURUI_HAVE_EDGE_TTS
    return EdgeTts::voiceFor(QStringLiteral("zh"));
#else
    return QString();
#endif
}

bool TtsController::available() const
{
    return m_localAvailable || edgeAvailable();
}

bool TtsController::preferEdge() const
{
    const QString mode = ttsMode();
    if (mode == QLatin1String("local"))
        return false;
    if (mode == QLatin1String("edge"))
        return true;
    // auto：本机没引擎才走在线
    return !m_localAvailable;
}

bool TtsController::speaking() const
{
#if FURUI_HAVE_EDGE_TTS
    if (m_onEdge && EdgeTts::instance() && EdgeTts::instance()->speaking())
        return true;
#endif
#if FURUI_HAS_TTS
    return m_speech && m_speech->state() == QTextToSpeech::Speaking;
#else
    return false;
#endif
}

bool TtsController::paused() const
{
#if FURUI_HAS_TTS
    return !m_onEdge && m_speech && m_speech->state() == QTextToSpeech::Paused;
#else
    return m_edgePaused;
#endif
}

void TtsController::setSpeed(double v)
{
    const double clamped = qBound(0.5, v, 2.5);
    if (clamped == m_speed)
        return;
    m_speed = clamped;
    if (m_speech)
        m_speech->setRate((clamped - 1.0) / 2.0);   // Qt rate -1.0~1.0，1 为原速映射 0
    emit speedChanged();
}

void TtsController::speakParagraphs(const QStringList &paragraphs, int fromParagraph)
{
    m_paragraphs = paragraphs;
    m_currentParagraph = qBound(-1, fromParagraph, paragraphs.size() - 1);
    m_paused = false;
    if (!available()) {
        emit error(QStringLiteral("当前环境没有可用的 TTS 引擎"));
        return;
    }
    m_sessionActive = true;
    speakCurrent();
}

void TtsController::speakCurrent()
{
    if (m_currentParagraph < 0 || m_currentParagraph >= m_paragraphs.size()) {
        m_sessionActive = false;
        emit finished();
        return;
    }
    const QString text = m_paragraphs.at(m_currentParagraph);
    if (text.trimmed().isEmpty()) {
        if (m_currentParagraph + 1 < m_paragraphs.size()) {
            ++m_currentParagraph;
            speakCurrent();
            return;
        }
        m_sessionActive = false;
        emit finished();
        return;
    }
    m_onEdge = preferEdge();
    emit paragraphChanged(m_currentParagraph);
    emit stateChanged();
    if (m_onEdge) {
#if FURUI_HAVE_EDGE_TTS
        // Qt rate 0.5~2.5 → SSML 百分比 50~250
        EdgeTts::instance()->speak(text, langForText(text), int(m_speed * 100.0));
        return;
#endif
    }
#if FURUI_HAS_TTS
    if (m_speech) {
        speakLocalCurrent();
        return;
    }
#endif
    m_sessionActive = false;
    emit error(QStringLiteral("没有可用的 TTS 引擎"));
}

void TtsController::speakLocalCurrent()
{
#if FURUI_HAS_TTS
    if (!m_speech)
        return;
    m_speech->setRate((m_speed - 1.0) / 2.0);
    if (m_sayWatchdog)
        m_sayWatchdog->start();
    m_speech->say(m_paragraphs.at(m_currentParagraph));
#endif
}

void TtsController::pause()
{
#if FURUI_HAVE_EDGE_TTS
    if (m_onEdge && EdgeTts::instance() && EdgeTts::instance()->speaking()) {
        // Edge 无暂停能力：记住位置待续
        EdgeTts::instance()->stop();
        m_edgePaused = true;
        emit stateChanged();
        return;
    }
#endif
#if FURUI_HAS_TTS
    if (m_speech && m_speech->state() == QTextToSpeech::Speaking) {
        m_speech->pause();
        emit stateChanged();
    }
#endif
}

void TtsController::resume()
{
    if (m_edgePaused) {
        m_edgePaused = false;
        if (m_currentParagraph >= 0 && m_sessionActive) {
            speakCurrent();
            return;
        }
    }
#if FURUI_HAS_TTS
    if (m_speech && m_speech->state() == QTextToSpeech::Paused) {
        m_speech->resume();
        emit stateChanged();
        return;
    }
    if (m_speech && m_localAvailable && m_currentParagraph >= 0 && m_sessionActive) {
        speakCurrent();
    }
#endif
}

void TtsController::stop()
{
    m_sessionActive = false;
    if (m_sayWatchdog)
        m_sayWatchdog->stop();
    m_currentParagraph = -1;
    m_onEdge = false;
    m_edgePaused = false;
#if FURUI_HAVE_EDGE_TTS
    if (EdgeTts::instance())
        EdgeTts::instance()->stop();
#endif
#if FURUI_HAS_TTS
    if (m_speech)
        m_speech->stop();
#endif
    emit stateChanged();
}

void TtsController::prevParagraph()
{
    if (m_paragraphs.isEmpty())
        return;
    m_currentParagraph = qMax(0, m_currentParagraph - 1);
    if (m_sessionActive && available()) {
        speakCurrent();
    } else {
        emit paragraphChanged(m_currentParagraph);
    }
}

void TtsController::nextParagraph()
{
    if (m_paragraphs.isEmpty())
        return;
    if (m_currentParagraph + 1 >= m_paragraphs.size()) {
        m_sessionActive = false;
        emit finished();
        return;
    }
    ++m_currentParagraph;
    if (m_sessionActive && available()) {
        speakCurrent();
    } else {
        emit paragraphChanged(m_currentParagraph);
    }
}
