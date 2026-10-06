#pragma once

#include "Game.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace ssu {

// Reads one launcher's own records of installed games (spec 02 G2). One class
// per launcher, so adding a launcher touches nothing else. Readers never write
// (item 5); a record they can't read is skipped with a warning (item 6), and a
// launcher that isn't installed gives no games and no warning (item 4).
class LauncherReader {
public:
    explicit LauncherReader(QString home) : m_home(std::move(home)) {}
    virtual ~LauncherReader() = default;

    virtual Launcher launcher() const = 0;
    virtual QList<Game> read() = 0;
    // Files and folders whose changes mean this launcher's games changed
    // (item 11). Valid after read().
    virtual QStringList watchPaths() const = 0;

protected:
    // A path under the user's home folder.
    QString home(QStringView relative) const;
    // The existing folders among the candidates, each once (by canonical path).
    static QStringList existingFolders(const QStringList &candidates);

    QString m_home;
};

// Paths where Steam may live (native and Flatpak), canonical and existing.
QStringList steamRoots(const QString &home);

} // namespace ssu
