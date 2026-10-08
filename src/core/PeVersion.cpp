#include "PeVersion.h"

#include <QFile>
#include <QList>
#include <QTimeZone>
#include <QtEndian>

#include <algorithm>
#include <cstring>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

constexpr quint32 VersionResourceType = 16; // RT_VERSION
constexpr quint32 FixedFileInfoSignature = 0xFEEF04BD;
constexpr quint32 HighBit = 0x80000000u;

// Reads little-endian numbers at file offsets, from memory or from an open
// file. Reading the file in place (not memory-mapping it) means a game update
// truncating the file mid-read gives a read error, not a crash.
class Reader {
public:
    explicit Reader(QByteArrayView data) : m_data(data), m_size(data.size()) {}
    explicit Reader(QFile *file) : m_file(file), m_size(file->size()) {}
    Reader(const PeRead *read, qint64 size) : m_read(read), m_size(size) {}

    bool u16(qint64 offset, quint16 &out) const
    {
        uchar buf[2];
        if (!read(offset, buf, 2))
            return false;
        out = qFromLittleEndian<quint16>(buf);
        return true;
    }
    bool u32(qint64 offset, quint32 &out) const
    {
        uchar buf[4];
        if (!read(offset, buf, 4))
            return false;
        out = qFromLittleEndian<quint32>(buf);
        return true;
    }
    bool bytes(qint64 offset, uchar *out, qint64 length) const { return read(offset, out, length); }
    qint64 size() const { return m_size; }

private:
    bool read(qint64 offset, uchar *out, qint64 length) const
    {
        if (offset < 0 || offset + length > m_size)
            return false;
        if (m_read)
            return (*m_read)(offset, reinterpret_cast<char *>(out), length);
        if (!m_file) {
            std::memcpy(out, m_data.data() + offset, size_t(length));
            return true;
        }
        return m_file->seek(offset) && m_file->read(reinterpret_cast<char *>(out), length) == length;
    }

    QByteArrayView m_data;
    QFile *m_file = nullptr;
    const PeRead *m_read = nullptr;
    qint64 m_size = 0;
};

struct Section {
    quint32 virtualAddress;
    quint32 virtualSize;
    quint32 rawSize;
    quint32 rawOffset;
};

PeVersionResult failure(const QString &message)
{
    return {std::nullopt, message};
}

// The parts of a PE file's headers the readers here need.
struct Headers {
    qint64 optional = 0;        // file offset of the optional header
    qint64 dataDirectories = 0; // file offset of the first data directory entry
    quint32 dataDirectoryCount = 0;
    QList<Section> sections;

    // File offset of a virtual address, or -1 when no section holds it.
    qint64 toOffset(quint32 rva) const
    {
        for (const Section &sec : sections) {
            const quint64 extent = std::max(sec.virtualSize, sec.rawSize);
            if (rva >= sec.virtualAddress && quint64(rva) < quint64(sec.virtualAddress) + extent) {
                const quint64 delta = rva - sec.virtualAddress;
                if (delta >= sec.rawSize)
                    return -1;
                return qint64(sec.rawOffset) + qint64(delta);
            }
        }
        return -1;
    }
};

// Reads the headers, or sets error.
std::optional<Headers> readHeaders(const Reader &r, QString &error)
{
    quint16 mz = 0;
    quint32 peOffset = 0;
    quint32 peSignature = 0;
    if (!r.u16(0, mz) || mz != 0x5A4D // "MZ"
        || !r.u32(0x3C, peOffset) || !r.u32(peOffset, peSignature) || peSignature != 0x00004550) { // "PE\0\0"
        error = u"not a Windows program file"_s;
        return std::nullopt;
    }

    const qint64 coff = qint64(peOffset) + 4;
    quint16 sectionCount = 0;
    quint16 optionalSize = 0;
    quint16 magic = 0;
    if (!r.u16(coff + 2, sectionCount) || !r.u16(coff + 16, optionalSize) || !r.u16(coff + 20, magic)) {
        error = u"damaged file header"_s;
        return std::nullopt;
    }
    const qint64 optional = coff + 20;
    qint64 rvaCountOffset = 0;
    if (magic == 0x10B) {
        rvaCountOffset = 92; // PE32 (32-bit)
    } else if (magic == 0x20B) {
        rvaCountOffset = 108; // PE32+ (64-bit)
    } else {
        error = u"unknown optional header type 0x%1"_s.arg(magic, 0, 16);
        return std::nullopt;
    }

    Headers h;
    h.optional = optional;
    if (!r.u32(optional + rvaCountOffset, h.dataDirectoryCount)) {
        error = u"damaged optional header"_s;
        return std::nullopt;
    }
    h.dataDirectories = optional + rvaCountOffset + 4;
    // Only the entries that fit in the optional header count.
    const qint64 fit = (optional + optionalSize - h.dataDirectories) / 8;
    h.dataDirectoryCount = quint32(std::clamp<qint64>(fit, 0, h.dataDirectoryCount));

    const qint64 sectionTable = optional + optionalSize;
    for (int i = 0; i < sectionCount; ++i) {
        const qint64 s = sectionTable + qint64(i) * 40;
        Section sec{};
        if (!r.u32(s + 8, sec.virtualSize) || !r.u32(s + 12, sec.virtualAddress)
            || !r.u32(s + 16, sec.rawSize) || !r.u32(s + 20, sec.rawOffset)) {
            error = u"damaged section table"_s;
            return std::nullopt;
        }
        h.sections.append(sec);
    }
    return h;
}

