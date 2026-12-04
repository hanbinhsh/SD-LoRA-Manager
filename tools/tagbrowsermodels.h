#pragma once

#include "tagbrowserwidget.h"
#include "utils/applanguage.h"

#include <QAbstractTableModel>
#include <QFileInfo>
#include <utility>

template<typename Row>
class TagRowsModel : public QAbstractTableModel
{
public:
    TagRowsModel(QStringList headers, QObject *parent)
        : QAbstractTableModel(parent), m_headers(std::move(headers)) {}
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_headers.size(); }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole) return m_headers.value(section);
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    void replace(QVector<Row> rows)
    {
        beginResetModel();
        m_rows.swap(rows);
        endResetModel();
    }
    const Row &at(int row) const { return m_rows.at(row); }
protected:
    QVector<Row> m_rows;
private:
    QStringList m_headers;
};

class TranslationRowsModel final : public TagRowsModel<TagTranslationRow>
{
public:
    using TagRowsModel::TagRowsModel;
    void load(QVector<TagTranslationRow> rows, bool merged)
    {
        m_original.clear();
        m_merged = merged;
        replace(std::move(rows));
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid()) return {};
        const auto &row = at(index.row());
        if (role == Qt::ToolTipRole && !row.sourcePath.isEmpty())
            return QStringLiteral("来源词表：%1\n%2").arg(QFileInfo(row.sourcePath).fileName(), row.sourcePath);
        if (role != Qt::DisplayRole && role != Qt::EditRole && role != Qt::UserRole) return {};
        if (role == Qt::UserRole && index.column() == 3) return row.count.toInt();
        return row.*fields[index.column()];
    }
    Qt::ItemFlags flags(const QModelIndex &index) const override
    {
        return index.isValid() ? QAbstractTableModel::flags(index) | Qt::ItemIsEditable : Qt::NoItemFlags;
    }
    bool setData(const QModelIndex &index, const QVariant &value, int role) override
    {
        if (!index.isValid() || role != Qt::EditRole) return false;
        auto &row = m_rows[index.row()];
        auto &field = row.*fields[index.column()];
        if (field == value.toString()) return true;
        if (m_merged && !m_original.contains(index.row())) m_original.insert(index.row(), row);
        field = value.toString();
        emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole, Qt::UserRole});
        return true;
    }
    TagTranslationRow original(int row) const { return m_original.value(row, at(row)); }
    void markSaved(int row, int sourceRow)
    {
        m_rows[row].sourceRow = sourceRow;
        m_original.remove(row);
    }
    void appendBlank()
    {
        beginInsertRows({}, m_rows.size(), m_rows.size());
        m_rows.append(TagTranslationRow{});
        endInsertRows();
    }
    bool removeRows(int row, int count, const QModelIndex &parent = {}) override
    {
        if (m_merged || parent.isValid() || row < 0 || count < 1 || count > m_rows.size() - row) return false;
        beginRemoveRows({}, row, row + count - 1);
        m_rows.remove(row, count);
        endRemoveRows();
        return true;
    }
private:
    static constexpr QString TagTranslationRow::*fields[] = {&TagTranslationRow::tag, &TagTranslationRow::category,
                                                             &TagTranslationRow::translation, &TagTranslationRow::count};
    QHash<int, TagTranslationRow> m_original;
    bool m_merged = true;
};

class UserTagRowsModel final : public TagRowsModel<UserTagUsageRow>
{
public:
    using TagRowsModel::TagRowsModel;
    template<typename Lookup>
    void updateTranslations(Lookup lookup)
    {
        int first = -1, last = -1;
        for (int i = 0; i < rowCount(); ++i) {
            const auto info = lookup(at(i).tag);
            const auto &r = at(i);
            if (r.category == info.category && r.translation == info.translation && r.priority == info.priority) continue;
            auto &row = m_rows[i];
            row.category = info.category;
            row.translation = info.translation;
            row.priority = info.priority;
            if (first < 0) first = i;
            last = i;
        }
        if (first >= 0) emit dataChanged(index(first, 2), index(last, 4), {Qt::DisplayRole, Qt::UserRole});
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::UserRole)) return {};
        const auto &row = at(index.row());
        switch (index.column()) {
        case 0: return row.tag;
        case 1: return role == Qt::UserRole ? QVariant(int(row.kind == "负面")) : QVariant(AppText::display(row.kind));
        case 2: return row.category;
        case 3: return row.translation;
        case 4: return role == Qt::UserRole ? QVariant(row.priority.toInt()) : QVariant(row.priority);
        case 5: return row.count;
        default: return {};
        }
    }
};
