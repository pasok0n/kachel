// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "medialibrary.h"

#include <QAbstractListModel>
#include <QRectF>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

// Lays out the whole library but only exposes tiles near the viewport, so the
// number of live tiles stays small however many pictures there are.
//
// Rows are slots in no particular order. While scrolling, slots that are far
// away get reassigned to new pictures, because updating a tile is much cheaper
// than destroying one and creating another.
class WallModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(MediaLibrary *library READ library WRITE setLibrary NOTIFY libraryChanged)
    Q_PROPERTY(Mode mode MEMBER m_mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(qreal width MEMBER m_width WRITE setWidth NOTIFY widthChanged)
    Q_PROPERTY(qreal tileSize MEMBER m_tileSize WRITE setTileSize NOTIFY tileSizeChanged)
    Q_PROPERTY(qreal spacing MEMBER m_spacing WRITE setSpacing NOTIFY spacingChanged)
    Q_PROPERTY(qreal pixelRatio MEMBER m_pixelRatio WRITE setPixelRatio NOTIFY pixelRatioChanged)
    Q_PROPERTY(qreal viewportY MEMBER m_viewportY WRITE setViewportY NOTIFY viewportYChanged)
    Q_PROPERTY(qreal viewportHeight MEMBER m_viewportHeight WRITE setViewportHeight NOTIFY viewportHeightChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged)

public:
    enum Mode { Masonry, Justified };
    Q_ENUM(Mode)

    enum Role { MediaIndex = Qt::UserRole, TileX, TileY, TileWidth, TileHeight, Url, Name, IsVideo, IsAnimated, Thumbnail };

    explicit WallModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    MediaLibrary *library() const { return m_library; }
    qreal contentHeight() const { return m_contentHeight; }

    void setLibrary(MediaLibrary *library);
    void setMode(Mode mode);
    void setWidth(qreal width);
    void setTileSize(qreal size);
    void setSpacing(qreal spacing);
    void setPixelRatio(qreal ratio);
    void setViewportY(qreal y);
    void setViewportHeight(qreal height);

    Q_INVOKABLE QRectF tileRect(int mediaIndex) const;
    Q_INVOKABLE QList<int> itemsInView() const;

signals:
    void libraryChanged();
    void modeChanged();
    void widthChanged();
    void tileSizeChanged();
    void spacingChanged();
    void pixelRatioChanged();
    void viewportYChanged();
    void viewportHeightChanged();
    void contentHeightChanged();
    // The layout changed; scroll here to keep the same pictures in view.
    void scrollRequested(qreal y);

private:
    void reset();
    void replaceItems(const QList<int> &newIndexes);
    void relayout();
    void updateVisible();
    void trim();
    QList<int> itemsNearViewport() const;

    MediaLibrary *m_library = nullptr;
    Mode m_mode = Masonry;
    qreal m_width = 0;
    qreal m_tileSize = 260;
    qreal m_spacing = 6;
    qreal m_pixelRatio = 1;
    qreal m_viewportY = 0;
    qreal m_viewportHeight = 0;
    qreal m_contentHeight = 0;
    QList<QRectF> m_rects;  // one per library item
    QList<int> m_slots;     // library index shown by each row of this model
    QTimer m_relayoutTimer;
    bool m_updating = false;
};
