// SPDX-License-Identifier: GPL-2.0-or-later

#include "wallmodel.h"
#include "layouts.h"
#include "thumbnails.h"

#include <algorithm>
#include <cmath>

WallModel::WallModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Collapses several property changes into one layout pass.
    m_relayoutTimer.setSingleShot(true);
    m_relayoutTimer.setInterval(0);
    connect(&m_relayoutTimer, &QTimer::timeout, this, &WallModel::relayout);
}

int WallModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_slots.size());
}

QVariant WallModel::data(const QModelIndex &index, int role) const
{
    if (!m_library || index.row() < 0 || index.row() >= m_slots.size())
        return {};
    const int mediaIndex = m_slots[index.row()];
    if (mediaIndex >= m_library->count() || mediaIndex >= m_rects.size())
        return {};
    const MediaItem &item = m_library->items()[mediaIndex];
    const QRectF &rect = m_rects[mediaIndex];

    switch (role) {
    case MediaIndex: return mediaIndex;
    case TileX: return rect.x();
    case TileY: return rect.y();
    case TileWidth: return rect.width();
    case TileHeight: return rect.height();
    case Url: return item.url();
    case Name: return item.name();
    case IsVideo: return item.kind == MediaItem::Video;
    case IsAnimated: return item.kind == MediaItem::Animated;
    case Thumbnail:
        return item.thumbnail(Thumbnails::boxFor(std::max(rect.width(), rect.height()) * m_pixelRatio));
    }
    return {};
}

QHash<int, QByteArray> WallModel::roleNames() const
{
    return {
        {MediaIndex, "mediaIndex"}, {TileX, "tileX"}, {TileY, "tileY"},
        {TileWidth, "tileWidth"}, {TileHeight, "tileHeight"}, {Url, "url"},
        {Name, "name"}, {IsVideo, "isVideo"}, {IsAnimated, "isAnimated"},
        {Thumbnail, "thumbnail"},
    };
}

void WallModel::setLibrary(MediaLibrary *library)
{
    if (m_library == library)
        return;
    if (m_library)
        m_library->disconnect(this);
    m_library = library;
    if (library) {
        connect(library, &MediaLibrary::itemsReplaced, this, &WallModel::replaceItems);
        connect(library, &MediaLibrary::itemsAppended, &m_relayoutTimer, qOverload<>(&QTimer::start));
        connect(library, &MediaLibrary::aspectChanged, &m_relayoutTimer, qOverload<>(&QTimer::start));
    }
    emit libraryChanged();
    reset();
}

void WallModel::setMode(Mode mode)
{
    if (m_mode == mode)
        return;
    m_mode = mode;
    emit modeChanged();
    m_relayoutTimer.start();
}

void WallModel::setWidth(qreal width)
{
    if (m_width == width)
        return;
    m_width = width;
    emit widthChanged();
    m_relayoutTimer.start();
}

void WallModel::setTileSize(qreal size)
{
    if (m_tileSize == size)
        return;
    m_tileSize = size;
    emit tileSizeChanged();
    m_relayoutTimer.start();
}

void WallModel::setSpacing(qreal spacing)
{
    if (m_spacing == spacing)
        return;
    m_spacing = spacing;
    emit spacingChanged();
    m_relayoutTimer.start();
}

void WallModel::setPixelRatio(qreal ratio)
{
    if (m_pixelRatio == ratio)
        return;
    m_pixelRatio = ratio;
    emit pixelRatioChanged();
    m_relayoutTimer.start();
}

void WallModel::setViewportY(qreal y)
{
    if (m_viewportY == y)
        return;
    m_viewportY = y;
    emit viewportYChanged();
    updateVisible();
}

void WallModel::setViewportHeight(qreal height)
{
    if (m_viewportHeight == height)
        return;
    m_viewportHeight = height;
    emit viewportHeightChanged();
    updateVisible();
}

QRectF WallModel::tileRect(int mediaIndex) const
{
    return m_rects.value(mediaIndex);
}

QList<int> WallModel::itemsInView() const
{
    QList<int> items;
    for (int i : m_slots) {
        if (m_rects[i].bottom() > m_viewportY && m_rects[i].top() < m_viewportY + m_viewportHeight)
            items.append(i);
    }
    return items;
}

void WallModel::reset()
{
    beginResetModel();
    m_slots.clear();
    m_rects.clear();
    endResetModel();
    relayout();
}

