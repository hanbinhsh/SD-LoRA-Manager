#pragma once

#include <QJsonArray>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <functional>

struct Wd14TagScore
{
    QString tag;
    QString category;
    float confidence = 0.0f;
};

struct Wd14RenderSettings
{
    QString modelDir;
    QString presetName;
    double threshold = 0.35;
    QString additionalTags;
    QString excludeTags;
    QString defaultExclude;
    bool sortAlphabetically = false;
    bool includeConfidence = false;
    bool replaceUnderscore = true;
    bool escapeBrackets = false;
};

QVector<Wd14TagScore> wd14ScoresFromJson(const QJsonArray &array);

class Wd14TagRenderer
{
public:
    using RowVisitor = std::function<void(const Wd14TagScore &, const QString &)>;
    explicit Wd14TagRenderer(const Wd14RenderSettings &settings = {});
    QString format(QString tag) const;
    QString render(const QVector<Wd14TagScore> &scores, const RowVisitor &visit = {}) const;

private:
    Wd14RenderSettings m_settings;
    QSet<QString> m_excluded;
    QStringList m_extras;
};

QString wd14BatchCaption(const QString &prefix, const QString &newTags, const QString &suffix,
                        const QString &existingText);
