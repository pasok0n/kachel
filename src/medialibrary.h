// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QFuture>
#include <QHash>
#include <QList>
#include <QObject>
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
class MediaLibrary : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in main.cpp")
    Q_PROPERTY(QString folder READ folder CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Set while the user scrolls: work that would make it stutter has to wait.
    Q_PROPERTY(bool holdWork READ holdWork WRITE setHoldWork NOTIFY holdWorkChanged)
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

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap get(int index) const;

    // Video dimensions are only known once a frame has been decoded.
    void setAspect(const QString &path, qreal aspect);

signals:
    void countChanged();
    void scanningChanged();
    void holdWorkChanged();
    void itemsAppended();
    void itemsReset();
    void aspectChanged();

private:
    void scan(int generation, bool stream);
    void addBatch(const QList<MediaItem> &batch, bool replace);
    void setScanning(bool scanning);

    const QString m_folder;
    QList<MediaItem> m_items;
    QHash<QString, int> m_indexByPath;
    QFuture<void> m_scan;
    std::atomic_int m_generation = 0;
    bool m_scanning = false;
    bool m_holdWork = false;
};