// Tiles keep showing the same pictures, so nothing flickers and videos go on.
void WallModel::replaceItems(const QList<int> &newIndexes)
{
    for (int row = int(m_slots.size()) - 1; row >= 0; --row) {
        if (newIndexes.value(m_slots[row], -1) >= 0)
            continue;
        beginRemoveRows({}, row, row);
        m_slots.removeAt(row);
        endRemoveRows();
    }
    // Carry the old positions over, so relayout() can find its anchor.
    QList<QRectF> rects(m_library->count());
    for (int i = 0; i < m_rects.size(); ++i) {
        if (const int to = newIndexes.value(i, -1); to >= 0)
            rects[to] = m_rects[i];
    }
    m_rects = rects;
    for (int &item : m_slots)
        item = newIndexes[item];

    relayout();
    if (!m_slots.isEmpty())
        emit dataChanged(index(0), index(int(m_slots.size()) - 1));
}

void WallModel::relayout()
{
    m_relayoutTimer.stop();
    if (!m_library || m_width <= 0)
        return;

    // Remember the topmost tile in view so it can stay where it is.
    int anchor = -1;
    if (m_viewportY > 0) {
        for (int i : std::as_const(m_slots)) {
            if (m_rects[i].bottom() > m_viewportY && (anchor < 0 || m_rects[i].top() < m_rects[anchor].top()))
                anchor = i;
        }
    }
    const qreal anchorOffset = anchor < 0 ? 0 : m_rects[anchor].top() - m_viewportY;

    QList<qreal> aspects;
    aspects.reserve(m_library->count());
    for (const MediaItem &item : m_library->items())
        aspects.append(item.aspect);
    const Layouts::Result layout = m_mode == Masonry
        ? Layouts::masonry(aspects, m_width, m_tileSize, m_spacing)
        : Layouts::justified(aspects, m_width, m_tileSize, m_spacing);

    m_rects = layout.rects;
    if (m_contentHeight != layout.height) {
        m_contentHeight = layout.height;
        emit contentHeightChanged();
    }

    const qreal wanted = anchor < 0 ? m_viewportY : m_rects[anchor].top() - anchorOffset;
    const qreal y = std::clamp(wanted, 0.0, std::max(0.0, m_contentHeight - m_viewportHeight));
    if (y != m_viewportY)
        emit scrollRequested(y);

    updateVisible();
    trim();
    if (!m_slots.isEmpty())
        emit dataChanged(index(0), index(int(m_slots.size()) - 1), {TileX, TileY, TileWidth, TileHeight, Thumbnail});
}

// Ascending. Reaches one screen further in both directions, so pictures are
// usually loaded by the time they scroll into view.
QList<int> WallModel::itemsNearViewport() const
{
    const qreal top = m_viewportY - m_viewportHeight;
    const qreal bottom = m_viewportY + 2 * m_viewportHeight;
    QList<int> items;
    for (int i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].bottom() >= top && m_rects[i].top() <= bottom)
            items.append(i);
    }
    return items;
}

void WallModel::updateVisible()
{
    // Creating tiles can move the viewport, which calls this again.
    if (m_updating)
        return;
    m_updating = true;

    QList<int> missing = itemsNearViewport();
    QList<int> freeRows;
    for (int row = 0; row < m_slots.size(); ++row) {
        const auto it = std::lower_bound(missing.begin(), missing.end(), m_slots[row]);
        if (it != missing.end() && *it == m_slots[row])
            missing.erase(it);
        else
            freeRows.append(row);
    }

    // Reuse the farthest tiles first; the others may come back into view.
    const qreal center = m_viewportY + m_viewportHeight / 2;
    const auto distance = [&](int row) { return std::abs(m_rects[m_slots[row]].center().y() - center); };
    std::sort(freeRows.begin(), freeRows.end(), [&](int a, int b) { return distance(a) > distance(b); });

    const qsizetype reused = std::min(missing.size(), freeRows.size());
    for (qsizetype i = 0; i < reused; ++i) {
        const int row = freeRows[i];
        m_slots[row] = missing[i];
        emit dataChanged(index(row), index(row));
    }
    if (reused < missing.size()) {
        const int first = int(m_slots.size());
        beginInsertRows({}, first, first + int(missing.size() - reused) - 1);
        m_slots.append(missing.mid(reused));
        endInsertRows();
    }

    m_updating = false;
}

// Drops spare tiles, for example after switching from tiny to large ones.
void WallModel::trim()
{
    const QList<int> wanted = itemsNearViewport();
    for (int row = int(m_slots.size()) - 1; row >= 0; --row) {
        if (std::binary_search(wanted.cbegin(), wanted.cend(), m_slots[row]))
            continue;
        beginRemoveRows({}, row, row);
        m_slots.removeAt(row);
        endRemoveRows();
    }
}
