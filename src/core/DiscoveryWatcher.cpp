#include "DiscoveryWatcher.h"

#include <QDirIterator>
#include <QFileInfo>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {
constexpr auto LauncherKey = u"launcher:";
}

DiscoveryWatcher::DiscoveryWatcher(QObject *parent) : QObject(parent)
{
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &DiscoveryWatcher::onChanged);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &DiscoveryWatcher::onChanged);
}

void DiscoveryWatcher::clear()
{
    const QStringList all = m_watcher.files() + m_watcher.directories();
    if (!all.isEmpty())
        m_watcher.removePaths(all);
    m_launcherOf.clear();
    m_places.clear();
}

void DiscoveryWatcher::watchLaunchers(const QHash<Launcher, QStringList> &paths)
{
    QStringList old = m_launcherOf.keys();
    if (!old.isEmpty())
        m_watcher.removePaths(old);
    m_launcherOf.clear();
    QStringList add;
    for (auto it = paths.cbegin(); it != paths.cend(); ++it) {
        for (const QString &p : it.value()) {
            if (QFileInfo::exists(p) && !m_launcherOf.contains(p)) {
                m_launcherOf.insert(p, it.key());
                add << p;
            }
        }
    }
    if (!add.isEmpty())
        m_watcher.addPaths(add);
}

void DiscoveryWatcher::watchSearchPlaces(const QStringList &places)
{
    QStringList old;
    for (const QString &d : m_watcher.directories()) {
        if (!m_launcherOf.contains(d))
            old << d;
    }
    if (!old.isEmpty())
        m_watcher.removePaths(old);
    m_places = places;
    for (const QString &p : places)
        addTree(p);
}

void DiscoveryWatcher::addTree(const QString &folder)
{
    QStringList dirs{folder};
    for (QDirIterator it(folder, QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
        dirs << it.next();
    m_watcher.addPaths(dirs);
}

QStringList DiscoveryWatcher::watchedPaths() const
{
    return m_watcher.files() + m_watcher.directories();
}

void DiscoveryWatcher::onChanged(const QString &path)
{
    if (const auto it = m_launcherOf.constFind(path); it != m_launcherOf.cend()) {
        schedule(LauncherKey + QString::number(int(*it)));
        return;
    }
    for (const QString &place : std::as_const(m_places)) {
        if (path == place || path.startsWith(place + u'/')) {
            // New sub-folders need watching too.
            if (QFileInfo(path).isDir())
                addTree(path);
            schedule(path);
            return;
        }
    }
}

void DiscoveryWatcher::schedule(const QString &key)
{
    QTimer *&timer = m_pending[key];
    if (!timer) {
        timer = new QTimer(this);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, key] {
            m_pending.take(key)->deleteLater();
            if (key.startsWith(LauncherKey))
                Q_EMIT launcherChanged(Launcher(QStringView(key).sliced(QStringView(LauncherKey).size()).toInt()));
            else
                Q_EMIT searchedFolderChanged(key);
        });
    }
    timer->start(m_delayMs);
}

} // namespace ssu
