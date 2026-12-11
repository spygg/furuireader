#pragma once
// 正文替换净化规则：字段与 legado 的 ReplaceRule 实体对齐，
// 规则文件 replaceRules.json 可直接与阅读 App 互相导入导出。
#include <QAbstractListModel>
#include <QString>
#include <QVariantMap>
#include <QVector>

struct ReplaceRule {
    QString id;
    QString name;
    QString group;
    QString pattern;
    QString replacement;
    QString scope;             // 空 / * = 全局；否则为逗号分隔的书源 URL
    bool scopeTitle = false;
    bool scopeContent = true;
    bool enabled = true;
    bool isRegex = true;
    int order = 0;
    qint64 timeoutMs = 3000;

    QVariantMap toMap() const;
    static ReplaceRule fromMap(const QVariantMap &m);
    QString displayName() const;
    bool isValid() const;
};

// 按 order 升序依次套用规则；forTitle 决定作用于标题还是正文。
// sourceUrl 用于匹配规则作用域，空表示全局规则。
QString applyReplaceRules(const QString &text, const QVector<ReplaceRule> &rules,
                          bool forTitle, const QString &sourceUrl);
QString previewReplaceRule(const QString &text, const QString &pattern,
                           const QString &replacement, bool isRegex,
                           QString *error = nullptr);

class ReplaceRuleStore {
public:
    static ReplaceRuleStore *instance();
    const QVector<ReplaceRule> &rules() const { return m_rules; }
    void setRules(const QVector<ReplaceRule> &rules);
    void add(const ReplaceRule &rule);
    void update(int index, const ReplaceRule &rule);
    void remove(int index);
    void save() const;

private:
    ReplaceRuleStore();
    void load();
    QVector<ReplaceRule> m_rules;
};

class ReplaceRuleListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        IdRole = Qt::UserRole + 1, NameRole, GroupRole, PatternRole,
        ReplacementRole, ScopeRole, ScopeTitleRole, ScopeContentRole,
        EnabledRole, IsRegexRole, OrderRole, ValidRole
    };
    Q_ENUM(Roles)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    int count() const;

    explicit ReplaceRuleListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Q_INVOKABLE QVariantMap get(int row) const;
    void refresh();

signals:
    void countChanged();

private:
    QVector<ReplaceRule> m_rules;
};
