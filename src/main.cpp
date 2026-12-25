// SPDX-License-Identifier: GPL-2.0-or-later

#include "medialibrary.h"
#include "thumbnails.h"
#include "videothumbnailer.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QImageReader>
#include <QQmlApplicationEngine>
#include <QStandardPaths>

static QString defaultFolder()
{
    // ~/Pictures, or the localized equivalent (~/Bilder, ~/Images, ...).
    const QString pictures = QDir::homePath() + "/Pictures";
    if (QDir(pictures).exists())
        return pictures;
    return QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
}

int main(int argc, char *argv[])
{
    // QApplication rather than QGuiApplication: Plasma only applies its own
    // widget style to Qt Quick Controls when this is a full application.
    QApplication app(argc, argv);
    app.setOrganizationName("kachel");
    app.setApplicationName("kachel");
    app.setApplicationDisplayName("Kachel");
    app.setApplicationVersion(APP_VERSION);
    app.setDesktopFileName("kachel");
    app.setWindowIcon(QIcon::fromTheme("kachel", QIcon(":/kachel.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription("Shows the images and videos below a folder as a wall.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("folder", "Folder to show. Defaults to ~/Pictures.", "[folder]");
    parser.process(app);

    const QStringList arguments = parser.positionalArguments();
    const QString folder = QDir(arguments.isEmpty() ? defaultFolder() : arguments.first()).absolutePath();

    // The default of 256 MB rejects very large photos.
    QImageReader::setAllocationLimit(1024);

    MediaLibrary library(folder);
    VideoThumbnailer videos(&library);

    QQmlApplicationEngine engine;
    engine.addImageProvider("thumb", new ThumbnailProvider(&videos));
    engine.setInitialProperties({{"library", QVariant::fromValue(&library)}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Gallery", "Main");

    library.refresh();
    return app.exec();
}
