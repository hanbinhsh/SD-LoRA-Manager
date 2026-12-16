#include "utils/applanguage.h"
#ifndef TAGFLOWWIDGET_H
#define TAGFLOWWIDGET_H

#include <QWidget>
#include "styleconstants.h"
#include <QPainter>
#include <QMouseEvent>
#include <QMap>
#include <QSet>
#include <QHash>
#include <QPair>
#include <QVector>
#include <algorithm>
#include <QMenu>
#include <QCheckBox>
#include <QClipboard>
#include <QApplication>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QStringConverter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QContextMenuEvent>
#include <QPixmap>
#include <QTimer>
#include <QtMath>
#include <utility>

struct TagState {
    QString text;
    int count;
    bool selected;
    QRect rect;
    bool isFullLine = false;
};

class TagFlowWidget : public QWidget {
    Q_OBJECT
public:
    enum SortMode {
        SortByCount = 0,
        SortAlphabetically = 1,
        SortByGivenOrder = 2,  // 按外部提供的顺序（如当前图提示词出现顺序）排序
        SortByCategory = 3
    };

    enum VisualRole {
        VisualDefault = 0,
        VisualNegative
    };

    enum DiffState {
        DiffNone = 0,
        DiffOnlyA,
        DiffOnlyB,
        DiffCommon
    };

    explicit TagFlowWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        setMouseTracking(true);
    }

    void setData(const QHash<QString, int> &data, const QStringList &order) {
        assignGivenOrder(order);
        replaceCounts(data);
    }

    void setData(const QMap<QString, int> &data) {
        replaceCounts(data);
    }

private:
    template<typename Counts>
    void replaceCounts(const Counts &data) {
        const QSet<QString> selected = getSelectedTags();
        m_allTags.clear();
        m_allTags.reserve(data.size());
        m_lastClickedIndex = -1;
        m_displayLimit = kDefaultDisplayLimit;
        for(auto it = data.begin(); it != data.end(); ++it) {
            m_allTags.append({it.key(), it.value(), selected.contains(it.key()), QRect()});
        }
        rebuildVisibleTags();
    }

public:
    void setTagDiffStates(const QHash<QString, DiffState> &states) {
        m_diffStates = states;
        m_cacheDirty = true;
        update();
    }

    void clearTagDiffStates() {
        if (m_diffStates.isEmpty()) return;
        m_diffStates.clear();
        m_cacheDirty = true;
        update();
    }

    void setTranslationMap(const QHash<QString, QString> *map) {
        m_translationMap = map;
        if (m_sortMode == SortByCategory) rebuildVisibleTags();
        else invalidateLayoutAndCache();
    }

    void setDefaultVisualRole(VisualRole role) {
        if (m_defaultVisualRole == role) return;
        m_defaultVisualRole = role;
        m_cacheDirty = true;
        update();
    }

    void setTagVisualRoles(const QHash<QString, VisualRole> &roles) {
        m_visualRoles.clear();
        for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
            m_visualRoles.insert(normalizedTagKey(it.key()), it.value());
        }
        m_cacheDirty = true;
        update();
    }

    void clearTagVisualRoles() {
        if (m_visualRoles.isEmpty()) return;
        m_visualRoles.clear();
        m_cacheDirty = true;
        update();
    }

    void setEditingEnabled(bool enabled) {
        m_editingEnabled = enabled;
    }

    void setAutoExpandOnScroll(bool enabled) {
        if (m_autoExpandOnScroll == enabled) return;
        m_autoExpandOnScroll = enabled;
        invalidateLayoutAndCache();
    }

    void setShowTranslation(bool show) {
        if (m_showTranslation == show) return;
        m_showTranslation = show;
        invalidateLayoutAndCache();
    }

    void setShowCount(bool show) {
        if (m_showCount == show) return;
        m_showCount = show;
        invalidateLayoutAndCache();
    }

    void setSelectedTags(const QStringList &tags) {
        const QSet<QString> want(tags.begin(), tags.end());
        for (auto &tag : m_allTags) tag.selected = want.contains(tag.text);
        for (auto &tag : m_tags) tag.selected = want.contains(tag.text);
        m_lastClickedIndex = -1;
        m_cacheDirty = true;
        update();
        emit filterChanged(getSelectedTags());
    }

    void setSortMode(SortMode mode) {
        if (m_sortMode == mode) return;
        m_sortMode = mode;
        rebuildVisibleTags();
    }

    // 提供“给定顺序”（如当前图提示词的出现顺序）；仅在 SortByGivenOrder 模式下生效。
    void setGivenOrder(const QStringList &order) {
        assignGivenOrder(order);
        if (m_sortMode == SortByGivenOrder) rebuildVisibleTags();
    }

private:
    void assignGivenOrder(const QStringList &order) {
        m_givenOrder.clear();
        m_givenOrder.reserve(order.size());
        for (int i = 0; i < order.size(); ++i) {
            if (!m_givenOrder.contains(order[i])) m_givenOrder.insert(order[i], i);
        }
    }

