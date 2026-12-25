// SPDX-License-Identifier: GPL-2.0-or-later

#include "videothumbnailer.h"
#include "thumbnails.h"

#include <QMediaPlayer>
#include <QTimer>
#include <QVideoSink>

#include <algorithm>

static constexpr int MaxRunning = 2;
static constexpr int TimeoutMs = 10000;

VideoThumbnailer::VideoThumbnailer(MediaLibrary *library)
    : m_library(library)
{
    m_worker.setMaxThreadCount(1);
    m_worker.setThreadPriority(QThread::LowPriority);
    connect(library, &MediaLibrary::holdWorkChanged, this, &VideoThumbnailer::resume);
}

VideoThumbnailer::~VideoThumbnailer()
{
    m_worker.waitForDone();
}

void VideoThumbnailer::resume()
{
    convertNext();
    startNext();
}

void VideoThumbnailer::request(const MediaItem &item, const Client &client)
{
    for (Job &job : m_jobs) {
        if (job.item.path == item.path) {
            job.clients.append(client);
            return;
        }
    }
    m_jobs.append(Job{item, {client}});
    startNext();
}

void VideoThumbnailer::startNext()
{
    if (m_library->holdWork())
        return;
    // Newest first, dropping jobs that nobody waits for any more.
    for (qsizetype i = m_jobs.size() - 1; i >= 0 && m_running < MaxRunning; --i) {
        if (m_jobs[i].running)
            continue;
        const auto &clients = m_jobs[i].clients;
        if (std::all_of(clients.begin(), clients.end(), [](const Client &c) { return c.cancelled(); })) {
            const Job dropped = m_jobs.takeAt(i);
            for (const Client &client : dropped.clients)
                client.done({});
            continue;
        }
        run(m_jobs[i]);
    }
}

void VideoThumbnailer::run(Job &job)
{
    job.running = true;
    ++m_running;

    const MediaItem item = job.item;
    auto *player = new QMediaPlayer(this); // no audio output: silent
    auto *sink = new QVideoSink(player);
    player->setVideoSink(sink);

    // Called once with the frame, or with an invalid one on failure.
    const auto complete = [this, player, item](const QVideoFrame &frame) {
        if (player->property("completed").toBool())
            return;
        player->setProperty("completed", true);
        // Not from inside the player's own signal.
        QMetaObject::invokeMethod(this, [=, this] {
            player->stop();
            player->deleteLater();
            m_grabbed.append({item, frame});
            convertNext();
        }, Qt::QueuedConnection);
    };

    connect(player, &QMediaPlayer::mediaStatusChanged, this, [=](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::LoadedMedia) {
            // The very first frame is often black, so look a little further in.
            const qint64 target = std::min<qint64>(player->duration() / 10, 3000);
            player->setProperty("target", target);
            if (target > 0)
                player->setPosition(target);
            player->play();
        } else if (status == QMediaPlayer::InvalidMedia || status == QMediaPlayer::EndOfMedia) {
            complete({});
        }
    });
    connect(player, &QMediaPlayer::errorOccurred, this, [=] { complete({}); });
    connect(sink, &QVideoSink::videoFrameChanged, this, [=](const QVideoFrame &frame) {
        if (!frame.isValid())
            return;
        // Frames from before the seek may still arrive. Don't wait forever, though.
        const int seen = player->property("seen").toInt() + 1;
        player->setProperty("seen", seen);
        const QVariant target = player->property("target");
        const bool early = !target.isValid() || player->position() < target.toLongLong() - 200;
        if (early && seen < 15)
            return;
        complete(frame);
    });
    QTimer::singleShot(TimeoutMs, player, [=] { complete({}); });

    player->setSource(job.item.url());
}

void VideoThumbnailer::convertNext()
{
    if (m_library->holdWork() || m_grabbed.isEmpty())
        return;
    const Grabbed grabbed = m_grabbed.takeFirst();
    const QImage full = grabbed.frame.isValid() ? grabbed.frame.toImage() : QImage();

    m_worker.start([this, item = grabbed.item, image = full]() mutable {
        if (!image.isNull()) {
            constexpr int box = Thumbnails::LargeBox;
            if (std::max(image.width(), image.height()) > box)
                image = image.scaled(box, box, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            image.convertTo(QImage::Format_RGB32);
            Thumbnails::store(image, Thumbnails::cacheFile(item, 0));
        }
        QMetaObject::invokeMethod(this, [=, this] { finish(item, image); }, Qt::QueuedConnection);
    });
}

void VideoThumbnailer::finish(const MediaItem &item, const QImage &image)
{
    --m_running;
    if (!image.isNull())
        m_library->setAspect(item.path, qreal(image.width()) / image.height());

    const auto it = std::find_if(m_jobs.begin(), m_jobs.end(), [&](const Job &job) { return job.item.path == item.path; });
    const Job job = *it;
    m_jobs.erase(it);
    for (const Client &client : job.clients)
        client.done(image);
    resume();
}
