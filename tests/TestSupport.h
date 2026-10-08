#pragma once

// Helpers shared by the tests: a fixture home folder built from
// tests/fixtures/home, synthetic Windows DLLs with a chosen version, and
// writers for the binary launcher files.

#include "Version.h"

#include <QByteArray>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QTest>
#include <QtEndian>

namespace ssu::test {

using namespace Qt::StringLiterals;

inline QString fixturesDir()
{
    return QStringLiteral(SSU_FIXTURES_DIR);
}

inline void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(path));
    f.write(data);
}

inline void put16(QByteArray &b, qsizetype at, quint16 v) { qToLittleEndian(v, b.data() + at); }
inline void put32(QByteArray &b, qsizetype at, quint32 v) { qToLittleEndian(v, b.data() + at); }

struct PeOptions {
    bool pe32plus = true;
    bool withResource = true;
    bool withDecoy = false; // a stray VS_FIXEDFILEINFO signature before the resources
    // A CodeView debug record with this PDB path; NVIDIA's development builds
    // have one in a "*_develop" folder (spec 05 S4.4, spec 07 U7).
    QByteArray pdbPath;
};

// A minimal but valid PE file with one .rsrc section holding a version resource.
inline QByteArray makePe(const Version &v, PeOptions o = {})
{
    QByteArray b(0x200, '\0');
    b[0] = 'M';
    b[1] = 'Z';
    put32(b, 0x3C, 0x40);
    put32(b, 0x40, 0x00004550); // PE\0\0
    const qsizetype coff = 0x44;
    put16(b, coff, o.pe32plus ? 0x8664 : 0x14C);
    put16(b, coff + 2, 1);                              // sections
    const quint16 optionalSize = o.pe32plus ? 240 : 224;
    put16(b, coff + 16, optionalSize);
    const qsizetype opt = coff + 20;
    put16(b, opt, o.pe32plus ? 0x20B : 0x10B);
    const qsizetype rvaCount = opt + (o.pe32plus ? 108 : 92);
    put32(b, rvaCount, 16);
    const qsizetype resourceDir = rvaCount + 4 + 2 * 8;
    const quint32 rsrcRva = 0x1000;
    const qsizetype section = opt + optionalSize;
    std::memcpy(b.data() + section, ".rsrc\0\0\0", 8);

    if (o.withDecoy) {
        // What a naive search would find first: signature, then nonsense.
        put32(b, 0x180, 0xFEEF04BD);
        put32(b, 0x188, 0xB70E0000);
        put32(b, 0x18C, 0x12581250);
    }

    QByteArray rsrc(0x58, '\0');
    // root: one ID entry, RT_VERSION -> subdirectory at 0x18
    put16(rsrc, 14, 1);
    put32(rsrc, 16, 16);
    put32(rsrc, 20, 0x80000000u | 0x18);
    // name level: one entry -> subdirectory at 0x30
    put16(rsrc, 0x18 + 14, 1);
    put32(rsrc, 0x18 + 16, 1);
    put32(rsrc, 0x18 + 20, 0x80000000u | 0x30);
    // language level: one entry -> data entry at 0x48
    put16(rsrc, 0x30 + 14, 1);
    put32(rsrc, 0x30 + 16, 0x409);
    put32(rsrc, 0x30 + 20, 0x48);
    // VS_VERSIONINFO at 0x58
    QByteArray info(92, '\0');
    put16(info, 0, 92);
    put16(info, 2, 52);
    const char16_t key[] = u"VS_VERSION_INFO";
    for (int i = 0; i < 16; ++i)
        put16(info, 6 + i * 2, key[i]);
    put32(info, 40, 0xFEEF04BD);
    put32(info, 44, 0x00010000);
    put32(info, 48, (quint32(v.parts[0]) << 16) | v.parts[1]);
    put32(info, 52, (quint32(v.parts[2]) << 16) | v.parts[3]);
    put32(rsrc, 0x48, rsrcRva + 0x58);
    put32(rsrc, 0x4C, quint32(info.size()));
    rsrc += info;
    rsrc.resize(0x200, '\0');
    if (!o.pdbPath.isEmpty()) {
        // IMAGE_DEBUG_DIRECTORY at 0x100, then "RSDS", GUID, age and the path at 0x120.
        Q_ASSERT(o.pdbPath.size() < 0x200 - 0x120 - 25);
        const qsizetype debugDir = rvaCount + 4 + 6 * 8;
        put32(b, debugDir, rsrcRva + 0x100);
        put32(b, debugDir + 4, 28);
        const quint32 recordSize = quint32(24 + o.pdbPath.size() + 1);
        put32(rsrc, 0x100 + 12, 2); // IMAGE_DEBUG_TYPE_CODEVIEW
        put32(rsrc, 0x100 + 16, recordSize);
        put32(rsrc, 0x100 + 20, rsrcRva + 0x120);
        put32(rsrc, 0x100 + 24, 0x200 + 0x120);
        put32(rsrc, 0x120, 0x53445352); // "RSDS"
        std::memcpy(rsrc.data() + 0x120 + 24, o.pdbPath.constData(), size_t(o.pdbPath.size()));
    }

    put32(b, section + 8, quint32(rsrc.size()));  // virtual size
    put32(b, section + 12, rsrcRva);              // virtual address
    put32(b, section + 16, quint32(rsrc.size())); // raw size
    put32(b, section + 20, 0x200);                // raw offset
    if (o.withResource) {
        put32(b, resourceDir, rsrcRva);
        put32(b, resourceDir + 4, quint32(rsrc.size()));
    }
    return b + rsrc;
}

