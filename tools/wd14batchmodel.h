#ifndef WD14BATCHMODEL_H
#define WD14BATCHMODEL_H

#include <QAbstractListModel>
#include <QHash>
#include <QStringList>
#include <QStyledItemDelegate>
#include <QVector>
#include <functional>

class Wd14Thumbnails;

enum class Wd14BatchStatus {
    Waiting,
    Running,
    Success,
    Skipped,
    Conflict,
    Failed,
    Stopped
};

struct Wd14BatchItem
{
    QString imagePath;
    QString txtPath;
    Wd14BatchStatus status = Wd14BatchStatus::Waiting;
    QString finalTags;
    QString error;
    int tagCount = 0;
    double elapsedSec = 0.0;
    bool txtExists = false;
};

struct Wd14BatchCounts
{
    int waiting = 0;
    int running = 0;
    int success = 0;
    int skipped = 0;
    int failed = 0;
    int stopped = 0;
    int completed() const { return success + skipped + failed; }
    int remaining() const { return waiting + running + stopped; }
    bool canRetry() const { return waiting || failed || stopped; }
    void add(Wd14BatchStatus status, int delta = 1);
};

struct Wd14BatchPlan
{
    QVector<int> pending;
    QVector<int> skipped;
    QString error;
};

QVector<Wd14BatchItem> scanWd14BatchFolder(const QString &folder, bool recursive,
                                          const std::function<void(int)> &progress = {});
Wd14BatchPlan prepareWd14Batch(const QVector<Wd14BatchItem> &items, const QString &manifestPath,
                               bool skipExisting, bool retry, const std::function<bool(int)> &progress = {});
Wd14BatchStatus saveWd14Caption(const QString &path, const QString &caption, bool skipExisting, QString &error);
QString wd14BatchStatusText(Wd14BatchStatus status);

class Wd14BatchModel final : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        ImagePathRole = Qt::UserRole + 1,
        TxtPathRole,
        StatusRole,
        ThumbnailRole
    };

    explicit Wd14BatchModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void setItems(QVector<Wd14BatchItem> items);
    void clear();
    const Wd14BatchItem *itemAt(int row) const;
    const QVector<Wd14BatchItem> &items() const;
    int rowForPath(const QString &path) const;
    const Wd14BatchCounts &counts() const { return m_counts; }
    void applyExistingPolicy(bool skipExisting);
    void applyPlan(const Wd14BatchPlan &plan);
    void markRunning();
    void finishPending(bool stopped, const QString &error);
    void setResult(int row, Wd14BatchItem result);

private:
    void notifyAll();

    QVector<Wd14BatchItem> m_items;
    QHash<QString, int> m_pathRows;
    Wd14BatchCounts m_counts;
    Wd14Thumbnails *const m_thumbnails;
};

class Wd14BatchDelegate final : public QStyledItemDelegate
{
public:
    explicit Wd14BatchDelegate(QObject *parent = nullptr);
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

#endif // WD14BATCHMODEL_H
