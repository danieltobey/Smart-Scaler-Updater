#pragma once

#include "Game.h"

#include <QHash>
#include <QString>
#include <QStringList>

#include <optional>

namespace ssu {

// Spec 07 U4.1: anti-cheat files in a game folder, found read-only (never run
// or changed). Looks a few folder levels deep for EasyAntiCheat/,
// EasyAntiCheat_EOS*, BattlEye/, BEService*, GameGuard/,
// start_protected_game.exe and *AntiCheat*.exe. Returns the anti-cheats'
// names ("Easy Anti-Cheat", "BattlEye", "GameGuard"; "anti-cheat" when only
// the name says so), sorted, no duplicates; empty for none.
QStringList findAntiCheatFiles(const QString &gameFolder);

// Spec 07 U4.2: AreWeAntiCheatYet's list. SSU ships a trimmed copy
// (data/anticheat.json, a Qt resource); the Download anti-cheat list task
// (phase 2) saves a newer one in SSU's data folder, used instead when it
// loads. Matched by Steam app ID; for games of other stores by exact name,
// ignoring case. Entries without anti-cheats, or with only ignored ones
// (isIgnoredAntiCheat), are left out.
// Spec 07 U4.2 (Daniel, 2026-10-10): anti-cheats that don't count. VAC looks
// for known cheat programs, FairFight works on the server, PunkBuster is
// discontinued: none is known to object to vendor-signed upscaler files.
bool isIgnoredAntiCheat(const QString &name);

class AntiCheatList {
public:
    // The shipped copy.
    static AntiCheatList builtIn();
    // A downloaded copy, in AreWeAntiCheatYet's games.json format or the
    // trimmed one; nothing if it isn't a JSON list of games.
    static std::optional<AntiCheatList> fromJson(const QByteArray &json);
    // The downloaded copy's place in SSU's data folder.
    static QString downloadedPath();
    // The downloaded copy if it loads, else the shipped one.
    static AntiCheatList load(const QString &downloaded = downloadedPath());

    // The game's anti-cheats by the list; empty when it has none or isn't listed.
    QStringList antiCheats(const Game &game) const;
    // The number of games listed with anti-cheats.
    qsizetype size() const { return m_count; }

private:
    QHash<QString, QStringList> m_bySteamId;
    QHash<QString, QStringList> m_byName; // lower-case name of every entry, for games of other stores
    qsizetype m_count = 0;
};

} // namespace ssu
