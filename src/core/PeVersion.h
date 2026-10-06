#pragma once

#include "Version.h"

#include <QByteArrayView>
#include <QString>
#include <optional>

namespace ssu {

// Reads the file version from a Windows DLL's or EXE's version resource
// (VS_FIXEDFILEINFO), by walking the PE resource tree (spec 03 L3).
// Never runs or loads the file. Every offset is bounds-checked, so a damaged
// file gives an error, never a crash.
struct PeVersionResult {
    std::optional<Version> version;
    QString error; // set when version is empty
};

PeVersionResult readPeVersion(QByteArrayView image);
// Opens the file read-only and reads only the parts it needs.
PeVersionResult readPeVersionFile(const QString &path);

} // namespace ssu
