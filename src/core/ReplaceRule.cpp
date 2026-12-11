#include "ReplaceRule.h"
#include "Settings.h"

#include <QCollator>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>

namespace {

QString firstNonEmpty(const QVariantMap &m, const QString &a, const QString &b)
{
    const QVariant v = m.value(a);
    if (!v.isNull() && !v.toString().isEmpty())
        return v.toString();
    return m.value(b).toString();
}

// legado 沿用 Java 的 $1 / $2 捕获组写法，Qt 的 QRegularExpression 用 \\1 / \\2。
static QString legadoToQtReplacement(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (int i = 0; i < s.size(); ++i) {
        if (s.at(i) == QLatin1Char('$') && i + 1 < s.size()
            && s.at(i + 1).isDigit()) {
            out += QLatin1Char('\\');
            out += s.at(++i);
        } else {
            out += s.at(i);
        }
    }
    return out;
}

bool scopeMatches(const QString &scope, const QString &sourceUrl)
{
    if (scope.trimmed().isEmpty() || scope.trimmed() == QLatin1String("*"))
        return true;
    if (sourceUrl.isEmpty())
        return false;
    const QStringList parts = scope.split(QRegularExpression(QStringLiteral("[,;\\s]+")),
                                          Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        if (p == sourceUrl)
            return true;
    }
    return false;
}

} // namespace

QVariantMap ReplaceRule::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), id);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("group"), group);
    m.insert(QStringLiteral("pattern"), pattern);
    m.insert(QStringLiteral("replacement"), replacement);
    m.insert(QStringLiteral("scope"), scope);
    m.insert(QStringLiteral("scopeTitle"), scopeTitle);
    m.insert(QStringLiteral("scopeContent"), scopeContent);
    m.insert(QStringLiteral("isEnabled"), enabled);
    m.insert(QStringLiteral("enabled"), enabled);
    m.insert(QStringLiteral("isRegex"), isRegex);
    m.insert(QStringLiteral("sortOrder"), order);
    m.insert(QStringLiteral("timeoutMillisecond"), timeoutMs);
    return m;
}

ReplaceRule ReplaceRule::fromMap(const QVariantMap &m)
{
    ReplaceRule r;
    r.id = firstNonEmpty(m, QStringLiteral("id"), QStringLiteral("ruleId"));
    if (r.id.isEmpty())
        r.id = QString::number(QDateTime::currentMSecsSinceEpoch());
    r.name = firstNonEmpty(m, QStringLiteral("name"), QStringLiteral("ruleName"));
    r.group = m.value(QStringLiteral("group")).toString();
    r.pattern = m.value(QStringLiteral("pattern")).toString();
    r.replacement = m.value(QStringLiteral("replacement")).toString();
    r.scope = m.value(QStringLiteral("scope")).toString();
    r.scopeTitle = m.value(QStringLiteral("scopeTitle"), false).toBool();
    r.scopeContent = m.value(QStringLiteral("scopeContent"), true).toBool();
    r.enabled = m.value(QStringLiteral("isEnabled"),
                        m.value(QStringLiteral("enabled"), true)).toBool();
    r.isRegex = m.value(QStringLiteral("isRegex"), true).toBool();
    r.order = m.value(QStringLiteral("sortOrder"), m.value(QStringLiteral("order"), 0)).toInt();
    r.timeoutMs = m.value(QStringLiteral("timeoutMillisecond"), 3000).toLongLong();
    return r;
}

QString ReplaceRule::displayName() const
{
    return group.isEmpty() ? name : name + QStringLiteral(" (") + group + QLatin1Char(')');
}

bool ReplaceRule::isValid() const
{
    if (pattern.isEmpty())
        return false;
    return !isRegex || QRegularExpression(pattern).isValid();
}

QString applyReplaceRules(const QString &text, const QVector<ReplaceRule> &rules,
                          bool forTitle, const QString &sourceUrl)
{
    QVector<ReplaceRule> active;
    for (const ReplaceRule &r : rules) {
        if (!r.enabled || r.pattern.isEmpty())
            continue;
        if (forTitle ? !r.scopeTitle : !r.scopeContent)
            continue;
        if (!scopeMatches(r.scope, sourceUrl))
            continue;
        active << r;
    }
    std::sort(active.begin(), active.end(), [](const ReplaceRule &a, const ReplaceRule &b) {
        if (a.order != b.order)
            return a.order < b.order;
        return a.id < b.id;
    });

    QString out = text;
    for (const ReplaceRule &r : active) {
        if (r.isRegex) {
            const QRegularExpression re(r.pattern);
            if (re.isValid())
                out.replace(re, legadoToQtReplacement(r.replacement));
        } else {
            out.replace(r.pattern, r.replacement);
        }
    }
    return out;
}