inline Version ver(quint16 a, quint16 b, quint16 c, quint16 d) { return Version{{a, b, c, d}}; }

inline void writeDll(const QString &path, const Version &v) { writeFile(path, makePe(v)); }

// NVIDIA-style PDB paths of a release and a development build.
inline const QByteArray ReleasePdb = "C:\\dvs\\p4\\build\\wddm_amd64_release\\nvngx_dlss.pdb";
inline const QByteArray DevelopPdb = "C:\\dvs\\p4\\build\\wddm_amd64_develop\\nvngx_dlss.pdb";
inline QByteArray makeDevelopmentPe(const Version &v)
{
    PeOptions o;
    o.pdbPath = DevelopPdb;
    return makePe(v, o);
}

// Binary KeyValues, as in Steam's shortcuts.vdf.
struct BinWriter {
    QByteArray out;
    void map(const char *key) { out += '\0'; out += key; out += '\0'; }
    void end() { out += '\x08'; }
    void str(const char *key, const QString &value)
    {
        out += '\x01'; out += key; out += '\0'; out += value.toUtf8(); out += '\0';
    }
    void int32(const char *key, quint32 value)
    {
        out += '\x02'; out += key; out += '\0';
        char buf[4];
        qToLittleEndian(value, buf);
        out.append(buf, 4);
    }
};

