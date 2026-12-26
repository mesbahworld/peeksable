#include "arranger.h"

#include <algorithm>
#include <cmath>

namespace
{
using Arranger::Layout;
using Arranger::Spacing;

/// Fills lines from the top left corner: downwards, or to the right when @p horizontal.
QList<QRect> flow(const QList<QSize> &sizes, QSize space, bool horizontal)
{
    QList<QRect> rects;
    int along = 0;
    int across = 0;
    int thickness = 0;
    for (const QSize &size : sizes) {
        const int length = horizontal ? size.width() : size.height();
        const int limit = horizontal ? space.width() : space.height();
        if (along > 0 && along + length > limit) {
            across += thickness + Spacing;
            along = thickness = 0;
        }
        rects.append(QRect(horizontal ? QPoint(along, across) : QPoint(across, along), size));
        along += length + Spacing;
        thickness = std::max(thickness, horizontal ? size.height() : size.width());
    }
    return rects;
}

/// One on top of the other. The first is in front; the others stick out from behind it.
QList<QRect> stack(const QList<QSize> &sizes, QSize space)
{
    QSize largest;
    for (const QSize &size : sizes) {
        largest = largest.expandedTo(size);
    }
    const int count = sizes.size();
    const int room = std::min(space.width() - largest.width(), space.height() - largest.height());
    const int step = count > 1 ? std::clamp(room / (count - 1), 0, 2 * Spacing) : 0;
    QList<QRect> rects;
    for (int i = 0; i < count; ++i) {
        const int offset = (count - 1 - i) * step;
        rects.append(QRect(QPoint(offset, offset), sizes.at(i)));
    }
    return rects;
}

QRect bounds(const QList<QRect> &rects)
{
    QRect all;
    for (const QRect &rect : rects) {
        all |= rect;
    }
    return all;
}

QList<QRect> grid(const QList<QSize> &sizes, const QRect &area)
{
    const int count = sizes.size();
    const int columns = std::ceil(std::sqrt(count));
    const int rows = (count + columns - 1) / columns;
    const QSize cell((area.width() - (columns - 1) * Spacing) / columns, (area.height() - (rows - 1) * Spacing) / rows);
    QList<QRect> rects;
    for (int i = 0; i < count; ++i) {
        const QRect place(area.topLeft() + QPoint((i % columns) * (cell.width() + Spacing), (i / columns) * (cell.height() + Spacing)), cell);
        const QSize size = sizes.at(i).boundedTo(cell) == sizes.at(i) ? sizes.at(i) : sizes.at(i).scaled(cell, Qt::KeepAspectRatio);
        QRect rect({}, size);
        rect.moveCenter(place.center());
        rects.append(rect);
    }
    return rects;
}
}

QList<QRect> Arranger::arrange(Layout layout, const QList<QSize> &sizes, const QRect &area)
{
    if (sizes.isEmpty()) {
        return {};
    }
    const QRect space = area.adjusted(Spacing, Spacing, -Spacing, -Spacing);
    if (layout == Layout::Grid) {
        return grid(sizes, space);
    }

    const bool horizontal = layout == Layout::Top || layout == Layout::Bottom;
    QList<QRect> rects;
    for (double scale = 1; scale > 0.05; scale *= 0.95) {
        QList<QSize> scaled;
        for (const QSize &size : sizes) {
            scaled.append((QSizeF(size) * scale).toSize());
        }
        rects = layout == Layout::Stack ? stack(scaled, space.size()) : flow(scaled, space.size(), horizontal);
        const QSize used = bounds(rects).size();
        if (used.width() <= space.width() && used.height() <= space.height()) {
            break;
        }
    }

    // So far everything starts at the top left corner. Mirror it to the wanted edge.
    const bool toRight = layout == Layout::Right || layout == Layout::Stack;
    const bool toBottom = layout == Layout::Bottom || layout == Layout::Stack;
    for (QRect &rect : rects) {
        rect.moveTopLeft({toRight ? space.right() - rect.right() : space.left() + rect.left(),
                          toBottom ? space.bottom() - rect.bottom() : space.top() + rect.top()});
    }
    return rects;
}
