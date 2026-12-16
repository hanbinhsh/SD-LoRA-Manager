#include "wd14batchmodel.h"
#include "wd14thumbnails.h"

#include "styleconstants.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QPainter>
#include <QSaveFile>
#include <QTemporaryFile>

#include <algorithm>

namespace {

bool isSupportedImage(const QFileInfo &file)
{
    const QString suffix = file.suffix().toLower();
    return suffix == "png" || suffix == "jpg" || suffix == "jpeg" || suffix == "webp";
}

QString canonicalKey(const QString &path)
{
    const QString local = QDir::fromNativeSeparators(path);
    const QString absolute = QDir::isAbsolutePath(local) ? local : QFileInfo(local).absoluteFilePath();
#ifdef Q_OS_WIN
    return QDir::cleanPath(absolute).toLower();
#else
    return QDir::cleanPath(absolute);
#endif
}

QString elided(const QFontMetrics &metrics, const QString &text, int width)
{
    return metrics.elidedText(text, Qt::ElideRight, qMax(1, width));
}

} // namespace

QVector<Wd14BatchItem> scanWd14BatchFolder(const QString &folder, bool recursive, const std::function<void(int)> &progress)
{
    QVector<Wd14BatchItem> items;
    if (folder.trimmed().isEmpty()) return items;
    QHash<QString, int> outputCounts;
    const QDirIterator::IteratorFlags flags = recursive
        ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags;
    QDirIterator iterator(folder, QDir::Files | QDir::NoSymLinks, flags);
    while (iterator.hasNext()) {
        const QFileInfo info = iterator.nextFileInfo();
        if (!isSupportedImage(info)) continue;
        Wd14BatchItem item;
        item.imagePath = info.absoluteFilePath();
        item.txtPath = info.absolutePath() + '/' + info.completeBaseName() + ".txt";
        item.txtExists = QFileInfo::exists(item.txtPath);
        ++outputCounts[canonicalKey(item.txtPath)];
        items.append(std::move(item));
        if (progress) progress(items.size());
    }
    std::sort(items.begin(), items.end(), [](const Wd14BatchItem &a, const Wd14BatchItem &b) {
        return QString::localeAwareCompare(a.imagePath, b.imagePath) < 0;
    });

    for (Wd14BatchItem &item : items) {
        if (outputCounts.value(canonicalKey(item.txtPath)) > 1) {
            item.status = Wd14BatchStatus::Conflict;
            item.error = "多个图片映射到同一个 TXT。";
        }
    }
    return items;
}

Wd14BatchPlan prepareWd14Batch(const QVector<Wd14BatchItem> &items, const QString &manifestPath,
                               bool skipExisting, bool retry, const std::function<bool(int)> &progress)
{
    Wd14BatchPlan plan;
    QFile manifest(manifestPath);
    if (!manifest.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        plan.error = manifest.errorString();
        return plan;
    }
    for (int row = 0; row < items.size(); ++row) {
        if (progress && !progress(row + 1)) return {};
        const auto &item = items.at(row);
        if (item.status == Wd14BatchStatus::Success || item.status == Wd14BatchStatus::Conflict) continue;
        if (skipExisting && QFileInfo::exists(item.txtPath)) {
            plan.skipped.append(row);
            continue;
        }
        if (!retry && (item.status == Wd14BatchStatus::Failed || item.status == Wd14BatchStatus::Stopped)) continue;
        const QByteArray line = item.imagePath.toUtf8() + '\n';
        if (manifest.write(line) != line.size()) {
            plan.error = manifest.errorString();
            return plan;
        }
        plan.pending.append(row);
    }
    if (!manifest.flush()) plan.error = manifest.errorString();
    return plan;
}

Wd14BatchStatus saveWd14Caption(const QString &path, const QString &caption, bool skipExisting, QString &error)
{
    error.clear();
    const QByteArray bytes = caption.toUtf8() + '\n';
    if (skipExisting) {
        // Publish only a complete file. Unlike QSaveFile::commit, rename refuses to replace an existing TXT.
        QTemporaryFile output(path + ".XXXXXX");
        if (output.open() && output.write(bytes) == bytes.size() && output.flush() && output.rename(path)) {
            output.setAutoRemove(false);
            return Wd14BatchStatus::Success;
        }
        if (QFileInfo(path).isFile()) return Wd14BatchStatus::Skipped;
        error = "无法写入 TXT: " + output.errorString();
        return Wd14BatchStatus::Failed;
    }
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit()) {
        error = "无法写入 TXT: " + output.errorString();
        return Wd14BatchStatus::Failed;
    }
    return Wd14BatchStatus::Success;
}

