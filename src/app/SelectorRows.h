#pragma once

#include "GameChoices.h"
#include "Version.h"

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

namespace ssu {

// One entry of a game panel version selector (spec 06 V2), top to bottom:
// Latest, the vendor releases newest first down to the game's launch version,
// then Original. A release that is also the game's original is one entry with
// both marks (kind Release, original true).
struct SelectorEntry {
    enum Kind {
        Latest,
        Release,
        Original,
    };
    Kind kind = Latest;
    // Latest: the version it currently means. Release: the release's version.
    // Original: the game's own version, empty when unknown or the game had no file.
    std::optional<Version> version;
    QDate date;              // Release: the release date, shown as "310.9.1 (Sep 8)"
    bool downloaded = false; // in the library store (V2 mark)
    bool original = false;   // the game's own file (V2 mark); always true for kind Original
    // For the entry's version (V4, V5); also shown as the entry's note and thumb markers.
    QString note;
    Rating rating = Rating::None;

    // What picking this entry sets (V3). A release that is also the original
    // picks Original: the exact bytes the game shipped, no download.
    VersionChoice choice() const
    {
        if (kind == Latest)
            return VersionChoice::latest();
        if (original || !version)
            return VersionChoice::original();
        return VersionChoice::specific(*version);
    }
};

// One version selector of the game panel: one per upscaler column the game
// has, paired files sharing it (V1). Built by ChoiceController, shown by GamePanel.
struct SelectorRow {
    QString selector; // Catalogue::selectors() name: "DLSS", "FSR", "XeSS FG", ...
    QList<SelectorEntry> entries;
    int current = 0; // index into entries of the saved choice
    // A line under the selector, empty for none: "Waiting until Steam has
    // finished updating the game", "Downloading 310.9.1…", or why the last pick failed.
    QString status;
    bool busy = false; // a pick is being downloaded or applied: the selector is disabled
    // Lines under the selector about Upgrade games (spec 07 U3a, U5): "Not
    // upgraded: no NVIDIA graphics card", launch options that replace it.
    QStringList notes;
};

} // namespace ssu
