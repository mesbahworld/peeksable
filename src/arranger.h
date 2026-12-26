#pragma once

#include <QList>
#include <QRect>
#include <qqmlregistration.h>

/// Places previews next to each other in a free area of the screen.
namespace Arranger
{
Q_NAMESPACE
QML_ELEMENT

enum class Layout {
    Left, ///< A column along the left edge
    Right, ///< A column along the right edge
    Top, ///< A row along the top edge
    Bottom, ///< A row along the bottom edge
    Grid, ///< Spread evenly over the screen
    Stack, ///< On top of each other, with an edge of each one visible
};
Q_ENUM_NS(Layout)

inline constexpr int Spacing = 16;

/**
 * Returns a rectangle within @p area for each size, in the same order.
 *
 * Sizes are kept if possible. Rows and columns continue on a second line when one is full, and if
 * even that does not fit, everything shrinks by the same factor. Shapes never change.
 */
QList<QRect> arrange(Layout layout, const QList<QSize> &sizes, const QRect &area);
}
