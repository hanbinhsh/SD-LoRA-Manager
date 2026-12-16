#include "wd14thumbnails.h"
#include "styleconstants.h"
#include "utils/applanguage.h"

#include <QFutureWatcher>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace {
QImage readSquare(const QString &path, int side)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize source = reader.size();
    if (source.isValid() && qMin(source.width(), source.height()) > side)
        reader.setScaledSize(source.scaled(side, side, Qt::KeepAspectRatioByExpanding));
    QImage image = reader.read();
    if (image.isNull()) return {};
    const int edge = qMin(image.width(), image.height());
    if (image.width() != image.height())
        image = image.copy((image.width() - edge) / 2, (image.height() - edge) / 2, edge, edge);
    return image.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
}

Wd14Thumbnails::Wd14Thumbnails(QAbstractItemModel *model, int role, int side)
    : QObject(model), m_model(model), m_role(role), m_side(side)
{
}

QVariant Wd14Thumbnails::request(const QModelIndex &index, const QString &path)
{
    if (path.isEmpty()) return QImage();
    if (const auto *image = m_cache.object(path)) return *image;
    // A long fling should not leave thousands of off-screen decodes behind.
    constexpr int maxQueued = 64;
    if (!m_waiting.contains(path)) {
        if (m_queue.size() >= maxQueued) m_waiting.remove(m_queue.takeFirst());
        m_queue.append(path);
    }
    auto &rows = m_waiting[path];
    if (!rows.contains(index)) rows.append(index);
    startNext();
    return {};
}

void Wd14Thumbnails::clear()
{
    ++m_generation;
    m_cache.clear();
    m_queue.clear();
    m_waiting.clear();
}

void Wd14Thumbnails::invalidate(const QString &path)
{
    m_cache.remove(path);
}

void Wd14Thumbnails::startNext()
{
    // Prefer recently requested rows when scrolling, without flooding the global pool.
    while (m_active < 2 && !m_queue.isEmpty()) {
        const QString path = m_queue.takeLast();
        const auto pending = m_waiting.constFind(path);
        if (pending == m_waiting.cend()) continue;
        if (std::none_of(pending->cbegin(), pending->cend(),
                         [](const QPersistentModelIndex &row) { return row.isValid(); })) {
            m_waiting.remove(path);
            continue;
        }
        ++m_active;
        auto *watcher = new QFutureWatcher<QImage>(this);
        connect(watcher, &QFutureWatcherBase::finished, this,
                [this, watcher, path, generation = m_generation] {
            --m_active;
            watcher->deleteLater();
            if (generation == m_generation) {
                const auto rows = m_waiting.take(path);
                m_cache.insert(path, new QImage(watcher->result()));
                for (const auto &index : rows) {
                    if (index.isValid()) emit m_model->dataChanged(index, index, {m_role});
                }
            }
            startNext();
        });
        watcher->setFuture(QtConcurrent::run(readSquare, path, m_side));
    }
}

void Wd14Thumbnails::paint(QPainter *painter, const QRect &rect, const QVariant &thumbnail)
{
    QPainterPath clip;
    clip.addRoundedRect(rect, 6, 6);
    painter->save();
    painter->setClipPath(clip);
    painter->fillRect(rect, AppStyle::color("inputBg"));
    const auto image = thumbnail.value<QImage>();
    if (!image.isNull()) {
        painter->drawImage(rect, image);
    } else {
        painter->setPen(AppStyle::color("placeholderText"));
        painter->drawText(rect, Qt::AlignCenter, thumbnail.isValid() ? AppText::tr("图片\n无法读取") : QStringLiteral("..."));
    }
    painter->restore();
}
