// SPDX-License-Identifier: GPL-2.0-or-later

#include "layouts.h"
#include "medialibrary.h"
#include "thumbnails.h"
#include "wallmodel.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestGallery : public QObject
{
    Q_OBJECT

    static QList<qreal> aspects(int count)
    {
        const QList<qreal> pattern = {1.5, 0.66, 1.0, 1.78, 0.75, 12.0, 0.1, 1.33};
        QList<qreal> result;
        for (int i = 0; i < count; ++i)
            result.append(pattern[(i * 5 + i / 7) % pattern.size()]);
        return result;
    }

    static void verifyLayout(const Layouts::Result &layout, int count, qreal width)
    {
        QCOMPARE(layout.rects.size(), count);
        for (int i = 0; i < count; ++i) {
            const QRectF &rect = layout.rects[i];
            QVERIFY(rect.width() > 0 && rect.height() > 0);
            QVERIFY(rect.left() >= 0 && rect.right() <= width + 0.01);
            QVERIFY(rect.bottom() <= layout.height);
            for (int j = 0; j < i; ++j)
                QVERIFY(!rect.adjusted(0.01, 0.01, -0.01, -0.01).intersects(layout.rects[j]));
        }
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void layouts_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<qreal>("width");
        for (int count : {0, 1, 2, 7, 200}) {
            for (qreal width : {150.0, 480.0, 1200.0, 3840.0})
                QTest::addRow("%d in %d", count, int(width)) << count << width;
        }
    }

    void layouts()
    {
        QFETCH(int, count);
        QFETCH(qreal, width);
        verifyLayout(Layouts::masonry(aspects(count), width, 260, 6), count, width);
        verifyLayout(Layouts::justified(aspects(count), width, 260, 6), count, width);
    }

    void justifiedRowsFillTheWidth()
    {
        const auto layout = Layouts::justified(aspects(200), 1200, 260, 6);
        const qreal lastRow = layout.rects.last().top();
        for (int i = 0; i + 1 < layout.rects.size(); ++i) {
            const bool endsRow = layout.rects[i + 1].top() > layout.rects[i].top();
            if (endsRow && layout.rects[i].top() < lastRow)
                QVERIFY(qAbs(layout.rects[i].right() - 1194) < 0.01);
        }
    }

    void cacheLimit()
    {
        MediaItem item;
        item.path = "/x";
        const QDir folder = QFileInfo(Thumbnails::cacheFile(item, 400)).dir();
        QDir(folder).removeRecursively();
        QVERIFY(QDir().mkpath(folder.path()));
        const QDateTime now = QDateTime::currentDateTime();
        for (int i = 0; i < 20; ++i) {
            QFile file(folder.filePath(QString::number(i)));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QByteArray(1000, 'x'));
            QVERIFY(file.flush());
            QVERIFY(file.setFileTime(now.addDays(-i), QFileDevice::FileModificationTime));
        }
        Thumbnails::pruneCache(20000);
        QCOMPARE(folder.entryList(QDir::Files).size(), 20);
        Thumbnails::pruneCache(10000);
        QCOMPARE(folder.entryList(QDir::Files).size(), 9);
        for (int i = 0; i < 9; ++i)
            QVERIFY(folder.exists(QString::number(i)));
        QDir(folder).removeRecursively();
    }

    void hiddenFiles()
    {
        QTemporaryDir dir;
        // The shown folder may be a hidden one itself.
        const QString root = dir.filePath(".root");
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::blue);
        for (const char *name : {"a.png", ".b.png", ".secret/c.png", ".secret/deep/d.png", "sub/.e.png",
                                 "._a.png", ".Trash-1000/files/x.png", ".thumbnails/x.png", ".cache/x.png"}) {
            const QString path = root + "/" + name;
            QVERIFY(QDir().mkpath(QFileInfo(path).path()));
            QVERIFY(image.save(path));
        }

        MediaLibrary library(root);
        library.refresh();
        QTRY_VERIFY(!library.isScanning());
        QCOMPARE(library.count(), 1);

        library.setShowHidden(true);
        QTRY_COMPARE(library.count(), 5);
        QCOMPARE(library.newCount(), 0); // they were there before
        QTRY_VERIFY(!library.isScanning());

        library.setShowHidden(false);
        QTRY_COMPARE(library.count(), 1);

        // Changing it during a scan counts as well.
        library.setShowHidden(true);
        library.setShowHidden(false);
        library.setShowHidden(true);
        QTRY_COMPARE(library.count(), 5);
        QTRY_VERIFY(!library.isScanning());
        QCOMPARE(library.count(), 5);
        QCOMPARE(library.newCount(), 0);

        // Set before the first scan, as at startup.
        MediaLibrary second(root);
        second.setShowHidden(true);
        QVERIFY(!second.isScanning());
        second.refresh();
        QTRY_COMPARE(second.count(), 5);

        // A new file in a hidden folder is news.
        QTRY_VERIFY(!library.isScanning());
        QTest::qWait(4500);
        QVERIFY(image.save(root + "/.secret/new.png"));
        QTRY_COMPARE_WITH_TIMEOUT(library.newCount(), 1, 10000);
    }

    void libraryAndWall()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("sub/folder"));
        const int count = 600;
        for (int i = 0; i < count; ++i) {
            QImage image(30 + i % 50, 20 + i % 37, QImage::Format_RGB32);
            image.fill(Qt::darkCyan);
            QVERIFY(image.save(dir.filePath(QString(i % 2 ? "%1.png" : "sub/folder/%1 #50%?.png").arg(i))));
        }
        for (const char *name : {"notes.txt", "broken.jpg"}) {
            QFile file(dir.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("not a picture");
        }

        MediaLibrary library(dir.path());
        WallModel wall;
        QAbstractItemModelTester tester(&wall, QAbstractItemModelTester::FailureReportingMode::QtTest);
        wall.setLibrary(&library);
        wall.setWidth(800);
        wall.setViewportHeight(600);
        connect(&wall, &WallModel::scrollRequested, &wall, &WallModel::setViewportY);

        library.refresh();
        QTRY_VERIFY(!library.isScanning());
        QCOMPARE(library.count(), count);
        QTRY_VERIFY(wall.tileRect(count - 1).isValid());

        for (WallModel::Mode mode : {WallModel::Justified, WallModel::Masonry}) {
            wall.setMode(mode);
            QTest::qWait(20);
            for (qreal y = 0; y < wall.contentHeight(); y += 333) {
                wall.setViewportY(y);
                verifyVisible(wall, count, y);
            }
            for (qreal y = wall.contentHeight(); y > 0; y -= 1777) {
                wall.setViewportY(y);
                verifyVisible(wall, count, y);
            }
        }

        // The top tile stays in view when the window is resized.
        wall.setViewportY(1500);
        int top = -1;
        for (int i = 0; i < count && top < 0; ++i) {
            if (wall.tileRect(i).bottom() > 1500)
                top = i;
        }
        wall.setWidth(500);
        QTest::qWait(20);
        const qreal y = wall.property("viewportY").toReal();
        QVERIFY(wall.tileRect(top).bottom() > y - 300 && wall.tileRect(top).top() < y + 600);

        // Refreshing picks up deletions.
        QVERIFY(QFile::remove(library.items().first().path));
        library.refresh();
        QTRY_COMPARE(library.count(), count - 1);

        // New files are found without a refresh, but wait until they are wanted.
        QTRY_VERIFY(!library.isScanning());
        QTest::qWait(4500); // the test files stop counting as just written
        wall.setViewportY(1500);
        QMap<QString, QRectF> before;
        for (int i = 0; i < library.count(); ++i)
            before[library.items()[i].path] = wall.tileRect(i);
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(QDir(dir.path()).mkpath("later"));
        QVERIFY(image.save(dir.filePath("later/a.png")));
        QVERIFY(image.save(dir.filePath("b.png")));
        QTRY_COMPARE_WITH_TIMEOUT(library.pendingCount(), 2, 10000);
        QCOMPARE(library.count(), count - 1);
        QCOMPARE(wall.property("viewportY").toReal(), 1500);
        for (int i = 0; i < library.count(); ++i)
            QCOMPARE(wall.tileRect(i), before[library.items()[i].path]);

        library.setAcceptUpdates(true);
        QCOMPARE(library.count(), count + 1);
        QCOMPARE(library.pendingCount(), 0);
        QVERIFY(library.items()[0].path.endsWith("a.png") || library.items()[0].path.endsWith("b.png"));

        // Both are new and next to each other, so they are seen together.
        QCOMPARE(library.newCount(), 2);
        QCOMPARE(library.firstNew(), 0);
        QCOMPARE(library.markSeen(5), QList<int>());
        QCOMPARE(library.markSeen(1), QList<int>({0, 1}));
        QCOMPARE(library.newCount(), 0);

        // A file with an old date ends up at the bottom.
        QVERIFY(image.save(dir.filePath("later/old.tmp"), "PNG"));
        {
            QFile old(dir.filePath("later/old.tmp"));
            QVERIFY(old.open(QIODevice::ReadWrite));
            QVERIFY(old.setFileTime(QDateTime(QDate(2001, 1, 1), QTime()), QFileDevice::FileModificationTime));
        }
        QVERIFY(QFile::rename(dir.filePath("later/old.tmp"), dir.filePath("later/old.png")));
        QTRY_COMPARE_WITH_TIMEOUT(library.newCount(), 1, 10000);
        QCOMPARE(library.firstNew(), library.count() - 1);
        library.dismissNews();
        QCOMPARE(library.newCount(), 0);
        QVERIFY(QFile::remove(dir.filePath("later/old.png")));
        QTRY_COMPARE_WITH_TIMEOUT(library.count(), count + 1, 10000);

        // In a folder that didn't exist at the start.
        QVERIFY(image.save(dir.filePath("later/c.png")));
        QTRY_COMPARE_WITH_TIMEOUT(library.count(), count + 2, 10000);
    }

private:
    static void verifyVisible(const WallModel &wall, int count, qreal y)
    {
        QSet<int> rows;
        for (int row = 0; row < wall.rowCount(); ++row)
            rows.insert(wall.index(row).data(WallModel::MediaIndex).toInt());
        QCOMPARE(rows.size(), wall.rowCount());
        for (int i = 0; i < count; ++i) {
            const QRectF rect = wall.tileRect(i);
            if (rect.bottom() >= y && rect.top() <= y + 600)
                QVERIFY(rows.contains(i));
        }
        // Three screens' worth of tiles, not the whole library.
        QVERIFY(wall.rowCount() < 100);
    }
};

QTEST_GUILESS_MAIN(TestGallery)
#include "tst_gallery.moc"
