// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "medialibrary.h"

#include <QImage>
#include <QObject>
#include <QThreadPool>
#include <QVideoFrame>

#include <functional>

// Grabs a still frame from videos, a few at a time, without ever making a sound.
// Players and frame conversion are tied to the GUI thread, so all of that waits
// while the library holds work. Only scaling and saving happen in a worker.
class VideoThumbnailer : public QObject
{
    Q_OBJECT

public:
    struct Client {
        std::function<bool()> cancelled;
        std::function<void(const QImage &)> done;
    };

    explicit VideoThumbnailer(MediaLibrary *library);
    ~VideoThumbnailer() override;

    void request(const MediaItem &item, const Client &client);

private:
    struct Job {
        MediaItem item;
        QList<Client> clients;
        bool running = false;
    };
    struct Grabbed {
        MediaItem item;
        QVideoFrame frame; // invalid if the video couldn't be read
    };

    void resume();
    void startNext();
    void run(Job &job);
    void convertNext();
    void finish(const MediaItem &item, const QImage &image);

    MediaLibrary *m_library;
    QList<Job> m_jobs;
    QList<Grabbed> m_grabbed;
    QThreadPool m_worker;
    int m_running = 0;
};
