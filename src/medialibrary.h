// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QFileSystemWatcher>
#include <QFuture>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>

struct MediaItem {
    enum Kind { Image, Animated, Video };

    QString path;
    Kind kind = Image;
    qint64 modified = 0; // ms since epoch
    qreal aspect = 1;    // width / height, as displayed

    QString name() const;
    QUrl url() const;
    // image:// address understood by ThumbnailProvider.
    QString thumbnail(int box) const;
};

// Finds the media below one folder, newest first. Works in the background and
// hands items over in batches so the first screen appears right away.
//
// Afterwards it watches the folders. Changes found that way wait as an update
// until acceptUpdates is set, because adding pictures moves all others around.
class MediaLibrary : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in main.cpp")
    Q_PROPERTY(QString folder READ folder CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Set while the user scrolls: work that would make it stutter has to wait.
    Q_PROPERTY(bool holdWork READ holdWork WRITE setHoldWork NOTIFY holdWorkChanged)
    Q_PROPERTY(bool acceptUpdates READ acceptUpdates WRITE setAcceptUpdates NOTIFY acceptUpdatesChanged)
    // Whether files and folders starting with a dot are included.
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    // New items the user hasn't seen: those in the waiting update, and those
    // already in the wall that haven't been in view.
    Q_PROPERTY(int newCount READ newCount NOTIFY newsChanged)
    // Where the first of them is, or will be.
    Q_PROPERTY(int firstNew READ firstNew NOTIFY newsChanged)
    Q_PROPERTY(bool scanning READ isScanning NOTIFY scanningChanged)

public:
    explicit MediaLibrary(const QString &folder, QObject *parent = nullptr);
    ~MediaLibrary() override;

    QString folder() const { return m_folder; }
    int count() const { return int(m_items.size()); }
    bool holdWork() const { return m_holdWork; }
    void setHoldWork(bool hold);
    bool isScanning() const { return m_scanning; }
    const QList<MediaItem> &items() const { return m_items; }

    bool acceptUpdates() const { return m_acceptUpdates; }
    void setAcceptUpdates(bool accept);
    bool showHidden() const { return m_showHidden; }
    void setShowHidden(bool show);
    int pendingCount() const { return int(m_pending.size()); }
    int newCount() const { return int(m_pending.size() + m_unseen.size()); }
    int firstNew() const { return m_firstNew; }

    // Looks for changes and shows them without waiting for acceptUpdates.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void applyUpdate();
    // Marks a new item as seen, together with the new ones directly before and
    // after it. Returns the indexes of all of them.
    Q_INVOKABLE QList<int> markSeen(int index);
    Q_INVOKABLE void dismissNews();
    Q_INVOKABLE QVariantMap get(int index) const;

    // Video dimensions are only known once a frame has been decoded.
    void setAspect(const QString &path, qreal aspect);

signals:
    void countChanged();
    void scanningChanged();
    void holdWorkChanged();
    void itemsAppended();
    // Has the new index of every previous item, or -1 if it is gone.
    void itemsReplaced(const QList<int> &newIndexes);
    void acceptUpdatesChanged();
    void showHiddenChanged();
    void newsChanged();
    // After everybody has handled itemsReplaced().
    void updateApplied();
    void aspectChanged();

private:
    void startScan();
    void scan(int generation, bool stream, bool hidden, const QList<MediaItem> &known);
    void addBatch(const QList<MediaItem> &batch);
    void offerUpdate(const QList<MediaItem> &items);
    void finishScan(bool unsettled);
    void watch(const QStringList &folders);
    void updateNews();
    void setScanning(bool scanning);
    bool isHidden(const QString &path) const;
    bool isJunk(const QString &path) const;

    const QString m_folder;
    QList<MediaItem> m_items;
    QHash<QString, int> m_indexByPath;
    QFuture<void> m_scan;
    std::atomic_int m_generation = 0;
    QFileSystemWatcher m_watcher;
    QTimer m_rescanTimer;
    QList<MediaItem> m_update;
    bool m_hasUpdate = false;
    QSet<QString> m_pending;   // new in m_update
    QSet<QString> m_unseen;    // new in m_items
    QSet<QString> m_dismissed; // in m_update, but not worth a message any more
    int m_firstNew = -1;
    bool m_acceptUpdates = false;
    bool m_applyNext = false;  // refresh() was called
    bool m_showHidden = false;
    bool m_revealing = false;  // showHidden was just turned on
    bool m_scanAgain = false;  // something changed during the scan
    bool m_scanning = false;
    bool m_holdWork = false;
};