public:
    void setPixmapCacheEnabled(bool enabled) {
        if (m_pixmapCacheEnabled == enabled) return;
        m_pixmapCacheEnabled = enabled;
        m_cachedPixmap = QPixmap();
        m_cacheDirty = true;
        update();
    }

    void setSearchText(const QString &text) {
        const QString normalized = text.trimmed();
        if (m_searchText == normalized) return;
        m_searchText = normalized;
        rebuildVisibleTags();
    }

    void setLoraOnly(bool enabled) {
        if (m_loraOnly == enabled) return;
        m_loraOnly = enabled;
        rebuildVisibleTags();
    }

    QSet<QString> getSelectedTags() const {
        QSet<QString> set;
        for(const auto &t : m_allTags) {
            if(t.selected) set.insert(t.text);
        }
        return set;
    }

    QString selectedTagsClipboardText() const {
        return clipboardTextForVisibleTags(true);
    }

    void clearSelectedTags() {
        bool changed = false;
        for (auto &tag : m_allTags) {
            if (tag.selected) {
                tag.selected = false;
                changed = true;
            }
        }
        for (auto &tag : m_tags) {
            if (tag.selected) {
                tag.selected = false;
                changed = true;
            }
        }
        if (!changed) return;
        m_lastClickedIndex = -1;
        m_cacheDirty = true;
        update();
        emit filterChanged(getSelectedTags());
    }

    void selectAllVisibleTags() {
        if (m_tags.isEmpty()) return;
        QSet<QString> selectedSet;
        selectedSet.reserve(m_tags.size());
        for (TagState &tag : m_tags) {
            tag.selected = true;
            selectedSet.insert(tag.text);
        }
        for (TagState &tag : m_allTags) {
            if (selectedSet.contains(tag.text)) {
                tag.selected = true;
            }
        }
        m_cacheDirty = true;
        update();
        emit filterChanged(getSelectedTags());
    }

    QSize sizeHint() const override {
        return QSize(400, m_calculatedHeight > 0 ? m_calculatedHeight : 50);
    }

signals:
    void filterChanged(const QSet<QString> &selectedTags);
    void tagEditRequested(const QString &tag);

