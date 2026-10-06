// ssu: Smart Scaler Updater's window (spec 04).

#include "AppSettings.h"
#include "LogModel.h"
#include "MainWindow.h"

#include <QApplication>
#include <QDir>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(u"ssu"_s);
    QApplication::setApplicationDisplayName(u"Smart Scaler Updater"_s);
    QApplication::setApplicationVersion(QStringLiteral(SSU_VERSION));

    // Installed first, so every message from here on reaches the Log tab.
    ssu::LogModel log(ssu::LogModel::defaultPath());
    ssu::installLogHandler(&log);

    const ssu::AppPaths paths{
        .home = QDir::homePath(),
        .settings = ssu::AppSettings::defaultPath(),
        .data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
    };
    ssu::MainWindow window(paths, &log);
    window.show();
    return app.exec();
}
