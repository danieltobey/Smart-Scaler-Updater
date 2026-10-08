#pragma once

#include "Version.h"

#include <QHash>
#include <QList>
#include <QString>
#include <optional>

namespace ssu {

// What SSU does with a known library (spec 03 L1).
enum class LibraryRole {
    Upgradable,
    Streamline, // NVIDIA's frame generation layer, shown as one item
    ShownOnly,
};

struct FamilyLabel {
    Version from;
    QString label; // "DLSS 4"
};

struct CatalogueEntry {
    QString name;    // exact file name, lower case: "nvngx_dlss.dll"
    QString brand;   // "DLSS", "FSR", "XeSS", "Streamline"
    QString feature; // "super resolution", "frame generation", ...
    LibraryRole role = LibraryRole::ShownOnly;
    QString column;  // Games table column (spec 03 L9), empty if panel only
    // The game panel's version selector this file follows (spec 06 V1):
    // its column, or the selector of the files it must be paired with
    // (FSR frame generation and loader follow FSR; XeLL follows XeSS FG).
    // Empty for files that have no selector.
    QString selector;
    // Whether this file's version labels its selector (spec 06 V1): the file
    // whose column is the selector (FSR's upscaler or 3.1 file, libxess_fg).
    bool isLead() const { return !selector.isEmpty() && column == selector; }
    bool fourthIsBuild = false;
    QList<FamilyLabel> family; // ascending by `from`

    // The family label for a version ("DLSS 4"), or empty.
    QString familyFor(const Version &v) const;
    QString shortVersion(const Version &v) const { return v.toShortString(fourthIsBuild); }
};

// The known upscaler libraries, matched by exact, case-insensitive file name
// (spec 03 L1, item 2). Ships inside SSU; a newer downloaded copy can replace it.
class Catalogue {
public:
    // The copy built into SSU.
    static const Catalogue &builtIn();
    // Parses a catalogue file. Returns nothing (and an error) if it isn't valid.
    static std::optional<Catalogue> fromJson(const QByteArray &json, QString *error = nullptr);
    // The downloaded copy at `path` if it exists and parses, else the built-in one.
    // (Integrity checking of downloaded copies: library sources spec.)
    static Catalogue load(const QString &downloadedPath);

    const CatalogueEntry *match(QStringView fileName) const;
    const QList<CatalogueEntry> &entries() const { return m_entries; }
    QString version() const { return m_version; }

    // The Games table library columns in display order (spec 03 L9): one per
    // selector, so FSR's frame generation has no column of its own (spec 06 V1).
    static const QStringList &columns();
    // The game panel's version selectors in display order (spec 06 V1):
    // paired files share one. The same list as columns().
    static const QStringList &selectors();

private:
    QList<CatalogueEntry> m_entries;
    QHash<QString, qsizetype> m_byName;
    QString m_version;
};

} // namespace ssu
