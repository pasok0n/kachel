// SPDX-License-Identifier: GPL-2.0-or-later

#include "layouts.h"

#include <algorithm>
#include <cmath>

namespace Layouts {

// Extreme panoramas and strips get cropped in the wall instead of
// collapsing into a sliver.
static qreal clampAspect(qreal aspect)
{
    return std::clamp(aspect, 0.35, 4.0);
}

Result masonry(const QList<qreal> &aspects, qreal width, qreal columnWidth, qreal spacing)
{
    Result result;
    const qreal available = width - 2 * spacing;
    if (available <= 0 || aspects.isEmpty())
        return result;

    const int columns = std::max(1, int(std::lround((available + spacing) / (columnWidth + spacing))));
    const qreal tileWidth = (available - (columns - 1) * spacing) / columns;
    QList<qreal> bottoms(columns, spacing);

    result.rects.reserve(aspects.size());
    for (qreal aspect : aspects) {
        const auto shortest = std::min_element(bottoms.begin(), bottoms.end());
        const auto column = std::distance(bottoms.begin(), shortest);
        const qreal height = tileWidth / clampAspect(aspect);
        result.rects.append(QRectF(spacing + column * (tileWidth + spacing), *shortest, tileWidth, height));
        *shortest += height + spacing;
    }
    result.height = *std::max_element(bottoms.cbegin(), bottoms.cend());
    return result;
}

Result justified(const QList<qreal> &aspects, qreal width, qreal rowHeight, qreal spacing)
{
    Result result;
    const qreal available = width - 2 * spacing;
    if (available <= 0 || aspects.isEmpty())
        return result;

    result.rects.reserve(aspects.size());
    qreal y = spacing;

    // Height at which `count` tiles with this aspect sum exactly fill a row.
    const auto fittingHeight = [&](qreal aspectSum, qsizetype count) {
        return std::max(1.0, (available - (count - 1) * spacing) / aspectSum);
    };
    const auto placeRow = [&](qsizetype first, qsizetype last, qreal height) {
        qreal x = spacing;
        for (qsizetype i = first; i < last; ++i) {
            const qreal tileWidth = clampAspect(aspects[i]) * height;
            result.rects.append(QRectF(x, y, tileWidth, height));
            x += tileWidth + spacing;
        }
        y += height + spacing;
    };

    qsizetype first = 0;
    qreal sum = 0;
    for (qsizetype i = 0; i < aspects.size(); ++i) {
        const qreal aspect = clampAspect(aspects[i]);
        const qreal withTile = fittingHeight(sum + aspect, i - first + 1);
        if (withTile > rowHeight) {
            sum += aspect;
            continue;
        }
        // The row is full. Break before or after this tile, whichever lands
        // closer to the wanted height.
        const bool hasOthers = i > first;
        const qreal withoutTile = hasOthers ? fittingHeight(sum, i - first) : 0;
        if (hasOthers && withoutTile / rowHeight < rowHeight / withTile) {
            placeRow(first, i, withoutTile);
            first = i;
            sum = aspect;
            // A very wide tile can fill the next row on its own.
            const qreal alone = fittingHeight(aspect, 1);
            if (alone <= rowHeight) {
                placeRow(i, i + 1, alone);
                first = i + 1;
                sum = 0;
            }
        } else {
            placeRow(first, i + 1, withTile);
            first = i + 1;
            sum = 0;
        }
    }
    if (first < aspects.size())
        placeRow(first, aspects.size(), std::min(rowHeight, fittingHeight(sum, aspects.size() - first)));

    result.height = y;
    return result;
}

}
