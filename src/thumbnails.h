// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "medialibrary.h"

#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>

#include <atomic>

class VideoThumbnailer;

namespace Thumbnails {

// Longest side in pixels.
inline constexpr int SmallBox = 400;
inline constexpr int MediumBox = 800;
inline constexpr int LargeBox = 1280;

// The smallest box that still looks sharp at this size in device pixels.
int boxFor(qreal longestSide);

QString address(const MediaItem &item, int box);
// Videos have a single thumbnail, so `box` is ignored for them.
QString cacheFile(const MediaItem &item, int box);
bool store(const QImage &image, const QString &file);

inline constexpr qint64 CacheLimit = 250'000'000; // bytes
// Deletes the thumbnails that haven't been used for the longest time.
void pruneCache(qint64 limit = CacheLimit);

}

// Serves image://thumb/... from a disk cache, creating thumbnails on demand.
class ThumbnailProvider : public QQuickAsyncImageProvider
{
public:
    explicit ThumbnailProvider(VideoThumbnailer *videos);
    ~ThumbnailProvider() override;

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    VideoThumbnailer *m_videos;
    QThreadPool m_pool;
    std::atomic_int m_priority = 0;
};
