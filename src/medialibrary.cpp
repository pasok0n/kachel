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
#include <utility>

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
    // Files tend to arrive in groups, so wait for a quiet moment.
    m_rescanTimer.setSingleShot(true);
    m_rescanTimer.setInterval(1000);
    connect(&m_rescanTimer, &QTimer::timeout, this, &MediaLibrary::startScan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (!m_rescanTimer.isActive())
            m_rescanTimer.start();
    });
}

MediaLibrary::~MediaLibrary()
{
    ++m_generation;
    m_scan.waitForFinished();
}

void MediaLibrary::refresh()
{
    m_applyNext = true;
    startScan();
}

void MediaLibrary::setShowHidden(bool show)
{
    if (m_showHidden == show)
        return;
    m_showHidden = show;
    emit showHiddenChanged();
    // Before the first scan there is nothing to update.
    if (m_generation == 0)
        return;
    m_revealing = show;
    refresh();
}

// Only looks below the folder, which may be a hidden one itself.
bool MediaLibrary::isHidden(const QString &path) const
{
    return path.indexOf(QLatin1String("/."), m_folder == QLatin1String("/") ? 0 : m_folder.size()) >= 0;
}

// Hidden places with deleted files or small copies of other pictures.
bool MediaLibrary::isJunk(const QString &path) const
{
    static const QSet<QString> folders = {".cache", ".Trash", ".Trashes", ".thumbnails", ".sh_thumbnails"};
    const auto parts = QStringView(path).mid(m_folder.size()).split(u'/', Qt::SkipEmptyParts);
    return std::any_of(parts.begin(), parts.end(), [](QStringView part) {
        // "._name" holds what macOS knows about "name", not a picture.
        return part.startsWith(u'.') && (part.startsWith(u"._") || part.startsWith(u".Trash-")
                                         || folders.contains(part.toString()));
    });
}

void MediaLibrary::startScan()
{
    if (m_scanning) {
        m_scanAgain = true;
        return;
    }
    m_scanAgain = false;
    setScanning(true);
    const int generation = ++m_generation;
    // Fill an empty wall progressively, but update an existing one in a single step.
    const bool stream = m_items.isEmpty();
    m_scan = QtConcurrent::run([this, generation, stream, hidden = m_showHidden, known = m_items] {
        scan(generation, stream, hidden, known);
    });
}

