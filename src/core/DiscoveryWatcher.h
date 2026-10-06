#pragma once

#include "Game.h"

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>

namespace ssu {

// Watches launcher records and, optionally, searched folders, with the file
// watcher, not polling (spec 02 items 11 and 14). Bursts of changes are
// combined: one signal per launcher or folder after a quiet moment.
class DiscoveryWatcher : public QObject {
    Q_OBJECT
public:
    explicit DiscoveryWatcher(QObject *parent = nullptr);

    void setDelay(int ms) { m_delayMs = ms; }
    // Replaces the watched launcher records. Call again after each re-scan:
    // files replaced by renaming drop out of the watch.
    void watchLaunchers(const QHash<Launcher, QStringList> &paths);
    // Watches every folder under each search place (empty list: none).
    void watchSearchPlaces(const QStringList &places);
    void clear();

    QStringList watchedPaths() const;

Q_SIGNALS:
    void launcherChanged(ssu::Launcher launcher);
    // A folder inside a search place changed; pass to Discovery::researchFolder.
    void searchedFolderChanged(const QString &folder);

private:
    void onChanged(const QString &path);
    void schedule(const QString &key);
    void addTree(const QString &folder);

    QFileSystemWatcher m_watcher;
    QHash<QString, Launcher> m_launcherOf; // watched path -> launcher
    QStringList m_places;
    QHash<QString, QTimer *> m_pending;   // "launcher:<n>" or a folder path
    int m_delayMs = 1000;
};

} // namespace ssu
