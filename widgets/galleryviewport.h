#pragma once

#include <QListWidget>
#include <algorithm>

namespace GalleryViewport {
struct Candidate {
    QListWidgetItem *item;
    bool visible;
    int distance;
};

// Static left-to-right grids. rowAt enumerates unhidden rows in display order.
template<typename RowAt>
QList<Candidate> nearby(QListWidget &view, int count, RowAt rowAt)
{
    QList<Candidate> result;
    const QRect viewport = view.viewport()->rect();
    if (viewport.isEmpty()) return result;
    const QRect area = viewport.adjusted(-viewport.width(), -viewport.height(),
                                         viewport.width(), viewport.height());
    const int cellHeight = view.gridSize().height();
    int first = 0, last = count;
    while (first < last) {
        const int mid = first + (last - first) / 2;
        const QRect rect = view.visualItemRect(view.item(rowAt(mid)));
        if (rect.bottom() < area.top() - cellHeight) first = mid + 1;
        else last = mid;
    }
    for (int i = first; i < count; ++i) {
        auto *item = view.item(rowAt(i));
        const QRect rect = view.visualItemRect(item);
        if (rect.top() > area.bottom() + cellHeight) break;
        if (rect.intersects(area))
            result.append({item, rect.intersects(viewport), (rect.center() - viewport.center()).manhattanLength()});
    }
    std::sort(result.begin(), result.end(), [](const Candidate &a, const Candidate &b) {
        return a.visible != b.visible ? a.visible : a.distance < b.distance;
    });
    return result;
}
}