// The address and size in data directory `index`, or nothing if it's absent.
std::optional<std::pair<quint32, quint32>> dataDirectory(const Reader &r, const Headers &h, quint32 index)
{
    quint32 address = 0;
    quint32 size = 0;
    if (index >= h.dataDirectoryCount || !r.u32(h.dataDirectories + index * 8, address)
        || !r.u32(h.dataDirectories + index * 8 + 4, size) || address == 0)
        return std::nullopt;
    return std::pair{address, size};
}

PeVersionResult readVersion(const Reader &r)
{
    QString error;
    const auto headers = readHeaders(r, error);
    if (!headers)
        return failure(error);
    const auto resources = dataDirectory(r, *headers, 2);
    if (!resources)
        return failure(u"no version resource"_s);
    const quint32 resourceRva = resources->first;
    auto toOffset = [&](quint32 rva) { return headers->toOffset(rva); };

    const qint64 base = toOffset(resourceRva);
    if (base < 0)
        return failure(u"resource table outside the file"_s);

    // Looks up an entry in the resource directory at dirOffset (relative to
    // base): the one with the given numeric ID, or the first entry if id < 0.
    // Returns the entry's OffsetToData, or nothing.
    auto entry = [&](qint64 dirOffset, qint64 id) -> std::optional<quint32> {
        quint16 named = 0;
        quint16 ids = 0;
        if (!r.u16(base + dirOffset + 12, named) || !r.u16(base + dirOffset + 14, ids))
            return std::nullopt;
        const int total = named + ids;
        for (int i = 0; i < total; ++i) {
            const qint64 e = base + dirOffset + 16 + qint64(i) * 8;
            quint32 name = 0;
            quint32 offset = 0;
            if (!r.u32(e, name) || !r.u32(e + 4, offset))
                return std::nullopt;
            if (id < 0 || (!(name & HighBit) && name == quint32(id)))
                return offset;
        }
        return std::nullopt;
    };

    // Type -> name -> language, the fixed three levels of a resource tree.
    const auto typeEntry = entry(0, VersionResourceType);
    if (!typeEntry)
        return failure(u"no version resource"_s);
    if (!(*typeEntry & HighBit))
        return failure(u"damaged resource table"_s);
    const auto nameEntry = entry(*typeEntry & ~HighBit, -1);
    if (!nameEntry || !(*nameEntry & HighBit))
        return failure(u"damaged resource table"_s);
    const auto langEntry = entry(*nameEntry & ~HighBit, -1);
    if (!langEntry || (*langEntry & HighBit))
        return failure(u"damaged resource table"_s);

    quint32 dataRva = 0;
    quint32 dataSize = 0;
    if (!r.u32(base + *langEntry, dataRva) || !r.u32(base + *langEntry + 4, dataSize))
        return failure(u"damaged resource table"_s);
    const qint64 info = toOffset(dataRva);
    if (info < 0 || info + dataSize > r.size())
        return failure(u"version resource outside the file"_s);

    // VS_VERSIONINFO: wLength, wValueLength, wType, then L"VS_VERSION_INFO",
    // padded to 32 bits, then VS_FIXEDFILEINFO.
    static constexpr char16_t Key[] = u"VS_VERSION_INFO";
    constexpr qint64 keyChars = std::size(Key); // including the terminating null
    quint16 valueLength = 0;
    if (!r.u16(info + 2, valueLength))
        return failure(u"damaged version resource"_s);
    for (qint64 i = 0; i < keyChars; ++i) {
        quint16 ch = 0;
        if (!r.u16(info + 6 + i * 2, ch) || ch != Key[i])
            return failure(u"damaged version resource"_s);
    }
    const qint64 fixed = info + ((6 + keyChars * 2 + 3) & ~qint64(3));
    quint32 signature = 0;
    quint32 ms = 0;
    quint32 ls = 0;
    if (valueLength < 52 || fixed + 52 > info + dataSize
        || !r.u32(fixed, signature) || !r.u32(fixed + 8, ms) || !r.u32(fixed + 12, ls))
        return failure(u"version resource has no file version"_s);
    if (signature != FixedFileInfoSignature)
        return failure(u"damaged version resource"_s);

    Version v;
    v.parts = {quint16(ms >> 16), quint16(ms & 0xFFFF), quint16(ls >> 16), quint16(ls & 0xFFFF)};
    return {v, {}};
}