void Wd14BatchCounts::add(Wd14BatchStatus status, int delta)
{
    switch (status) {
    case Wd14BatchStatus::Waiting: waiting += delta; break;
    case Wd14BatchStatus::Running: running += delta; break;
    case Wd14BatchStatus::Success: success += delta; break;
    case Wd14BatchStatus::Skipped:
    case Wd14BatchStatus::Conflict: skipped += delta; break;
    case Wd14BatchStatus::Failed: failed += delta; break;
    case Wd14BatchStatus::Stopped: stopped += delta; break;
    }
}

QString wd14BatchStatusText(Wd14BatchStatus status)
{
    switch (status) {
    case Wd14BatchStatus::Waiting: return "等待";
    case Wd14BatchStatus::Running: return "运行中";
    case Wd14BatchStatus::Success: return "成功";
    case Wd14BatchStatus::Skipped: return "已有 TXT，已跳过";
    case Wd14BatchStatus::Conflict: return "输出冲突";
    case Wd14BatchStatus::Failed: return "失败";
    case Wd14BatchStatus::Stopped: return "已停止";
    }
    return "未知";
}

Wd14BatchModel::Wd14BatchModel(QObject *parent)
    : QAbstractListModel(parent), m_thumbnails(new Wd14Thumbnails(this, ThumbnailRole, 64))
{
}

int Wd14BatchModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant Wd14BatchModel::data(const QModelIndex &index, int role) const
{
    const Wd14BatchItem *item = itemAt(index.row());
    if (!item) return {};
    if (role == Qt::DisplayRole) return QFileInfo(item->imagePath).fileName();
    if (role == ImagePathRole) return item->imagePath;
    if (role == TxtPathRole) return item->txtPath;
    if (role == StatusRole) return int(item->status);
    if (role == Qt::ToolTipRole) {
        return QString("%1\n%2\n%3").arg(item->imagePath, item->txtPath,
            item->error.isEmpty() ? item->finalTags : item->error);
    }
    if (role == ThumbnailRole) return m_thumbnails->request(index, item->imagePath);
    return {};
}

void Wd14BatchModel::setItems(QVector<Wd14BatchItem> items)
{
    beginResetModel();
    m_items = std::move(items);
    m_thumbnails->clear();
    m_pathRows.clear();
    m_pathRows.reserve(m_items.size());
    m_counts = {};
    for (int i = 0; i < m_items.size(); ++i) {
        const auto &item = m_items.at(i);
        m_pathRows.insert(canonicalKey(item.imagePath), i);
        m_counts.add(item.status);
    }
    endResetModel();
}

void Wd14BatchModel::clear()
{
    setItems({});
}

const Wd14BatchItem *Wd14BatchModel::itemAt(int row) const
{
    return row >= 0 && row < m_items.size() ? &m_items.at(row) : nullptr;
}

const QVector<Wd14BatchItem> &Wd14BatchModel::items() const { return m_items; }

int Wd14BatchModel::rowForPath(const QString &path) const
{
    return m_pathRows.value(canonicalKey(path), -1);
}

void Wd14BatchModel::setResult(int row, Wd14BatchItem result)
{
    if (!itemAt(row)) return;
    auto &item = m_items[row];
    m_counts.add(item.status, -1);
    m_counts.add(result.status);
    item = std::move(result);
    emit dataChanged(index(row), index(row));
}

void Wd14BatchModel::notifyAll()
{
    m_counts = {};
    for (const auto &item : std::as_const(m_items)) m_counts.add(item.status);
    if (!m_items.isEmpty()) emit dataChanged(index(0), index(m_items.size() - 1));
}

