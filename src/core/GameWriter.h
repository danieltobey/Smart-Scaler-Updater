#pragma once

#include <QString>

namespace ssu {

class Originals;

// The only code that writes into game folders (spec 06 V7). Every change
// keeps the game's original first; if that fails, nothing changes. Files are
// written beside their target under a temporary name, checked, and renamed
// over it in one step, so a crash leaves the old file or the new one, never
// half a file.
class GameWriter {
public:
    explicit GameWriter(Originals &originals) : m_originals(originals) {}

    // Puts `sourceFile` (a checked file from the library store) at
    // `relativePath` in the game, keeping the original first.
    bool install(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
                 const QString &sourceFile, QString *error = nullptr);

    // Puts back the original kept for `relativePath`, with its permissions and
    // modification time, or removes the file if SSU added it. Does nothing if
    // SSU never changed that file.
    bool restore(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
                 QString *error = nullptr);

private:
    Originals &m_originals;
};

} // namespace ssu
