// SPDX-License-Identifier: GPL-2.0-or-later

#include "medialibrary.h"
#include "thumbnails.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QImageReader>
#include <QSet>
#include <QtConcurrent>

#include <algorithm>

QString MediaItem::name() const
{
    return QFileInfo(path).fileName();
}

QUrl MediaItem::url() const
{
    return QUrl::fromLocalFile(path);
}

QString MediaItem::thumbnail(int box) const
{
    return Thumbnails::address(*this, box);
}

static const QSet<QString> &imageSuffixes()
{
    // Whatever this system can decode, including plugins such as kimageformats.
    static const QSet<QString> suffixes = [] {
        QSet<QString> set;
        const auto formats = QImageReader::supportedImageFormats();
        for (const QByteArray &format : formats)
            set.insert(QString::fromLatin1(format).toLower());
        // Documents rather than pictures.
        for (const char *document : {"pdf", "eps", "epsf", "epsi", "ps"})
            set.remove(QLatin1String(document));
        return set;
    }();
    return suffixes;
}

static const QSet<QString> &videoSuffixes()
{
    static const QSet<QString> suffixes = {
        "3g2", "3gp", "asf", "avi", "flv", "m2ts", "m4v", "mkv", "mov", "mp4",
        "mpeg", "mpg", "mts", "ogv", "webm", "wmv",
    };
    return suffixes;
}

// Reads dimensions from the file header. Unreadable images get an aspect of 0.
static void inspect(MediaItem &item)
{
    QSize size;
    if (item.kind == MediaItem::Video) {
        // Known from the cached thumbnail, if this video was shown before.
        size = QImageReader(Thumbnails::cacheFile(item, 0)).size();
        item.aspect = size.isEmpty() ? 16.0 / 9.0 : qreal(size.width()) / size.height();
        return;
    }

    QImageReader reader(item.path);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true);
    size = reader.size();
    const bool rotated = reader.transformation() & QImageIOHandler::TransformationRotate90;
    if (reader.supportsAnimation())
        item.kind = MediaItem::Animated;
    if (size.isEmpty())
        size = reader.read().size(); // no size in the header, already rotated
    else if (rotated)
        size.transpose();
    item.aspect = size.isEmpty() ? 0 : qreal(size.width()) / size.height();
}

MediaLibrary::MediaLibrary(const QString &folder, QObject *parent)
    : QObject(parent)
    , m_folder(folder)
{
}

MediaLibrary::~MediaLibrary()
{
    ++m_generation;
    m_scan.waitForFinished();
}

void MediaLibrary::refresh()
{
    const int generation = ++m_generation;
    m_scan.waitForFinished();
    setScanning(true);
    // Fill an empty wall progressively, but swap an existing one in a single step.
    const bool stream = m_items.isEmpty();
    m_scan = QtConcurrent::run([this, generation, stream] { scan(generation, stream); });
}

void MediaLibrary::scan(int generation, bool stream)
{
    QList<MediaItem> found;
    QDirIterator it(m_folder, QDir::Files | QDir::Readable,
                    QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (it.hasNext()) {
        if (m_generation != generation)
            return;
        const QFileInfo info = it.nextFileInfo();
        const QString suffix = info.suffix().toLower();
        MediaItem item;
        if (videoSuffixes().contains(suffix))
            item.kind = MediaItem::Video;
        else if (!imageSuffixes().contains(suffix))
            continue;
        item.path = info.absoluteFilePath();
        item.modified = info.lastModified().toMSecsSinceEpoch();
        found.append(item);
    }
    std::sort(found.begin(), found.end(), [](const MediaItem &a, const MediaItem &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.path < b.path;
    });

    const auto hand = [&](const QList<MediaItem> &batch, bool replace) {
        QMetaObject::invokeMethod(this, [this, generation, batch, replace] {
            if (m_generation == generation)
                addBatch(batch, replace);
        }, Qt::QueuedConnection);
    };

    QList<MediaItem> complete;
    qsizetype batchSize = 100;
    for (qsizetype start = 0; start < found.size(); start += batchSize, batchSize = 500) {
        if (m_generation != generation)
            return;
        QList<MediaItem> batch = found.mid(start, batchSize);
        QtConcurrent::blockingMap(batch, inspect);
        batch.removeIf([](const MediaItem &item) { return item.aspect <= 0; });
        if (stream)
            hand(batch, false);
        else
            complete += batch;
    }
    if (!stream)
        hand(complete, true);

    QMetaObject::invokeMethod(this, [this, generation] {
        if (m_generation == generation)
            setScanning(false);
    }, Qt::QueuedConnection);
}

void MediaLibrary::addBatch(const QList<MediaItem> &batch, bool replace)
{
    if (replace) {
        m_items.clear();
        m_indexByPath.clear();
    }
    for (const MediaItem &item : batch) {
        m_indexByPath.insert(item.path, int(m_items.size()));
        m_items.append(item);
    }
    emit countChanged();
    if (replace)
        emit itemsReset();
    else
        emit itemsAppended();
}

void MediaLibrary::setScanning(bool scanning)
{
    if (m_scanning == scanning)
        return;
    m_scanning = scanning;
    emit scanningChanged();
}

void MediaLibrary::setHoldWork(bool hold)
{
    if (m_holdWork == hold)
        return;
    m_holdWork = hold;
    emit holdWorkChanged();
}

QVariantMap MediaLibrary::get(int index) const
{
    if (index < 0 || index >= m_items.size())
        return {};
    const MediaItem &item = m_items[index];
    return {
        {"url", item.url()},
        {"name", item.name()},
        {"aspect", item.aspect},
        {"video", item.kind == MediaItem::Video},
        {"animated", item.kind == MediaItem::Animated},
        {"thumbnail", item.thumbnail(Thumbnails::LargeBox)},
    };
}

void MediaLibrary::setAspect(const QString &path, qreal aspect)
{
    const int index = m_indexByPath.value(path, -1);
    if (index < 0 || qAbs(m_items[index].aspect - aspect) < 0.01)
        return;
    m_items[index].aspect = aspect;
    emit aspectChanged();
}
