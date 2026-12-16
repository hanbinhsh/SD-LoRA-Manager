#ifndef WD14HISTORYMODEL_H
#define WD14HISTORYMODEL_H

#include "wd14tags.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QJsonObject>
#include <QSet>
#include <QStyledItemDelegate>
#include <QVector>
#include <functional>

class Wd14Thumbnails;

struct Wd14InferenceResult
{
    bool ok = false;
    QString error;
    QString finalTags;
    QVector<Wd14TagScore> ratings;
    QVector<Wd14TagScore> tags;
    double elapsedSec = 0.0;
    quint64 totalMemory = 0;
    quint64 availableMemory = 0;
};

struct Wd14HistoryEntry
{
    QString id;
    QDateTime createdAt;
    QString imagePath;
    Wd14RenderSettings settings;
    Wd14InferenceResult result;
    QString finalTags;
};

QJsonObject wd14HistoryEntryToJson(const Wd14HistoryEntry &entry);
bool wd14HistoryEntryFromJson(const QJsonObject &object, Wd14HistoryEntry *entry);
QVector<Wd14HistoryEntry> loadWd14HistoryFile(const QString &path,
                                            const std::function<void(qint64, qint64)> &progress = {});

class Wd14HistoryModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        EntryIdRole = Qt::UserRole + 1,
        ThumbnailRole
    };

    explicit Wd14HistoryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void setEntries(QVector<Wd14HistoryEntry> entries);
    void prependEntry(const Wd14HistoryEntry &entry);
    void setSearchText(const QString &text);
    void setNewestFirst(bool newestFirst);
    const Wd14HistoryEntry *entryAt(int row) const;
    QVector<Wd14HistoryEntry> allEntries() const;
    void removeIds(const QSet<QString> &ids);
    void clear();

private:
    void rebuildIndex();
    void sortAndFilter();
    void filterRows();
    bool precedes(int left, int right) const;
    bool matchesSearch(int row);

    QVector<Wd14HistoryEntry> m_entries;
    QVector<int> m_sortedRows;
    QVector<QString> m_searchKeys;
    QVector<int> m_visibleRows;
    QString m_searchText;
    bool m_newestFirst = true;
    Wd14Thumbnails *const m_thumbnails;
};

class Wd14HistoryDelegate final : public QStyledItemDelegate
{
public:
    explicit Wd14HistoryDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

#endif // WD14HISTORYMODEL_H
