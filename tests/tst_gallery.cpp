// SPDX-License-Identifier: GPL-2.0-or-later

#include "layouts.h"
#include "medialibrary.h"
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
