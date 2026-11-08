#pragma once

#include "Version.h"

#include <QHash>
#include <QMutex>
#include <QSet>
#include <QString>
#include <QStringList>
#include <optional>

namespace ssu {

// What a game's version selector is set to (spec 06 V2, V3).
struct VersionChoice {
    enum Kind {
        Latest,   // the default: follows the newest version
        Original, // the game's own file
        Specific, // locked to `version`
    };
    Kind kind = Latest;
    Version version; // for Specific

    static VersionChoice latest() { return {}; }
    static VersionChoice original() { return {Original, {}}; }
    static VersionChoice specific(const Version &v) { return {Specific, v}; }
    // Any choice but Latest locks the selector (V3).
    bool isLocked() const { return kind != Latest; }
    bool operator==(const VersionChoice &other) const
    {
        return kind == other.kind && (kind != Specific || version == other.version);
    }
};

// The user's reference rating of a version for a game (spec 06 V5). Never
// changes what SSU does (Q10).
enum class Rating {
    None,
    Up,
    Down,
};

// Per game and selector: the version choice, whether it still waits to be
// applied (V3), and per version a note and rating (V4, V5). Kept in one JSON
// file in SSU's data folder, written atomically (V12). Defaults (Latest, no
// note, no rating, not waiting) aren't stored. Thread-safe; every change is
// saved at once.
class GameChoices {
public:
    explicit GameChoices(QString path = {});

    // Default location: SSU's data folder.
    static QString defaultPath();
    QString path() const { return m_path; }

    bool load();
    bool save() const;

    VersionChoice choice(const QString &gameKey, const QString &selector) const;
    void setChoice(const QString &gameKey, const QString &selector, const VersionChoice &choice);

    // The choice is saved but not applied yet: the game was busy (V3).
    bool isWaiting(const QString &gameKey, const QString &selector) const;
    void setWaiting(const QString &gameKey, const QString &selector, bool waiting);
    // Every (game key, selector) still waiting.
    QList<std::pair<QString, QString>> waiting() const;

    QString note(const QString &gameKey, const QString &selector, const Version &version) const;
    void setNote(const QString &gameKey, const QString &selector, const Version &version, const QString &note);
    Rating rating(const QString &gameKey, const QString &selector, const Version &version) const;
    void setRating(const QString &gameKey, const QString &selector, const Version &version, Rating rating);
    // Versions of this game's selector that have a note or a rating (the
    // selector list's markers, V2).
    QSet<Version> annotatedVersions(const QString &gameKey, const QString &selector) const;

    // Spec 07 U4: the anti-cheat SSU last saw for the game (sorted names,
    // empty for none), to tell when it is first found.
    QStringList knownAntiCheats(const QString &gameKey) const;
    void setKnownAntiCheats(const QString &gameKey, const QStringList &antiCheats);
    // Spec 07 U10: skip reasons already logged for the game, so each is
    // logged once ("anti-cheat", "no NVIDIA"); cleared when the skip ends.
    QStringList loggedSkips(const QString &gameKey) const;
    void setLoggedSkips(const QString &gameKey, const QStringList &reasons);
    // Spec 06 V8a: the game's launcher (or a file check) put back the files
    // SSU had changed, so the game was left on Original.
    bool filesPutBack(const QString &gameKey) const;
    void setFilesPutBack(const QString &gameKey, bool putBack);

    // Games with any stored data.
    QStringList gameKeys() const;
    // Versions some game is locked to for this selector: kept by the library
    // store's pruning (V10).
    QSet<Version> lockedVersions(const QString &selector) const;
    // Forgets everything about a game (V9: it was uninstalled).
    void removeGame(const QString &gameKey);
    // Moves a game's data to another key (spec 04 W10: a key saved with a
    // document-portal path). Does nothing if `to` already has data.
    void renameGame(const QString &from, const QString &to);

private:
    struct VersionData {
        QString note;
        Rating rating = Rating::None;
    };
    struct SelectorData {
        VersionChoice choice;
        bool waiting = false;
        QHash<Version, VersionData> versions;
        bool isEmpty() const { return !choice.isLocked() && !waiting && versions.isEmpty(); }
    };
    using GameData = QHash<QString, SelectorData>; // selector -> data
    // Per game, not per selector (spec 07 U4, U10).
    struct GameFlags {
        QStringList knownAntiCheats;
        QStringList loggedSkips;
        bool filesPutBack = false;
        bool isEmpty() const { return knownAntiCheats.isEmpty() && loggedSkips.isEmpty() && !filesPutBack; }
    };

    // Saves after a change; drops entries back at their defaults.
    void changedLocked(const QString &gameKey, const QString &selector);
    void flagsChangedLocked(const QString &gameKey);
    bool saveLocked() const;

    QString m_path;
    mutable QMutex m_mutex;
    QHash<QString, GameData> m_games;
    QHash<QString, GameFlags> m_flags;
};

} // namespace ssu
