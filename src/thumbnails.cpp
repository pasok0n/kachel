// SPDX-License-Identifier: GPL-2.0-or-later

#include "thumbnails.h"
#include "videothumbnailer.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMutex>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

#include <algorithm>
#include <memory>
#include <utility>

namespace Thumbnails {

int boxFor(qreal longestSide)
{
    for (int box : {SmallBox, MediumBox}) {
        if (longestSide <= box * 1.1)
            return box;
    }
    return LargeBox;
}

QString address(const MediaItem &item, int box)
{
    const QString key = QStringLiteral("%1\n%2\n%3\n%4")
                            .arg(box).arg(int(item.kind)).arg(item.modified).arg(item.path);
    // Encoded, because file names may contain %, # and ?.
    return QStringLiteral("image://thumb/")
        + QString::fromLatin1(key.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

static MediaItem parse(const QString &id, int &box)
{
    const QString key = QString::fromUtf8(QByteArray::fromBase64(id.toLatin1(), QByteArray::Base64UrlEncoding));
    MediaItem item;
    box = key.section('\n', 0, 0).toInt();
    item.kind = MediaItem::Kind(key.section('\n', 1, 1).toInt());
    item.modified = key.section('\n', 2, 2).toLongLong();
    item.path = key.section('\n', 3);
    return item;
}

QString cacheFile(const MediaItem &item, int box)
{
    static const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbnails";
    const QByteArray source = item.path.toUtf8() + '\n' + QByteArray::number(item.modified);
    const QString hash = QString::fromLatin1(QCryptographicHash::hash(source, QCryptographicHash::Sha1).toHex());
    const QString size = item.kind == MediaItem::Video ? QStringLiteral("video") : QString::number(box);
    return folder + '/' + hash + '-' + size;
}

bool store(const QImage &image, const QString &file)
{
    QDir().mkpath(QFileInfo(file).path());
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    const bool written = image.hasAlphaChannel() ? image.save(&out, "PNG") : image.save(&out, "JPEG", 88);
    return written && out.commit();
}

static QImage load(const MediaItem &item, int box)
{
    const QString cached = cacheFile(item, box);
    if (QFile::exists(cached)) {
        const QImage image = QImageReader(cached).read();
        if (!image.isNull() || item.kind == MediaItem::Video)
            return image;
    }
    if (item.kind == MediaItem::Video)
        return {};

    QImageReader reader(item.path);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true);
    const QSize size = reader.size();
    if (std::max(size.width(), size.height()) > box)
        reader.setScaledSize(size.scaled(box, box, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    QImage image = reader.read();
    if (std::max(image.width(), image.height()) > box)
        image = image.scaled(box, box, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (!image.isNull() && image.size() != size)
        store(image, cached);
    return image;
}

}

namespace {

class Response;

// Shared with the worker, which may outlive the response.
struct Ticket {
    QMutex mutex;
    Response *response = nullptr;
    std::atomic_bool cancelled = false;
};

class Response : public QQuickImageResponse
{
public:
    Response() : ticket(std::make_shared<Ticket>()) { ticket->response = this; }
    ~Response() override
    {
        QMutexLocker lock(&ticket->mutex);
        ticket->response = nullptr;
    }
    QQuickTextureFactory *textureFactory() const override
    {
        return image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage(image);
    }
    QString errorString() const override
    {
        return image.isNull() ? QStringLiteral("No thumbnail") : QString();
    }
    void cancel() override { ticket->cancelled = true; }

    QImage image;
    std::shared_ptr<Ticket> ticket;
};

void deliver(const std::shared_ptr<Ticket> &ticket, const QImage &image)
{
    QMutexLocker lock(&ticket->mutex);
    if (Response *response = std::exchange(ticket->response, nullptr)) {
        response->image = image;
        emit response->finished();
    }
}

}

ThumbnailProvider::ThumbnailProvider(VideoThumbnailer *videos)
    : m_videos(videos)
{
    // Leave room for the threads that draw the wall.
    m_pool.setMaxThreadCount(std::max(2, QThread::idealThreadCount() / 2));
    m_pool.setThreadPriority(QThread::LowPriority);
}

ThumbnailProvider::~ThumbnailProvider()
{
    m_pool.clear();
    m_pool.waitForDone();
}

QQuickImageResponse *ThumbnailProvider::requestImageResponse(const QString &id, const QSize &)
{
    auto *response = new Response;
    int box = 0;
    const MediaItem item = Thumbnails::parse(id, box);

    // Newest request first: what the user is looking at now beats what they
    // scrolled past.
    m_pool.start([item, box, ticket = response->ticket, videos = m_videos] {
        if (ticket->cancelled)
            return deliver(ticket, {});
        QImage image = Thumbnails::load(item, box);
        // The format textures need; otherwise it is converted while drawing.
        if (!image.isNull())
            image.convertTo(image.hasAlphaChannel() ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
        if (!image.isNull() || item.kind != MediaItem::Video)
            return deliver(ticket, image);
        QMetaObject::invokeMethod(videos, [=] {
            videos->request(item, {
                [ticket] { return ticket->cancelled.load(); },
                [ticket](const QImage &frame) { deliver(ticket, frame); },
            });
        }, Qt::QueuedConnection);
    }, ++m_priority);
    return response;
}
