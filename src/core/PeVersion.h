#pragma once

#include "Version.h"

#include <QByteArrayView>
#include <QDateTime>
#include <QString>
#include <functional>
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
// Reads `length` bytes at `offset` into `out`; false when it can't.
using PeRead = std::function<bool(qint64 offset, char *out, qint64 length)>;
// The same walk over a file of `size` bytes read piece by piece, e.g. with
// ranged downloads (spec 06 design notes): only the parts needed are read.
PeVersionResult readPeVersion(const PeRead &read, qint64 size);
// Opens the file read-only and reads only the parts it needs. With
// `developmentBuild`, also whether it is an NVIDIA development build
// (isDevelopmentBuild), from the same open file (spec 07 U7).
PeVersionResult readPeVersionFile(const QString &path, bool *developmentBuild = nullptr);

// When the file was built: the COFF header's time stamp (spec 06 V2, the
// original's date). Empty when unreadable or implausible (before 2000 or in
// the future: reproducible builds store a hash there).
std::optional<QDateTime> readPeBuildTime(const QString &path);

} // namespace ssu

namespace ssu {

// The PDB path in the file's CodeView debug record ("C:\...\nvngx_dlss.pdb"),
// or empty. NVIDIA's development builds are built in a "*_develop" folder
// (spec 05 S4.4).
QString readPeDebugPath(QByteArrayView image);
// Whether the file is an NVIDIA development build, which shows a watermark in
// game: its PDB path is in a "*_develop" folder (spec 05 S4.4, spec 07 U7).
bool isDevelopmentBuild(QByteArrayView image);
// The same for a file, reading only its headers and debug record.
bool isDevelopmentBuildFile(const QString &path);

// Where the parts Authenticode leaves out of a file's hash are: the checksum,
// the certificate table entry and the certificate table itself (spec 05 S4.2).
struct PeSignatureLayout {
    qint64 checksumOffset = 0;         // 4 bytes
    qint64 certificateEntryOffset = 0; // 8 bytes
    quint32 certificateTableOffset = 0; // a file offset, not an address
    quint32 certificateTableSize = 0;
};
// Nothing (and an error) if the file isn't a PE file or isn't signed.
std::optional<PeSignatureLayout> readPeSignatureLayout(QByteArrayView image, QString *error = nullptr);

} // namespace ssu
