#include "PeVersion.h"

#include <QFile>
#include <QtEndian>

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
    qint64 size() const { return m_size; }

private:
    bool read(qint64 offset, uchar *out, qint64 length) const
    {
        if (offset < 0 || offset + length > m_size)
            return false;
        if (!m_file) {
            std::memcpy(out, m_data.data() + offset, size_t(length));
            return true;
        }
        return m_file->seek(offset) && m_file->read(reinterpret_cast<char *>(out), length) == length;
    }

    QByteArrayView m_data;
    QFile *m_file = nullptr;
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

PeVersionResult readVersion(const Reader &r)
{
    quint16 mz = 0;
    if (!r.u16(0, mz) || mz != 0x5A4D) // "MZ"
        return failure(u"not a Windows program file"_s);
    quint32 peOffset = 0;
    quint32 peSignature = 0;
    if (!r.u32(0x3C, peOffset) || !r.u32(peOffset, peSignature) || peSignature != 0x00004550) // "PE\0\0"
        return failure(u"not a Windows program file"_s);

    const qint64 coff = qint64(peOffset) + 4;
    quint16 sectionCount = 0;
    quint16 optionalSize = 0;
    if (!r.u16(coff + 2, sectionCount) || !r.u16(coff + 16, optionalSize))
        return failure(u"damaged file header"_s);

    const qint64 optional = coff + 20;
    quint16 magic = 0;
    if (!r.u16(optional, magic))
        return failure(u"damaged file header"_s);
    qint64 rvaCountOffset = 0;
    if (magic == 0x10B)
        rvaCountOffset = 92; // PE32 (32-bit)
    else if (magic == 0x20B)
        rvaCountOffset = 108; // PE32+ (64-bit)
    else
        return failure(u"unknown optional header type 0x%1"_s.arg(magic, 0, 16));

    quint32 rvaCount = 0;
    if (!r.u32(optional + rvaCountOffset, rvaCount))
        return failure(u"damaged optional header"_s);
    if (rvaCount < 3)
        return failure(u"no version resource"_s);
    const qint64 resourceDirEntry = optional + rvaCountOffset + 4 + 2 * 8; // data directory 2
    if (resourceDirEntry + 8 > optional + optionalSize)
        return failure(u"damaged optional header"_s);
    quint32 resourceRva = 0;
    if (!r.u32(resourceDirEntry, resourceRva))
        return failure(u"damaged optional header"_s);
    if (resourceRva == 0)
        return failure(u"no version resource"_s);

    QList<Section> sections;
    const qint64 sectionTable = optional + optionalSize;
    for (int i = 0; i < sectionCount; ++i) {
        const qint64 s = sectionTable + qint64(i) * 40;
        Section sec{};
        if (!r.u32(s + 8, sec.virtualSize) || !r.u32(s + 12, sec.virtualAddress)
            || !r.u32(s + 16, sec.rawSize) || !r.u32(s + 20, sec.rawOffset))
            return failure(u"damaged section table"_s);
        sections.append(sec);
    }
    // File offset of a virtual address, or -1 when no section holds it.
    auto toOffset = [&](quint32 rva) -> qint64 {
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
    };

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

} // namespace

PeVersionResult readPeVersion(QByteArrayView image)
{
    return readVersion(Reader(image));
}

PeVersionResult readPeVersionFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return failure(file.errorString());
    PeVersionResult result = readVersion(Reader(&file));
    if (!result.version && file.error() != QFileDevice::NoError)
        result.error = file.errorString();
    return result;
}

} // namespace ssu