protected:
    int m_calculatedHeight = 0;
    const QHash<QString, QString> *m_translationMap = nullptr;
    bool m_showTranslation = false;
    bool m_showCount = true;
    SortMode m_sortMode = SortByCount;
    QHash<QString, int> m_givenOrder; // 标签 -> 给定顺序位置（SortByGivenOrder 用）
    QString m_searchText;
    bool m_loraOnly = false;
    bool m_pixmapCacheEnabled = true;
    bool m_editingEnabled = false;
    QString m_editPressTag;
    bool m_editPressWasSelected = false;
    VisualRole m_defaultVisualRole = VisualDefault;
    QHash<QString, VisualRole> m_visualRoles;
    QHash<QString, DiffState> m_diffStates;
    bool m_layoutDirty = true;
    bool m_cacheDirty = true;
    int m_layoutWidth = -1;
    static constexpr int kDefaultDisplayLimit = 300;
    int m_displayLimit = kDefaultDisplayLimit;
    int m_renderedTagCount = 0;
    QList<int> m_laidOutTags;
    QPoint m_layoutTail;
    bool m_autoExpandOnScroll = false;
    bool m_expansionQueued = false;
    QRect m_loadMoreRect;
    QPixmap m_cachedPixmap;
    static constexpr qsizetype kMaxCachedPixels = 8 * 1024 * 1024;

    static QString normalizedTagKey(QString text) {
        text = text.trimmed().toCaseFolded();
        text.replace('_', ' ');
        return text.simplified();
    }

    QString normalizeForSearch(QString text) const {
        text = text.trimmed().toCaseFolded();
        text.remove('_');
        text.remove(' ');
        return text;
    }

    bool isLoraTag(const QString &tag) const {
        return tag.contains("lora:", Qt::CaseInsensitive);
    }

    bool matchesSearch(const TagState &tag, const QString &needle) const {
        if (needle.isEmpty()) return true;

        if (normalizeForSearch(tag.text).contains(needle)) return true;

        const QString translation = tryGetTranslation(tag.text);
        return !translation.isEmpty() && normalizeForSearch(translation).contains(needle);
    }

    void setSelectedByText(const QString &text, bool selected) {
        for (TagState &tag : m_allTags) {
            if (tag.text == text) tag.selected = selected;
        }
        for (TagState &tag : m_tags) {
            if (tag.text == text) tag.selected = selected;
        }
    }

    void rebuildVisibleTags() {
        m_lastClickedIndex = -1;
        m_tags.clear();
        m_tags.reserve(m_allTags.size());
        const QString needle = normalizeForSearch(m_searchText);
        for (const TagState &tag : std::as_const(m_allTags)) {
            if (m_loraOnly && !isLoraTag(tag.text)) continue;
            if (!matchesSearch(tag, needle)) continue;
            m_tags.append(tag);
        }

        if (m_sortMode == SortByGivenOrder) {
            constexpr int kNoOrder = 1 << 30; // 不在给定顺序里的排到最后
            std::sort(m_tags.begin(), m_tags.end(), [this, kNoOrder](const TagState &a, const TagState &b) {
                const int ia = m_givenOrder.value(a.text, kNoOrder);
                const int ib = m_givenOrder.value(b.text, kNoOrder);
                if (ia != ib) return ia < ib;
                return QString::compare(a.text, b.text, Qt::CaseInsensitive) < 0;
            });
        } else if (m_sortMode == SortAlphabetically) {
            std::sort(m_tags.begin(), m_tags.end(), [](const TagState &a, const TagState &b) {
                const int cmp = QString::compare(a.text, b.text, Qt::CaseInsensitive);
                if (cmp != 0) return cmp < 0;
                return a.count > b.count;
            });
        } else if (m_sortMode == SortByCategory) {
            QHash<QString, QString> categoryCache;
            categoryCache.reserve(m_tags.size());
            for (const TagState &tag : std::as_const(m_tags)) {
                categoryCache.insert(tag.text, categoryForTag(tag.text));
            }
            std::sort(m_tags.begin(), m_tags.end(), [&categoryCache](const TagState &a, const TagState &b) {
                const QString &categoryA = categoryCache.value(a.text);
                const QString &categoryB = categoryCache.value(b.text);
                if (categoryA.isEmpty() != categoryB.isEmpty()) return !categoryA.isEmpty();
                const int categoryCmp = QString::compare(categoryA, categoryB, Qt::CaseInsensitive);
                if (categoryCmp != 0) return categoryCmp < 0;
                if (a.count != b.count) return a.count > b.count;
                return QString::compare(a.text, b.text, Qt::CaseInsensitive) < 0;
            });
        } else {
            std::sort(m_tags.begin(), m_tags.end(), [](const TagState &a, const TagState &b) {
                if (a.count != b.count) return a.count > b.count;
                return QString::compare(a.text, b.text, Qt::CaseInsensitive) < 0;
            });
        }

        invalidateLayoutAndCache();
    }

    void invalidateLayoutAndCache() {
        m_layoutDirty = true;
        m_cacheDirty = true;
        if (width() > 10) {
            ensureLayout();
        }
        updateGeometry();
        update();
    }

    void ensureLayout(bool append = false) {
        const int widgetWidth = qMax(1, width());
        if (!m_layoutDirty && m_layoutWidth == widgetWidth && !append) return;

        m_layoutWidth = widgetWidth;
        m_layoutDirty = false;
        m_cacheDirty = true;

        m_loadMoreRect = QRect();
        const int first = append ? m_renderedTagCount : 0;
        if (!append) m_laidOutTags.clear();
        if (m_tags.isEmpty()) {
            m_renderedTagCount = 0;
            if (m_calculatedHeight != 50) {
                m_calculatedHeight = 50;
                setMinimumHeight(50);
                updateGeometry();
            }
            return;
        }

        int x = append ? m_layoutTail.x() : 0;
        int y = append ? m_layoutTail.y() : 0;
        const int paddingX = 10;
        const int marginX = 6;
        const int marginY = 6;

        QFont fontEn = font();
        fontEn.setPixelSize(12);

        QFont fontCn = font();
        fontCn.setPixelSize(10);

        QFontMetrics fmEn(fontEn);
        QFontMetrics fmCn(fontCn);

        const int maxLineWidth = qMax(40, widgetWidth);
        const int defaultItemH = m_showTranslation ? 42 : 26;
        int currentLineH = defaultItemH;

        const bool applyCap = (m_searchText.isEmpty() || m_autoExpandOnScroll) && (m_tags.size() > m_displayLimit + 30);
        m_renderedTagCount = applyCap ? m_displayLimit : m_tags.size();

        const int end = append ? m_renderedTagCount : int(m_tags.size());
        for (int i = first; i < end; ++i) {
            TagState &tag = m_tags[i];
            if (i >= m_renderedTagCount && !tag.selected) {
                tag.rect = QRect();
                tag.isFullLine = false;
                continue;
            }
            const QString line1 = m_showCount ? QString("%1  %2").arg(tag.text).arg(tag.count) : tag.text;
            m_laidOutTags.append(i);
            QString line2;
            if (m_showTranslation) {
                line2 = tryGetTranslation(tag.text);
            }

            int textW = fmEn.horizontalAdvance(line1);
            if (!line2.isEmpty()) {
                textW = qMax(textW, fmCn.horizontalAdvance(line2));
            }
            const int normalItemW = textW + paddingX * 2 + 4;

            // 仅当单个 tag 非常长需占据整行时，折行并增高
            if (normalItemW >= maxLineWidth) {
                tag.isFullLine = true;
                if (x > 0) {
                    x = 0;
                    y += currentLineH + marginY;
                    currentLineH = defaultItemH;
                }

                const int itemW = maxLineWidth;
                const int innerW = qMax(20, itemW - paddingX * 2);

                QRect b1 = fmEn.boundingRect(QRect(0, 0, innerW, 10000),
                                             Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere,
                                             line1);
                int h = b1.height() + 8;
                if (!line2.isEmpty()) {
                    QRect b2 = fmCn.boundingRect(QRect(0, 0, innerW, 10000),
                                                 Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere,
                                                 line2);
                    h += b2.height() + 4;
                }

                const int itemH = qMax(defaultItemH, h);
                tag.rect = QRect(0, y, itemW, itemH);

                y += itemH + marginY;
                x = 0;
                currentLineH = defaultItemH;
                continue;
            }

            // 普通 tag：单行，保持标准统一高度，绝不折行
            tag.isFullLine = false;
            const int itemW = normalItemW;
            const int itemH = defaultItemH;

            if (x + itemW > widgetWidth && x > 0) {
                x = 0;
                y += currentLineH + marginY;
                currentLineH = defaultItemH;
            }

            tag.rect = QRect(x, y, itemW, itemH);
            x += itemW + marginX;
            currentLineH = qMax(currentLineH, itemH);
        }

        m_layoutTail = QPoint(x, y);
        if (applyCap && !m_autoExpandOnScroll) {
            const int hiddenCount = qMax(1, int(m_tags.size()) - m_renderedTagCount);
            const QString moreText = AppText::tr("⬇ 展开更多 Tag (剩余 %1 个)").arg(hiddenCount);
            const int moreW = qMin(maxLineWidth, fmEn.horizontalAdvance(moreText) + paddingX * 2 + 12);
            const int moreH = defaultItemH;
            if (x + moreW > widgetWidth && x > 0) {
                x = 0;
                y += currentLineH + marginY;
                currentLineH = defaultItemH;
            }
            m_loadMoreRect = QRect(x, y, moreW, moreH);
            x += moreW + marginX;
            currentLineH = qMax(currentLineH, moreH);
        }

        const int newHeight = y + (x > 0 ? currentLineH : 0) + marginY;
        if (m_calculatedHeight != newHeight) {
            m_calculatedHeight = newHeight;
            if (minimumHeight() != m_calculatedHeight) {
                setMinimumHeight(m_calculatedHeight);
            }
            updateGeometry();
        }
    }

    bool shouldUsePixmapCache(const QSize &logicalSize) const {
        if (!m_pixmapCacheEnabled) return false;
        if (m_tags.isEmpty()) return false;
        if (logicalSize.width() <= 1 || logicalSize.height() <= 1) return false;
        return qsizetype(logicalSize.width()) * qsizetype(logicalSize.height()) <= kMaxCachedPixels;
    }

    void paintTags(QPainter &p, const QRect &clipRect) const {
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);

        QFont fontEn = font();
        fontEn.setPixelSize(12);

        QFont fontCn = font();
        fontCn.setPixelSize(10);
        QFontMetrics fmEn(fontEn);

        const int paddingX = 10;

        const QRect clip = clipRect.adjusted(-4, -4, 4, 4);
        auto first = std::lower_bound(m_laidOutTags.cbegin(), m_laidOutTags.cend(), clip.top(),
            [this](int index, int y) { return m_tags.at(index).rect.bottom() < y; });
        for (; first != m_laidOutTags.cend(); ++first) {
            const TagState &tag = m_tags.at(*first);
            if (tag.rect.top() > clip.bottom()) break;
            if (!tag.rect.intersects(clip)) continue;

            const QString line1 = m_showCount ? QString("%1  %2").arg(tag.text).arg(tag.count) : tag.text;
            const QString line2 = m_showTranslation ? tryGetTranslation(tag.text) : QString();

            QColor bgColor = AppStyle::color("buttonBg");
            const VisualRole visualRole = m_visualRoles.isEmpty()
                ? m_defaultVisualRole
                : m_visualRoles.value(normalizedTagKey(tag.text), m_defaultVisualRole);
            if (visualRole == VisualNegative) bgColor = AppStyle::color("negativeTagBg");
            if (!m_diffStates.isEmpty()) {
                const DiffState diffState = m_diffStates.value(tag.text, DiffNone);
                if (diffState == DiffOnlyA) bgColor = AppStyle::color("imgCompareA");
                else if (diffState == DiffOnlyB) bgColor = AppStyle::color("imgCompareB");
                else if (diffState == DiffCommon) bgColor = AppStyle::color("tagDiffCommon");
            }
            if (tag.selected) bgColor = AppStyle::color("accentBlue");
            p.setBrush(bgColor);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(tag.rect, 4, 4);

            const QRect innerRect = tag.rect.adjusted(paddingX, 2, -paddingX, -2);

            if (m_showTranslation) {
                p.setFont(fontEn);
                p.setPen(tag.selected ? AppStyle::color("onAccentText") : AppStyle::color("bodyText"));

                if (!tag.isFullLine) {
                    // 普通 tag：绝对单行，严禁换行
                    QRect r1(innerRect.x(), innerRect.y() + 2, innerRect.width(), 18);
                    p.drawText(r1, Qt::AlignCenter | Qt::TextSingleLine, line1);

                    if (!line2.isEmpty()) {
                        p.setFont(fontCn);
                        p.setPen(tag.selected ? AppStyle::color("thumbBorder") : AppStyle::color("mutedText"));
                        QRect r2(innerRect.x(), r1.bottom() + 2, innerRect.width(), 16);
                        p.drawText(r2, Qt::AlignCenter | Qt::TextSingleLine, line2);
                    }
                } else {
                    // 独占整行超长 tag：多行折行排布
                    if (line2.isEmpty()) {
                        p.drawText(innerRect, Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, line1);
                    } else {
                        QRect b1 = fmEn.boundingRect(QRect(0, 0, innerRect.width(), 10000),
                                                     Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, line1);
                        int h1 = qMax(18, b1.height());
                        QRect r1(innerRect.x(), innerRect.y() + 2, innerRect.width(), h1);
                        p.drawText(r1, Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, line1);

                        p.setFont(fontCn);
                        p.setPen(tag.selected ? AppStyle::color("thumbBorder") : AppStyle::color("mutedText"));
                        const int r2Y = r1.bottom() + 4;
                        QRect r2(innerRect.x(), r2Y, innerRect.width(), qMax(14, innerRect.bottom() - r2Y + 1));
                        p.drawText(r2, Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, line2);
                    }
                }
            } else {
                p.setFont(fontEn);
                p.setPen(tag.selected ? AppStyle::color("onAccentText") : AppStyle::color("bodyText"));

                if (tag.isFullLine) {
                    p.drawText(innerRect, Qt::AlignCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, line1);
                } else {
                    // 普通 tag：绝对单行，严禁换行
                    p.drawText(innerRect, Qt::AlignCenter | Qt::TextSingleLine, line1);
                }
            }
        }

        if (!m_loadMoreRect.isNull() &&
            (clipRect.isNull() || m_loadMoreRect.intersects(clipRect.adjusted(-4, -4, 4, 4)))) {
            const int hiddenCount = qMax(1, int(m_tags.size()) - m_renderedTagCount);
            const QString moreText = AppText::tr("⬇ 展开更多 Tag (剩余 %1 个)").arg(hiddenCount);
            p.setBrush(AppStyle::color("hoverBg"));
            p.setPen(QPen(AppStyle::color("accentBlue"), 1.0));
            p.drawRoundedRect(m_loadMoreRect, 4, 4);
            p.setFont(fontEn);
            p.setPen(AppStyle::color("accentBlue"));
            p.drawText(m_loadMoreRect, Qt::AlignCenter | Qt::TextSingleLine, moreText);
        }
    }

    void rebuildCache() {
        ensureLayout();

        const QSize cacheSize(qMax(1, width()), qMax(1, m_calculatedHeight));
        if (!shouldUsePixmapCache(cacheSize)) {
            m_cachedPixmap = QPixmap();
            m_cacheDirty = false;
            return;
        }

        const qreal dpr = qMax<qreal>(1.0, devicePixelRatioF());
        const QSize physicalSize(qCeil(cacheSize.width() * dpr), qCeil(cacheSize.height() * dpr));
        m_cachedPixmap = QPixmap(physicalSize);
        m_cachedPixmap.setDevicePixelRatio(dpr);
        m_cachedPixmap.fill(Qt::transparent);

        QPainter p(&m_cachedPixmap);
        paintTags(p, QRect(QPoint(0, 0), cacheSize));

        m_cacheDirty = false;
    }

    // 规范化翻译词条的中文字段，兼容两种 autocomplete 词表格式（与表格/自动补全保持一致）：
    //   a1111:   "一个女孩"                 -> "一个女孩"
    //   ComfyUI: "1girl 人物-一个女孩,7968938" -> "人物-一个女孩"
    // 即：去掉末尾的 ",数字"（优先级/使用次数），再去掉开头重复的英文 tag 前缀。
    static QString cleanTranslationValue(const QString &tag, const QString &raw) {
        QString display = raw.trimmed();

        // 1. 去掉末尾的 ",<数字>"
        const int lastComma = display.lastIndexOf(',');
        if (lastComma > 0) {
            const QString tail = display.mid(lastComma + 1).trimmed();
            bool numeric = !tail.isEmpty();
            for (const QChar c : tail) { if (!c.isDigit()) { numeric = false; break; } }
            if (numeric) display = display.left(lastComma).trimmed();
        }

        // 2. 去掉开头重复的英文 tag 前缀（含 空格/下划线 变体）
        if (!display.isEmpty() && !tag.isEmpty()) {
            QStringList prefixes;
            prefixes << tag;
            QString spaced = tag; spaced.replace('_', ' '); if (spaced != tag) prefixes << spaced;
            QString underscored = tag; underscored.replace(' ', '_'); if (underscored != tag) prefixes << underscored;
            for (const QString &prefix : prefixes) {
                if (display.size() > prefix.size() + 1 &&
                    display.startsWith(prefix, Qt::CaseInsensitive) &&
                    display.at(prefix.size()).isSpace()) {
                    display = display.mid(prefix.size()).trimmed();
                    break;
                }
            }
            // 翻译字段与 tag 完全相同 -> 视为没有翻译
            if (display.compare(tag, Qt::CaseInsensitive) == 0) return QString();
        }
        return display;
    }

    // === 新增：模糊匹配查找函数 ===
    QString tryGetTranslation(const QString &key) const {
        if (!m_translationMap) return "";

        // 1. 尝试精确匹配 (white_hair -> white_hair)
        if (m_translationMap->contains(key)) {
            return cleanTranslationValue(key, m_translationMap->value(key));
        }

        // 2. 尝试将 空格 替换为 下划线 (white hair -> white_hair)
        if (key.contains(' ')) {
            QString k = key;
            k.replace(' ', '_');
            if (m_translationMap->contains(k)) return cleanTranslationValue(key, m_translationMap->value(k));
        }

        // 3. 尝试将 下划线 替换为 空格 (white_hair -> white hair)
        if (key.contains('_')) {
            QString k = key;
            k.replace('_', ' ');
            if (m_translationMap->contains(k)) return cleanTranslationValue(key, m_translationMap->value(k));
        }

        return ""; // 没找到
    }

    QString categoryForTag(const QString &tag) const {
        const QString display = tryGetTranslation(tag);
        if (display.isEmpty()) return QString();
        int dash = display.indexOf('-');
        if (dash < 0) dash = display.indexOf(QChar(0xFF0D));
        if (dash < 0) dash = display.indexOf(QChar(0x2014));
        if (dash < 0) dash = display.indexOf(QChar(0x2013));
        return dash > 0 ? display.left(dash).trimmed() : QString();
    }

    void paintEvent(QPaintEvent *event) override {
        if (width() <= 0 || height() <= 0) return;

        const QSize expectedSize(qMax(1, width()), qMax(1, height()));
        const qreal expectedDpr = qMax<qreal>(1.0, devicePixelRatioF());
        const bool useCache = shouldUsePixmapCache(expectedSize);
        QSize cachedLogicalSize;
        if (!m_cachedPixmap.isNull()) {
            cachedLogicalSize = QSize(
                qRound(m_cachedPixmap.width() / qMax<qreal>(1.0, m_cachedPixmap.devicePixelRatio())),
                qRound(m_cachedPixmap.height() / qMax<qreal>(1.0, m_cachedPixmap.devicePixelRatio()))
            );
        }

        if (m_cacheDirty ||
            m_layoutDirty ||
            (useCache && m_cachedPixmap.isNull()) ||
            (useCache && cachedLogicalSize != expectedSize) ||
            (useCache && !qFuzzyCompare(m_cachedPixmap.devicePixelRatio(), expectedDpr))) {
            rebuildCache();
        }

        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing);
        if (useCache && !m_cachedPixmap.isNull()) {
            p.drawPixmap(0, 0, m_cachedPixmap);
        } else {
            paintTags(p, event->rect());
        }

        // Defer layout until after painting, including inside nested scroll areas.
        if (!m_expansionQueued && endOfBatchVisible()) {
            m_expansionQueued = true;
            QTimer::singleShot(0, this, [this] {
                m_expansionQueued = false;
                if (endOfBatchVisible()) expandNextBatch();
            });
        }
    }

    bool endOfBatchVisible() const {
        return m_autoExpandOnScroll && m_renderedTagCount < m_tags.size()
            && visibleRegion().intersects(QRect(0, m_calculatedHeight - 1, width(), 1));
    }

    void expandNextBatch() {
        const int remaining = int(m_tags.size()) - m_displayLimit;
        m_displayLimit += remaining <= 600 ? remaining : 500;
        if (m_autoExpandOnScroll && !m_layoutDirty && m_layoutWidth == width()
            && m_laidOutTags.size() == m_renderedTagCount) {
            ensureLayout(true);
            update();
        } else {
            invalidateLayoutAndCache();
        }
    }

    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        if (event->size().width() != event->oldSize().width()) {
            invalidateLayoutAndCache();
        }
    }

    void mousePressEvent(QMouseEvent *event) override {
        ensureLayout();
        if (event->button() == Qt::LeftButton) {
            if (!m_loadMoreRect.isNull() && m_loadMoreRect.contains(event->pos())) {
                expandNextBatch();
                event->accept();
                return;
            }
            bool changed = false;
            int clickedIndex = -1;
            for (int i = 0; i < m_tags.size(); ++i) {
                if (!m_tags[i].rect.isNull() && m_tags[i].rect.contains(event->pos())) {
                    clickedIndex = i;
                    break;
                }
            }
            if (clickedIndex >= 0) {
                if (m_editingEnabled) {
                    m_editPressTag = m_tags[clickedIndex].text;
                    m_editPressWasSelected = m_tags[clickedIndex].selected;
                }
                const bool shiftPressed = event->modifiers().testFlag(Qt::ShiftModifier);
                const bool ctrlPressed = event->modifiers().testFlag(Qt::ControlModifier);
                if (shiftPressed && m_lastClickedIndex >= 0) {
                    if (!ctrlPressed) {
                        for (auto &tag : m_tags) tag.selected = false;
                        for (auto &tag : m_allTags) tag.selected = false;
                    }
                    const int begin = qMin(m_lastClickedIndex, clickedIndex);
                    const int end = qMax(m_lastClickedIndex, clickedIndex);
                    QSet<QString> range;
                    for (int i = begin; i <= end; ++i) {
                        m_tags[i].selected = true;
                        range.insert(m_tags[i].text);
                    }
                    for (auto &tag : m_allTags) if (range.contains(tag.text)) tag.selected = true;
                } else {
                    setSelectedByText(m_tags[clickedIndex].text, !m_tags[clickedIndex].selected);
                }
                m_lastClickedIndex = clickedIndex;
                changed = true;
            }
            if (changed) {
                m_cacheDirty = true;
                update();
                emit filterChanged(getSelectedTags());
            }
        }
        QWidget::mousePressEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override {
        ensureLayout();
        if (m_editingEnabled && event->button() == Qt::LeftButton) {
            for (const TagState &tag : std::as_const(m_tags)) {
                if (tag.rect.contains(event->pos())) {
                    if (tag.text == m_editPressTag && tag.selected != m_editPressWasSelected) {
                        setSelectedByText(tag.text, m_editPressWasSelected);
                        m_cacheDirty = true;
                        update();
                        emit filterChanged(getSelectedTags());
                    }
                    emit tagEditRequested(tag.text);
                    event->accept();
                    return;
                }
            }
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent *event) override {
        ensureLayout();
        QString clickedTag;
        for (const auto &tag : m_tags) {
            if (tag.rect.contains(event->pos())) {
                clickedTag = tag.text;
                break;
            }
        }

        QMenu menu(this);
        if (!clickedTag.isEmpty()) {
            QAction *actCopy = menu.addAction(AppText::tr("复制 \"") + clickedTag + "\"");
            connect(actCopy, &QAction::triggered, this, [clickedTag](){
                QApplication::clipboard()->setText(clickedTag);
            });
        }

        bool hasSelection = !getSelectedTags().isEmpty();
        if (hasSelection) {
            QAction *actCopyAll = menu.addAction(AppText::tr("复制已选中的 Tags"));
            connect(actCopyAll, &QAction::triggered, this, [this](){
                QApplication::clipboard()->setText(clipboardTextForVisibleTags(true));
            });
        }

        QAction *actCopyEverything = menu.addAction(AppText::tr("复制全部 Tags"));
        connect(actCopyEverything, &QAction::triggered, this, [this](){
            QApplication::clipboard()->setText(clipboardTextForVisibleTags(false));
        });

        QAction *actBatchExport = menu.addAction(AppText::tr("批量导出 Tags..."));
        connect(actBatchExport, &QAction::triggered, this, [this](){
            showBatchExportDialog();
        });

        if (!menu.isEmpty()) menu.exec(event->globalPos());
    }

private:
    QList<TagState> m_allTags;
    QList<TagState> m_tags;
    int m_lastClickedIndex = -1;

    QString clipboardTextForVisibleTags(bool selectedOnly) const {
        QStringList ordered;
        ordered.reserve(m_tags.size());
        for (const TagState &tag : m_tags) {
            if (!selectedOnly || tag.selected) ordered.append(tag.text);
        }
        if (m_sortMode != SortByCategory || ordered.isEmpty()) return ordered.join(", ");

        QStringList groups;
        QStringList currentGroup;
        QString currentCategory;
        bool haveCategory = false;
        for (const QString &tag : ordered) {
            const QString category = categoryForTag(tag);
            if (haveCategory && category.compare(currentCategory, Qt::CaseInsensitive) != 0) {
                if (!currentGroup.isEmpty()) groups.append(currentGroup.join(", "));
                currentGroup.clear();
            }
            currentCategory = category;
            haveCategory = true;
            currentGroup.append(tag);
        }
        if (!currentGroup.isEmpty()) groups.append(currentGroup.join(", "));
        return groups.join("\n\n");
    }

    QString escapeCsvField(QString text) const {
        if (text.contains('"')) text.replace("\"", "\"\"");
        if (text.contains(',') || text.contains('"') || text.contains('\n') || text.contains('\r')) {
            text = "\"" + text + "\"";
        }
        return text;
    }

    QVector<QPair<QString, int>> allTagRows() const {
        QVector<QPair<QString, int>> rows;
        rows.reserve(m_tags.size());
        for (const auto &tag : m_tags) {
            rows.append(qMakePair(tag.text, tag.count));
        }
        return rows;
    }

    QVector<QPair<QString, int>> selectedTagRows() const {
        QVector<QPair<QString, int>> rows;
        for (const auto &tag : m_tags) {
            if (tag.selected) rows.append(qMakePair(tag.text, tag.count));
        }
        return rows;
    }

    void showBatchExportDialog() {
        const QVector<QPair<QString, int>> allRows = allTagRows();
        if (allRows.isEmpty()) {
            QMessageBox::information(nullptr, AppText::tr("提示"), AppText::tr("没有可导出的 Tag。"));
            return;
        }

        const QVector<QPair<QString, int>> selectedRows = selectedTagRows();
        QDialog dlg;
        dlg.setWindowTitle(AppText::tr("批量导出 Tags"));
        dlg.setMinimumWidth(420);

        QVBoxLayout *root = new QVBoxLayout(&dlg);
        root->addWidget(new QLabel(AppText::tr("导出范围:"), &dlg));

        QComboBox *rangeBox = new QComboBox(&dlg);
        if (!selectedRows.isEmpty()) rangeBox->addItem(AppText::tr("选中项"), "selected");
        rangeBox->addItem(AppText::tr("全部"), "all");
        rangeBox->addItem(AppText::tr("Top K（按使用次数排序）"), "top");
        rangeBox->addItem(AppText::tr("使用次数 >= K"), "count");
        root->addWidget(rangeBox);

        QHBoxLayout *valueRow = new QHBoxLayout();
        QLabel *valueLabel = new QLabel(AppText::tr("K:"), &dlg);
        QSpinBox *valueSpin = new QSpinBox(&dlg);
        int maxCount = 1;
        for (const auto &row : allRows) maxCount = qMax(maxCount, row.second);
        const int allRowCount = allRows.size();
        valueSpin->setRange(1, qMax(1, allRowCount));
        valueSpin->setValue(qMin(50, allRowCount));
        valueRow->addWidget(valueLabel);
        valueRow->addWidget(valueSpin, 1);
        root->addLayout(valueRow);

        root->addWidget(new QLabel(AppText::tr("输出方式:"), &dlg));
        QComboBox *outputBox = new QComboBox(&dlg);
        outputBox->addItem(AppText::tr("复制到剪贴板"), "copy");
        outputBox->addItem(AppText::tr("导出 CSV"), "csv");
        root->addWidget(outputBox);

        QLabel *columnsLabel = new QLabel(AppText::tr("CSV 导出列:"), &dlg);
        root->addWidget(columnsLabel);
        QHBoxLayout *columnsRow = new QHBoxLayout();
        QCheckBox *chkTag = new QCheckBox(AppText::tr("Tag"), &dlg);
        QCheckBox *chkCount = new QCheckBox(AppText::tr("Count"), &dlg);
        chkTag->setChecked(true);
        chkCount->setChecked(true);
        columnsRow->addWidget(chkTag);
        columnsRow->addWidget(chkCount);
        columnsRow->addStretch(1);
        root->addLayout(columnsRow);

        auto refreshValueRow = [rangeBox, valueLabel, valueSpin, maxCount, count = allRowCount]() {
            const QString mode = rangeBox->currentData().toString();
            const bool needsValue = (mode == "top" || mode == "count");
            valueLabel->setEnabled(needsValue);
            valueSpin->setEnabled(needsValue);
            if (mode == "top") {
                valueLabel->setText(AppText::tr("K:"));
                valueSpin->setRange(1, qMax(1, count));
                valueSpin->setValue(qMin(valueSpin->value(), count));
            } else if (mode == "count") {
                valueLabel->setText(AppText::tr("K:"));
                valueSpin->setRange(1, maxCount);
                valueSpin->setValue(qMin(valueSpin->value(), maxCount));
            }
        };
        connect(rangeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, refreshValueRow);
        refreshValueRow();

        auto refreshColumnOptions = [outputBox, columnsLabel, chkTag, chkCount]() {
            const bool csvMode = outputBox->currentData().toString() == "csv";
            columnsLabel->setEnabled(csvMode);
            chkTag->setEnabled(csvMode);
            chkCount->setEnabled(csvMode);
        };
        connect(outputBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, refreshColumnOptions);
        refreshColumnOptions();

        QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        root->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

        if (dlg.exec() != QDialog::Accepted) return;

        QVector<QPair<QString, int>> rows;
        const QString rangeMode = rangeBox->currentData().toString();
        if (rangeMode == "selected") {
            rows = selectedRows;
        } else if (rangeMode == "all") {
            rows = allRows;
        } else if (rangeMode == "top") {
            rows = allRows;
            std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
                if (a.second != b.second) return a.second > b.second;
                return a.first < b.first;
            });
            rows.resize(qMin(valueSpin->value(), int(rows.size())));
        } else {
            const int threshold = valueSpin->value();
            for (const auto &row : allRows) {
                if (row.second >= threshold) rows.append(row);
            }
        }

        if (rows.isEmpty()) {
            QMessageBox::information(nullptr, AppText::tr("提示"), AppText::tr("没有符合条件的 Tag。"));
            return;
        }

        if (outputBox->currentData().toString() == "copy") {
            QStringList tags;
            tags.reserve(rows.size());
            for (const auto &row : rows) tags.append(row.first);
            QApplication::clipboard()->setText(tags.join(", "));
            return;
        }

        QString fileName = QFileDialog::getSaveFileName(nullptr, AppText::tr("导出 Tags 到 CSV"), "", AppText::tr("CSV Files (*.csv)"));
        if (fileName.isEmpty()) return;
        if (!fileName.endsWith(".csv", Qt::CaseInsensitive)) fileName += ".csv";

        QStringList headers;
        if (chkTag->isChecked()) headers << "Tag";
        if (chkCount->isChecked()) headers << "Count";
        if (headers.isEmpty()) {
            QMessageBox::information(nullptr, AppText::tr("提示"), AppText::tr("请至少选择一列导出。"));
            return;
        }

        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(nullptr, AppText::tr("错误"), AppText::tr("无法写入文件。"));
            return;
        }

        file.write("\xEF\xBB\xBF", 3);
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8);
        out << headers.join(",") << "\n";
        for (const auto &row : rows) {
            QStringList values;
            if (chkTag->isChecked()) values << escapeCsvField(row.first);
            if (chkCount->isChecked()) values << QString::number(row.second);
            out << values.join(",") << "\n";
        }
        QMessageBox::information(nullptr, AppText::tr("成功"), AppText::tr("导出成功！"));
    }
};

#endif // TAGFLOWWIDGET_H