QString readDebugPath(const Reader &r)
{
    QString error;
    const auto headers = readHeaders(r, error);
    if (!headers)
        return {};
    const auto debug = dataDirectory(r, *headers, 6); // IMAGE_DIRECTORY_ENTRY_DEBUG
    if (!debug)
        return {};
    const qint64 table = headers->toOffset(debug->first);
    if (table < 0)
        return {};
    constexpr quint32 EntrySize = 28; // IMAGE_DEBUG_DIRECTORY
    constexpr quint32 CodeView = 2;
    for (quint32 i = 0; i < std::min<quint32>(debug->second / EntrySize, 64); ++i) {
        const qint64 e = table + qint64(i) * EntrySize;
        quint32 type = 0;
        quint32 size = 0;
        quint32 pointer = 0;
        quint32 magic = 0;
        if (!r.u32(e + 12, type) || !r.u32(e + 16, size) || !r.u32(e + 24, pointer))
            return {};
        // "RSDS", GUID, age, then the path, null-terminated.
        if (type != CodeView || size <= 24 || size > 4096 || !r.u32(pointer, magic) || magic != 0x53445352)
            continue;
        QByteArray path(size - 24, Qt::Uninitialized);
        if (!r.bytes(qint64(pointer) + 24, reinterpret_cast<uchar *>(path.data()), path.size()))
            return {};
        return QString::fromUtf8(path.left(path.indexOf('\0')));
    }
    return {};
}

// NVIDIA builds its development DLLs in a "*_develop" folder (spec 05 S4.4).
bool isDevelopmentPath(const QString &pdbPath)
{
    return pdbPath.contains(u"_develop\\"_s, Qt::CaseInsensitive);
}

std::optional<PeSignatureLayout> readSignatureLayout(const Reader &r, QString &error)
{
    const auto headers = readHeaders(r, error);
    if (!headers)
        return std::nullopt;
    PeSignatureLayout layout;
    layout.checksumOffset = headers->optional + 64; // the same in PE32 and PE32+
    layout.certificateEntryOffset = headers->dataDirectories + 4 * 8;
    const auto table = dataDirectory(r, *headers, 4); // IMAGE_DIRECTORY_ENTRY_SECURITY: a file offset
    if (!table || table->second == 0) {
        error = u"not signed"_s;
        return std::nullopt;
    }
    layout.certificateTableOffset = table->first;
    layout.certificateTableSize = table->second;
    if (qint64(layout.certificateTableOffset) + layout.certificateTableSize > r.size()
        || qint64(layout.certificateTableOffset) < layout.certificateEntryOffset + 8) {
        error = u"signature outside the file"_s;
        return std::nullopt;
    }
    return layout;
}

} // namespace

PeVersionResult readPeVersion(QByteArrayView image)
{
    return readVersion(Reader(image));
}

PeVersionResult readPeVersion(const PeRead &read, qint64 size)
{
    return readVersion(Reader(&read, size));
}

std::optional<QDateTime> readPeBuildTime(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QByteArray head = file.read(4096);
    const auto u32 = [&](qsizetype at) -> std::optional<quint32> {
        if (at < 0 || at + 4 > head.size())
            return std::nullopt;
        return qFromLittleEndian<quint32>(head.constData() + at);
    };
    if (!head.startsWith("MZ"))
        return std::nullopt;
    const auto peOffset = u32(0x3c);
    if (!peOffset || u32(qsizetype(*peOffset)) != 0x00004550u) // "PE\0\0"
        return std::nullopt;
    const auto stamp = u32(qsizetype(*peOffset) + 8);
    if (!stamp)
        return std::nullopt;
    const QDateTime time = QDateTime::fromSecsSinceEpoch(*stamp, QTimeZone::UTC);
    if (time.date().year() < 2000 || time > QDateTime::currentDateTimeUtc().addDays(1))
        return std::nullopt;
    return time;
}

PeVersionResult readPeVersionFile(const QString &path, bool *developmentBuild)
{
    if (developmentBuild)
        *developmentBuild = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return failure(file.errorString());
    PeVersionResult result = readVersion(Reader(&file));
    if (!result.version && file.error() != QFileDevice::NoError)
        result.error = file.errorString();
    else if (developmentBuild && result.version)
        *developmentBuild = isDevelopmentPath(readDebugPath(Reader(&file)));
    return result;
}

} // namespace ssu

namespace ssu {

QString readPeDebugPath(QByteArrayView image)
{
    return readDebugPath(Reader(image));
}

bool isDevelopmentBuild(QByteArrayView image)
{
    return isDevelopmentPath(readDebugPath(Reader(image)));
}

bool isDevelopmentBuildFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && isDevelopmentPath(readDebugPath(Reader(&file)));
}

std::optional<PeSignatureLayout> readPeSignatureLayout(QByteArrayView image, QString *error)
{
    QString message;
    auto layout = readSignatureLayout(Reader(image), message);
    if (error)
        *error = message;
    return layout;
}

} // namespace ssu