QString previewReplaceRule(const QString &text, const QString &pattern,
                           const QString &replacement, bool isRegex, QString *error)
{
    if (error)
        error->clear();
    if (pattern.isEmpty())
        return text;
    if (!isRegex)
        return QString(text).replace(pattern, replacement);
    const QRegularExpression re(pattern);
    if (!re.isValid()) {
        if (error)
            *error = re.errorString();
        return text;
    }
    return QString(text).replace(re, legadoToQtReplacement(replacement));
}

ReplaceRuleStore::ReplaceRuleStore()
{
    load();
}

ReplaceRuleStore *ReplaceRuleStore::instance()
{
    static ReplaceRuleStore *s = nullptr;
    if (!s)
        s = new ReplaceRuleStore;
    return s;
}

void ReplaceRuleStore::load()
{
    m_rules.clear();
    QFile f(Settings::filePath(QStringLiteral("replaceRules.json")));
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    QJsonArray arr;
    if (doc.isArray())
        arr = doc.array();
    else if (doc.isObject())
        arr = doc.object().value(QStringLiteral("replaceRules")).toArray();
    for (const QJsonValue &v : arr)
        m_rules << ReplaceRule::fromMap(v.toObject().toVariantMap());
}

void ReplaceRuleStore::setRules(const QVector<ReplaceRule> &rules)
{
    m_rules = rules;
    save();
}

void ReplaceRuleStore::add(const ReplaceRule &r)
{
    m_rules << r;
    save();
}

void ReplaceRuleStore::update(int index, const ReplaceRule &r)
{
    if (index >= 0 && index < m_rules.size())
        m_rules[index] = r;
    save();
}

void ReplaceRuleStore::remove(int index)
{
    if (index >= 0 && index < m_rules.size())
        m_rules.removeAt(index);
    save();
}

void ReplaceRuleStore::save() const
{
    QJsonArray arr;
    for (const ReplaceRule &r : m_rules)
        arr.append(QJsonObject::fromVariantMap(r.toMap()));
    QFile f(Settings::filePath(QStringLiteral("replaceRules.json")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
        f.close();
    }
}

ReplaceRuleListModel::ReplaceRuleListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ReplaceRuleListModel::count() const
{
    return ReplaceRuleStore::instance()->rules().size();
}

int ReplaceRuleListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ReplaceRuleStore::instance()->rules().size();
}

QVariant ReplaceRuleListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();
    const QVector<ReplaceRule> &rules = ReplaceRuleStore::instance()->rules();
    if (index.row() < 0 || index.row() >= rules.size())
        return QVariant();
    const ReplaceRule &r = rules.at(index.row());
    switch (role) {
    case IdRole: return r.id;
    case NameRole: return r.displayName();
    case GroupRole: return r.group;
    case PatternRole: return r.pattern;
    case ReplacementRole: return r.replacement;
    case ScopeRole: return r.scope;
    case ScopeTitleRole: return r.scopeTitle;
    case ScopeContentRole: return r.scopeContent;
    case EnabledRole: return r.enabled;
    case IsRegexRole: return r.isRegex;
    case OrderRole: return r.order;
    default: return QVariant();
    }
}

QHash<int, QByteArray> ReplaceRuleListModel::roleNames() const
{
    QHash<int, QByteArray> names;
    names.insert(IdRole, "id");
    names.insert(NameRole, "name");
    names.insert(GroupRole, "group");
    names.insert(PatternRole, "pattern");
    names.insert(ReplacementRole, "replacement");
    names.insert(ScopeRole, "scope");
    names.insert(ScopeTitleRole, "scopeTitle");
    names.insert(ScopeContentRole, "scopeContent");
    names.insert(EnabledRole, "enabled");
    names.insert(IsRegexRole, "isRegex");
    names.insert(OrderRole, "order");
    return names;
}

QVariantMap ReplaceRuleListModel::get(int row) const
{
    const QVector<ReplaceRule> &rules = ReplaceRuleStore::instance()->rules();
    if (row < 0 || row >= rules.size())
        return QVariantMap();
    return rules.at(row).toMap();
}

void ReplaceRuleListModel::refresh()
{
    beginResetModel();
    endResetModel();
    emit countChanged();
}