// Copies tests/fixtures/home into `target`, replacing @HOME@ with its path,
// and adds the parts that can't live in git: game folders, links, the binary
// shortcuts file and the Lutris database.
inline void buildFixtureHome(const QString &target)
{
    const QString source = fixturesDir() + u"/home"_s;
    for (QDirIterator it(source, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) {
        const QString from = it.next();
        QFile f(from);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray data = f.readAll();
        data.replace("@HOME@", target.toUtf8());
        writeFile(target + from.sliced(source.size()), data);
    }
    const QDir home(target);
    const QString steam = home.filePath(u".local/share/Steam"_s);
    const QString common = steam + u"/steamapps/common/"_s;

    writeDll(common + u"Alpha Strike/nvngx_dlss.dll"_s, ver(310, 9, 1, 0));
    writeDll(common + u"Bravo Racing/Engine/Binaries/Win64/libxess.dll"_s, ver(2, 0, 2, 68));
    QVERIFY(home.mkpath(steam + u"/steamapps/compatdata/20"_s));
    writeFile(common + u"Charlie Native/charlie.sh"_s, "#!/bin/sh\n");
    QFile::setPermissions(common + u"Charlie Native/charlie.sh"_s, QFile::permissions(common + u"Charlie Native/charlie.sh"_s) | QFile::ExeOwner);
    writeFile(common + u"Zulu Mystery/data.pak"_s, "data"); // nothing conclusive
    writeFile(common + u"Golf Lutris/golf.exe"_s, "MZ");
    writeFile(common + u"Foxtrot Never Started/foxtrot.exe"_s, "MZ"); // Windows, no prefix yet
    writeDll(common + u"Quebec Leftover/bin/nvngx_dlss.dll"_s, ver(3, 7, 20, 0)); // no manifest
    writeFile(home.filePath(u"SecondDrive/SteamLibrary/steamapps/common/Foxtrot Far Away/foxtrot.exe"_s), "MZ");
    QVERIFY(home.mkpath(u".steam"_s));
    QVERIFY(QFile::link(steam, home.filePath(u".steam/steam"_s)));
    QVERIFY(home.mkpath(u"links"_s));
    QVERIFY(QFile::link(common + u"Alpha Strike"_s, home.filePath(u"links/alpha"_s)));

    for (const char *game : {"Hotel", "Heroic/IndiaEpic", "Heroic/Juliet", "Kilo", "Lima", "Mike", "November", "Oscar"})
        writeFile(home.filePath(u"Games/%1/readme.txt"_s.arg(QLatin1StringView(game))), "game");
    writeDll(home.filePath(u"Games/Papa/sub/libxess.dll"_s), ver(1, 3, 0, 0)); // found only by searching
    writeDll(home.filePath(u"Extra/Romeo/deep/a/b/amd_fidelityfx_upscaler_dx12.dll"_s), ver(4, 0, 3, 604));
    writeFile(home.filePath(u"Extra/Romeo/romeo.exe"_s), "MZ");
    writeDll(home.filePath(u"Extra2/Sierra/nvngx_dlssg.dll"_s), ver(310, 9, 1, 0));
    writeFile(home.filePath(u"Extra2/Tango/tango.exe"_s), "MZ");

    BinWriter s;
    s.map("shortcuts");
    s.map("0");
    s.int32("appid", 3000000000u);
    s.str("AppName", u"Oscar Shortcut"_s);
    s.str("Exe", u"\"%1/Games/Oscar/oscar.exe\""_s.arg(target));
    s.str("StartDir", u"\"%1/Games/Oscar/\""_s.arg(target));
    s.map("tags");
    s.end();
    s.end();
    s.map("1");
    s.int32("appid", 123u);
    s.str("AppName", u"Home Launcher"_s);
    s.str("Exe", u"\"/usr/bin/flatpak\""_s);
    s.str("StartDir", u"\"%1\""_s.arg(target));
    s.end();
    s.map("2");
    s.int32("appid", 456u);
    s.str("AppName", u"Kilo via Steam"_s);
    s.str("Exe", u"\"%1/Games/Kilo/kilo.exe\""_s.arg(target));
    s.str("StartDir", u"\"%1/Games/Kilo/\""_s.arg(target));
    s.end();
    s.end();
    s.end();
    writeFile(steam + u"/userdata/35478563/config/shortcuts.vdf"_s, s.out);

    const QString connection = u"fixture-lutris"_s;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
        db.setDatabaseName(home.filePath(u".local/share/lutris/pga.db"_s));
        QVERIFY(db.open());
        QSqlQuery q(db);
        QVERIFY(q.exec(u"CREATE TABLE games (id INTEGER PRIMARY KEY, name TEXT, sortname TEXT, slug TEXT, "
                       "installer_slug TEXT, parent_slug TEXT, platform TEXT, runner TEXT, executable TEXT, "
                       "directory TEXT, updated DATETIME, lastplayed INTEGER, installed INTEGER, installed_at INTEGER, "
                       "year INTEGER, configpath TEXT, has_custom_banner INTEGER, has_custom_icon INTEGER, "
                       "has_custom_coverart_big INTEGER, playtime REAL, service TEXT, service_id TEXT, discord_id TEXT)"_s));
        QVERIFY(q.exec(u"INSERT INTO games (name, slug, platform, runner, directory, installed, configpath, service, service_id) VALUES "
                       "('Kilo Wine', 'kilo', 'Windows', 'wine', NULL, 1, 'kilo-wine-1700000000', NULL, NULL), "
                       "('Golf Lutris', 'golf', 'Linux', 'steam', NULL, 1, 'steam-70-1700000000', 'steam', '70'), "
                       "('Golf Multiplayer', 'golf-mp', 'Linux', 'steam', NULL, 1, 'steam-71-1700000000', 'steam', '71'), "
                       "('Not In Steam', 'nis', 'Linux', 'steam', NULL, 1, 'steam-999-1700000000', 'steam', '999'), "
                       "('Uninstalled', 'un', 'Windows', 'wine', '/nowhere', 0, 'un-1', NULL, NULL)"_s));
    }
    QSqlDatabase::removeDatabase(connection);
}

} // namespace ssu::test
