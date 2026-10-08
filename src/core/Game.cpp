#include "Game.h"

#include <QStringList>

using namespace Qt::StringLiterals;

namespace ssu {

QString launcherName(Launcher launcher)
{
    switch (launcher) {
    case Launcher::Steam: return u"Steam"_s;
    case Launcher::Heroic: return u"Heroic"_s;
    case Launcher::Bottles: return u"Bottles"_s;
    case Launcher::Faugus: return u"Faugus"_s;
    case Launcher::Lutris: return u"Lutris"_s;
    case Launcher::SteamShortcut: return u"Steam shortcut"_s;
    case Launcher::FolderSearch: return u"Folder search"_s;
    }
    return {};
}

QString platformName(Platform platform)
{
    switch (platform) {
    case Platform::Unknown: return u"Unknown"_s;
    case Platform::Windows: return u"Windows"_s;
    case Platform::PossiblyWindows: return u"Possibly Windows"_s;
    case Platform::Linux: return u"Linux"_s;
    }
    return {};
}

QString installStateName(InstallState state)
{
    switch (state) {
    case InstallState::Installed: return u"Installed"_s;
    case InstallState::UpdatePending: return u"Update pending"_s;
    case InstallState::Busy: return u"Installing or updating"_s;
    }
    return {};
}

QString Game::launcherLabel() const
{
    return alsoIn.isEmpty() ? launcherName(launcher) : u"Shared"_s;
}

QString gameKey(const Game &game)
{
    if (game.storeId.isEmpty())
        return u"folder:"_s + game.folder;
    switch (game.launcher) {
    case Launcher::Steam: return u"steam:"_s + game.storeId;
    case Launcher::Heroic: return u"heroic:%1:%2"_s.arg(game.store.toLower(), game.storeId);
    default: break;
    }
    return u"%1:%2"_s.arg(launcherName(game.launcher).toLower().remove(u' '), game.storeId);
}

QString Game::launchersText() const
{
    QStringList names{launcherName(launcher)};
    for (Launcher l : alsoIn)
        names << launcherName(l);
    return names.join(u", "_s);
}

} // namespace ssu