void MediaLibrary::scan(int generation, bool stream, bool hidden, const QList<MediaItem> &known)
{
    QHash<QString, MediaItem> knownByPath;
    for (const MediaItem &item : known)
        knownByPath.insert(item.path, item);

    const auto post = [&](auto function) {
        QMetaObject::invokeMethod(this, [this, generation, function] {
            if (m_generation == generation)
                function();
        }, Qt::QueuedConnection);
    };

    QList<MediaItem> found;
    QStringList folders = {m_folder};
    // Copying takes a while, so look again if a file was written just now.
    const qint64 recently = QDateTime::currentMSecsSinceEpoch() - 3000;
    bool unsettled = false;
    QDir::Filters filters = QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable;
    filters.setFlag(QDir::Hidden, hidden);
    QDirIterator it(m_folder, filters,
                    QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (it.hasNext()) {
        if (m_generation != generation)
            return;
        const QFileInfo info = it.nextFileInfo();
        if (hidden && isJunk(info.absoluteFilePath()))
            continue;
        if (info.isDir()) {
            folders.append(info.absoluteFilePath());
            continue;
        }
        const QString suffix = info.suffix().toLower();
        MediaItem item;
        if (videoSuffixes().contains(suffix))
            item.kind = MediaItem::Video;
        else if (!imageSuffixes().contains(suffix))
            continue;
        item.path = info.absoluteFilePath();
        item.modified = info.lastModified().toMSecsSinceEpoch();
        unsettled |= item.modified > recently;
        found.append(item);
    }
    std::sort(found.begin(), found.end(), [](const MediaItem &a, const MediaItem &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.path < b.path;
    });
    post([this, folders] { watch(folders); });

    const auto inspectNew = [&](MediaItem &item) {
        const auto known = knownByPath.constFind(item.path);
        if (known != knownByPath.constEnd() && known->modified == item.modified)
            item = *known;
        else
            inspect(item);
    };
    QList<MediaItem> complete;
    qsizetype batchSize = 100;
    for (qsizetype start = 0; start < found.size(); start += batchSize, batchSize = 500) {
        if (m_generation != generation)
            return;
        QList<MediaItem> batch = found.mid(start, batchSize);
        QtConcurrent::blockingMap(batch, inspectNew);
        batch.removeIf([](const MediaItem &item) { return item.aspect <= 0; });
        if (stream)
            post([this, batch] { addBatch(batch); });
        else
            complete += batch;
    }
    if (!stream)
        post([this, complete] { offerUpdate(complete); });
    post([this, unsettled] { finishScan(unsettled); });
}

void MediaLibrary::watch(const QStringList &folders)
{
    const QStringList watched = m_watcher.directories();
    const QSet<QString> known(watched.begin(), watched.end());
    QStringList added;
    for (const QString &folder : folders) {
        if (!known.contains(folder))
            added.append(folder);
    }
    if (added.isEmpty())
        return;
    const QStringList failed = m_watcher.addPaths(added);
    // Something may have changed before the watching started.
    if (failed.size() < added.size())
        m_rescanTimer.start();
}

void MediaLibrary::finishScan(bool unsettled)
{
    setScanning(false);
    if (m_scanAgain) {
        startScan();
        return;
    }
    m_applyNext = false;
    m_revealing = false;
    if (unsettled)
        m_rescanTimer.start();
}

void MediaLibrary::addBatch(const QList<MediaItem> &batch)
{
    for (const MediaItem &item : batch) {
        m_indexByPath.insert(item.path, int(m_items.size()));
        m_items.append(item);
    }
    emit countChanged();
    emit itemsAppended();
}

void MediaLibrary::offerUpdate(const QList<MediaItem> &items)
{
    const bool same = std::equal(items.begin(), items.end(), m_items.begin(), m_items.end(),
        [](const MediaItem &a, const MediaItem &b) { return a.path == b.path && a.modified == b.modified; });
    m_hasUpdate = !same;
    m_update = same ? QList<MediaItem>() : items;
    m_pending.clear();
    for (const MediaItem &item : std::as_const(m_update)) {
        // Files that were merely hidden until now are not news.
        const bool revealed = m_revealing && isHidden(item.path);
        if (!revealed && !m_indexByPath.contains(item.path) && !m_dismissed.contains(item.path))
            m_pending.insert(item.path);
    }
    updateNews();
    if (m_acceptUpdates || m_applyNext)
        applyUpdate();
}

void MediaLibrary::applyUpdate()
{
    if (!m_hasUpdate)
        return;
    m_hasUpdate = false;
    const QList<MediaItem> previous = std::exchange(m_items, std::exchange(m_update, {}));
    const QHash<QString, int> previousIndexes = std::exchange(m_indexByPath, {});

    QList<int> newIndexes(previous.size(), -1);
    for (int i = 0; i < m_items.size(); ++i) {
        MediaItem &item = m_items[i];
        m_indexByPath.insert(item.path, i);
        const int old = previousIndexes.value(item.path, -1);
        if (old < 0)
            continue;
        newIndexes[old] = i;
        // A video's real shape may have become known in the meantime.
        if (previous[old].modified == item.modified)
            item.aspect = previous[old].aspect;
    }
    m_unseen.removeIf([this](const QString &path) { return !m_indexByPath.contains(path); });
    m_unseen.unite(std::exchange(m_pending, {}));
    m_dismissed.clear();
    emit countChanged();
    emit itemsReplaced(newIndexes);
    updateNews();
    emit updateApplied();
}

QList<int> MediaLibrary::markSeen(int index)
{
    const auto isNew = [this](int i) { return i >= 0 && i < m_items.size() && m_unseen.contains(m_items[i].path); };
    if (!isNew(index))
        return {};
    int first = index;
    while (isNew(first - 1))
        --first;
    QList<int> seen;
    for (int i = first; isNew(i); ++i)
        seen.append(i);
    for (int i : std::as_const(seen))
        m_unseen.remove(m_items[i].path);
    updateNews();
    return seen;
}

void MediaLibrary::dismissNews()
{
    m_unseen.clear();
    m_dismissed.unite(std::exchange(m_pending, {}));
    updateNews();
}

void MediaLibrary::setAcceptUpdates(bool accept)
{
    if (m_acceptUpdates == accept)
        return;
    m_acceptUpdates = accept;
    emit acceptUpdatesChanged();
    if (accept)
        applyUpdate();
}

void MediaLibrary::updateNews()
{
    const auto firstOf = [](const QList<MediaItem> &items, const QSet<QString> &paths) {
        if (paths.isEmpty())
            return -1;
        const auto it = std::find_if(items.begin(), items.end(), [&](const MediaItem &i) { return paths.contains(i.path); });
        return it == items.end() ? -1 : int(it - items.begin());
    };
    const int pending = firstOf(m_update, m_pending);
    const int unseen = firstOf(m_items, m_unseen);
    m_firstNew = pending < 0 ? unseen : unseen < 0 ? pending : std::min(pending, unseen);
    emit newsChanged();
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
