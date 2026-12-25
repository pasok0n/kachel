// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QList>
#include <QRectF>

// Pure layout functions: aspect ratios (width / height) in, tile rectangles out.
// The spacing is used between tiles and as the outer padding.
namespace Layouts {

struct Result {
    QList<QRectF> rects;
    qreal height = 0;
};

// Equal-width columns; every tile goes into the currently shortest column.
Result masonry(const QList<qreal> &aspects, qreal width, qreal columnWidth, qreal spacing);

// Rows of equal height that fill the full width. The last row is not stretched.
Result justified(const QList<qreal> &aspects, qreal width, qreal rowHeight, qreal spacing);

}
