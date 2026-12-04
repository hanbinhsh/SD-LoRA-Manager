#ifndef TRANSLATIONCSV_H
#define TRANSLATIONCSV_H

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

struct TranslationCsvEntry
{
    QString tag;
    QString category;
    QString translation;
    QString priority;

    QString displayValue() const;
};

namespace TranslationCsv {

QString escapeField(QString value);
QStringList parseLine(const QString &line);
TranslationCsvEntry parseEntry(const QStringList &parts);
using LineProgress = std::function<void(int)>;
QVector<TranslationCsvEntry> readFile(const QString &path, const LineProgress &progress = {});
QVector<TranslationCsvEntry> parseUtf8(const QByteArray &data);

}

#endif // TRANSLATIONCSV_H
