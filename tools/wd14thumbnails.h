#pragma once

#include <QAbstractItemModel>
#include <QCache>
#include <QHash>
#include <QImage>
#include <QPersistentModelIndex>
#include <QStringList>
#include <QVariant>

class QPainter;

// Each list owns one cache. Only rows that requested an image are notified.
class Wd14Thumbnails final : public QObject
{
public:
    Wd14Thumbnails(QAbstractItemModel *model, int role, int side);
    QVariant request(const QModelIndex &index, const QString &path);
    void clear();
    void invalidate(const QString &path);
    static void paint(QPainter *painter, const QRect &rect, const QVariant &thumbnail);

private:
    void startNext();
    QAbstractItemModel *const m_model;
    const int m_role;
    const int m_side;
    QCache<QString, QImage> m_cache{128};
    QHash<QString, QList<QPersistentModelIndex>> m_waiting;
    QStringList m_queue;
    int m_active = 0;
    quint64 m_generation = 0;
};
