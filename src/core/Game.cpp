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

QString Game::launcherLabel() const
{
    QString label = launcherName(launcher);
    if (!alsoIn.isEmpty()) {
        QStringList others;
        for (Launcher l : alsoIn)
            others << launcherName(l);
        label += u" (also %1)"_s.arg(others.join(u", "_s));
    }
    return label;
}

} // namespace ssu
