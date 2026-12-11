#pragma once
#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

class QJSEngine;

// rule 执行期临时变量，对应 legado 的 java.get/put 与模板变量。
class RuleJsBridge : public QObject {
    Q_OBJECT
public:
    explicit RuleJsBridge(QVariantMap *vars, QObject *parent = nullptr);
    Q_INVOKABLE QString get(const QString &key) const;
    Q_INVOKABLE void put(const QString &key, const QString &value);
    Q_INVOKABLE void log(const QString &msg);
    Q_INVOKABLE QString connect(const QString &url, const QString &header = QString());
    Q_INVOKABLE QString ajax(const QString &url, const QString &header = QString());
private:
    QVariantMap *m_vars;
};

namespace RuleEngine {

struct Context {
    QString content;                 // HTML 或 JSON 原文
    QString baseUrl;
    QVariantMap vars;                // searchKey / page / java.put 的变量
    QVariantMap source;
    QVariantMap book;
    QVariantMap chapter;
};

// 列表规则：bookList / chapterList，返回每一项的 HTML 片段或 JSON 文本
QVariantList evalList(const QString &rule, const Context &ctx);
QVariantList evalElements(const QString &rule, const Context &ctx);
// 取值规则：name / author / chapterUrl / content ...
QString evalFirst(const QString &rule, const Context &ctx);
// 对单条规则结果做 js / replace / 属性后缀处理
QString evalOn(const QString &rule, const QVariant &item, const Context &ctx);

QString htmlToText(const QString &html);
// 合并软换行：单个换行（HTML 里的 <br>）属于同一段，只有空行才分段
QString mergeSoftLines(const QString &text);
QString fillTemplate(const QString &tpl, const Context &ctx);
QString absoluteUrl(const QString &base, const QString &relative);
QString runJs(const QString &code, const Context &ctx, const QString &result);

} // namespace RuleEngine