void Wd14BatchModel::applyExistingPolicy(bool skipExisting)
{
    for (auto &item : m_items) {
        if (item.status == Wd14BatchStatus::Conflict || item.status == Wd14BatchStatus::Success) continue;
        if (skipExisting && item.txtExists) {
            item.status = Wd14BatchStatus::Skipped;
            item.error.clear();
        } else if (item.status == Wd14BatchStatus::Skipped) {
            item.status = Wd14BatchStatus::Waiting;
        }
    }
    notifyAll();
}

void Wd14BatchModel::applyPlan(const Wd14BatchPlan &plan)
{
    if (!plan.error.isEmpty()) return;
    for (int row : plan.skipped) {
        auto &item = m_items[row];
        item.txtExists = true;
        item.status = Wd14BatchStatus::Skipped;
        item.error.clear();
    }
    for (int row : plan.pending) {
        auto &item = m_items[row];
        item.status = Wd14BatchStatus::Waiting;
        item.error.clear();
        item.finalTags.clear();
        item.tagCount = 0;
        item.elapsedSec = 0;
    }
    notifyAll();
}

void Wd14BatchModel::markRunning()
{
    for (auto &item : m_items) {
        if (item.status == Wd14BatchStatus::Waiting) item.status = Wd14BatchStatus::Running;
    }
    notifyAll();
}

void Wd14BatchModel::finishPending(bool stopped, const QString &error)
{
    if (!m_counts.waiting && !m_counts.running) return;
    for (auto &item : m_items) {
        if (item.status != Wd14BatchStatus::Running && item.status != Wd14BatchStatus::Waiting) continue;
        item.status = stopped ? Wd14BatchStatus::Stopped : Wd14BatchStatus::Failed;
        if (!stopped) item.error = error;
    }
    notifyAll();
}

Wd14BatchDelegate::Wd14BatchDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

void Wd14BatchDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                               const QModelIndex &index) const
{
    const auto *model = qobject_cast<const Wd14BatchModel *>(index.model());
    const Wd14BatchItem *item = model ? model->itemAt(index.row()) : nullptr;
    if (!item) return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QRect card = option.rect.adjusted(4, 3, -4, -3);
    QColor bg = option.state.testFlag(QStyle::State_Selected)
        ? AppStyle::color("selectionBg")
        : option.state.testFlag(QStyle::State_MouseOver)
            ? AppStyle::color("templateHoverBg") : AppStyle::color("templateCardBg");
    painter->setPen(AppStyle::color("inputBorder"));
    painter->setBrush(bg);
    painter->drawRoundedRect(card, 7, 7);

    QRect thumb(card.left() + 9, card.top() + 8, 64, 64);
    Wd14Thumbnails::paint(painter, thumb, index.data(Wd14BatchModel::ThumbnailRole));

    const int left = thumb.right() + 11;
    const int width = card.right() - left - 10;
    QFont title = option.font;
    title.setBold(true);
    painter->setFont(title);
    painter->setPen(AppStyle::color("bodyText"));
    painter->drawText(QRect(left, card.top() + 7, width, 20), Qt::AlignVCenter,
                      elided(QFontMetrics(title), QFileInfo(item->imagePath).fileName(), width));
    painter->setFont(option.font);
    QColor statusColor = AppStyle::color("mutedText");
    if (item->status == Wd14BatchStatus::Success) statusColor = AppStyle::color("successGreen");
    if (item->status == Wd14BatchStatus::Failed || item->status == Wd14BatchStatus::Conflict)
        statusColor = AppStyle::color("errorRed");
    painter->setPen(statusColor);
    const QString status = QString("%1  |  %2 Tags  |  %3 sec.")
        .arg(wd14BatchStatusText(item->status)).arg(item->tagCount).arg(item->elapsedSec, 0, 'f', 2);
    painter->drawText(QRect(left, card.top() + 30, width, 18), Qt::AlignVCenter,
                      elided(option.fontMetrics, status, width));
    painter->setPen(AppStyle::color("mutedText"));
    const QString detail = item->error.isEmpty() ? item->txtPath : item->error;
    painter->drawText(QRect(left, card.top() + 52, width, 18), Qt::AlignVCenter,
                      elided(option.fontMetrics, detail, width));
    painter->restore();
}

QSize Wd14BatchDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return QSize(600, 84);
}
