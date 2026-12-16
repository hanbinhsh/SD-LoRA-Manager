#include "wd14tags.h"
#include "tagutils.h"

#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace {
QString normalizedWd14TagKey(QString tag)
{
    tag = TagUtils::cleanPromptTag(tag, false).toCaseFolded().trimmed();
    tag.replace(' ', '_');
    static const QRegularExpression separators("_+");
    tag.replace(separators, "_");
    return tag;
}

QStringList splitTags(const QString &text)
{
    static const QRegularExpression delimiters("[,\\r\\n]+");
    QStringList tags;
    for (const auto &part : text.split(delimiters, Qt::SkipEmptyParts)) {
        const QString tag = part.trimmed();
        if (!tag.isEmpty()) tags.append(tag);
    }
    return tags;
}
}

QVector<Wd14TagScore> wd14ScoresFromJson(const QJsonArray &array)
{
    QVector<Wd14TagScore> scores;
    scores.reserve(array.size());
    for (const auto &value : array) {
        const auto object = value.toObject();
        const QString tag = object.value("tag").toString();
        if (!tag.isEmpty())
            scores.append(Wd14TagScore{tag, object.value("category").toString(),
                                       float(object.value("confidence").toDouble())});
    }
    return scores;
}

Wd14TagRenderer::Wd14TagRenderer(const Wd14RenderSettings &settings)
    : m_settings(settings)
{
    for (const auto &tag : splitTags(settings.excludeTags + ',' + settings.defaultExclude))
        m_excluded.insert(normalizedWd14TagKey(tag));
    for (const auto &tag : splitTags(settings.additionalTags)) {
        if (!m_excluded.contains(normalizedWd14TagKey(tag))) m_extras.append(format(tag));
    }
}

QString Wd14TagRenderer::format(QString tag) const
{
    tag = tag.trimmed();
    if (m_settings.replaceUnderscore) tag.replace('_', ' ');
    if (m_settings.escapeBrackets) {
        tag.replace("(", "\\(");
        tag.replace(")", "\\)");
    }
    return tag;
}

QString Wd14TagRenderer::render(const QVector<Wd14TagScore> &scores, const RowVisitor &visit) const
{
    QVector<const Wd14TagScore *> visible;
    visible.reserve(scores.size());
    for (const auto &score : scores) {
        if (m_excluded.isEmpty() || !m_excluded.contains(normalizedWd14TagKey(score.tag)))
            visible.append(&score);
    }
    if (m_settings.sortAlphabetically) {
        std::stable_sort(visible.begin(), visible.end(), [](const auto *a, const auto *b) {
            return QString::compare(a->tag, b->tag, Qt::CaseInsensitive) < 0;
        });
    }

    QStringList output;
    QSet<QString> seen;
    output.reserve(visible.size() + m_extras.size());
    for (const auto *score : std::as_const(visible)) {
        const QString formatted = format(score->tag);
        const QString key = normalizedWd14TagKey(formatted);
        if (formatted.isEmpty() || seen.contains(key)) continue;
        seen.insert(key);
        if (visit) visit(*score, formatted);
        output.append(m_settings.includeConfidence
            ? QString("%1 (%2%)").arg(formatted).arg(score->confidence * 100.0f, 0, 'f', 2)
            : formatted);
    }
    // Extra tags belong to the caption, not the model's confidence table.
    for (const auto &extra : m_extras) {
        const QString key = normalizedWd14TagKey(extra);
        if (seen.contains(key)) continue;
        seen.insert(key);
        output.append(extra);
    }
    return output.join(", ");
}

QString wd14BatchCaption(const QString &prefix, const QString &newTags, const QString &suffix,
                        const QString &existingText)
{
    if (existingText.isEmpty()) return prefix + newTags + suffix;
    QString middle = existingText;
    if (!prefix.isEmpty() && middle.startsWith(prefix)) middle.remove(0, prefix.size());
    if (!suffix.isEmpty() && middle.endsWith(suffix)) middle.chop(suffix.size());
    QStringList combined;
    QSet<QString> seen;
    const auto appendParts = [&](const QString &text) {
        for (const QString &part : text.split(',', Qt::SkipEmptyParts)) {
            const QString tag = part.trimmed();
            QString key = normalizedWd14TagKey(tag);
            if (tag.isEmpty() || seen.contains(key)) continue;
            seen.insert(key);
            combined.append(tag);
        }
    };
    appendParts(middle);
    appendParts(newTags);
    return prefix + combined.join(", ") + suffix;
}
