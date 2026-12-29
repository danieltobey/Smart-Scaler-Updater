// Library detection (spec 03): finding libraries, versions, backups, change tracking.

#include "LibraryScanner.h"
#include "PeVersion.h"
#include "TestSupport.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

QStringList paths(const GameLibraries &libs)
{
    QStringList out;
    for (const LibraryFile &f : libs.files)
        out << f.relativePath;
    return out;
}

const LibraryFile *file(const GameLibraries &libs, QStringView relative)
{
    for (const LibraryFile &f : libs.files) {
        if (f.relativePath == relative)
            return &f;
    }
    return nullptr;
}

void setModified(const QString &path, const QDateTime &time)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(time, QFileDevice::FileModificationTime));
}

} // namespace

class TestLibraries : public QObject {
    Q_OBJECT
private:
    const Catalogue &catalogue() { return Catalogue::builtIn(); }

private Q_SLOTS:
    // Items 2, 4 (verification 2).
    void wholeFolder()
    {
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        const QString deep = u"Game/A/B/C/D/E/F/G/H/I/J/Win64"_s; // 11 folders down
        test::writeDll(game + u"/nvngx_dlss.dll"_s, ver(310, 9, 1, 0));
        test::writeDll(dir.filePath(deep + u"/NVNGX_DLSSG.DLL"_s), ver(310, 9, 1, 0));
        test::writeDll(game + u"/copy/nvngx_dlss.dll"_s, ver(3, 7, 20, 0)); // second copy
        test::writeDll(game + u"/mfsrcsnk.dll"_s, ver(10, 0, 0, 0));        // look-alike
        test::writeDll(game + u"/nvngx_dlss.dll.bak"_s, ver(1, 0, 0, 0));
        // Links leading outside the game folder are not followed.
        test::writeDll(dir.filePath(u"Outside/libxess.dll"_s), ver(2, 0, 0, 0));
        test::writeDll(dir.filePath(u"Outside/sub/libxess_fg.dll"_s), ver(2, 0, 0, 0));
        QVERIFY(QFile::link(dir.filePath(u"Outside/libxess.dll"_s), game + u"/libxess.dll"_s));
        QVERIFY(QFile::link(dir.filePath(u"Outside/sub"_s), game + u"/linkdir"_s));

        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"link leading outside.*libxess.dll"_s));
        const GameLibraries libs = LibraryScanner(catalogue(), nullptr).scan(game);
        QCOMPARE(paths(libs), (QStringList{u"A/B/C/D/E/F/G/H/I/J/Win64/NVNGX_DLSSG.DLL"_s,
                                           u"copy/nvngx_dlss.dll"_s, u"nvngx_dlss.dll"_s}));
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->version, ver(310, 9, 1, 0));
        QCOMPARE(file(libs, u"copy/nvngx_dlss.dll")->version, ver(3, 7, 20, 0));
        QVERIFY(LibraryScanner::containsLibrary(game, catalogue()));
        QVERIFY(!LibraryScanner::containsLibrary(dir.filePath(u"Nothing"_s), catalogue()));
    }

    // Items 6, 14: unknown versions don't stop the scan.
    void unknownVersion()
    {
        QTemporaryDir dir;
        test::writeFile(dir.filePath(u"libxess.dll"_s), "not a dll");
        test::writeDll(dir.filePath(u"libxess_fg.dll"_s), ver(2, 0, 2, 68));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Unknown version:.*libxess.dll"_s));
        const GameLibraries libs = LibraryScanner(catalogue(), nullptr).scan(dir.path());
        QCOMPARE(libs.files.size(), 2);
        QVERIFY(!file(libs, u"libxess.dll")->version);
        QCOMPARE(file(libs, u"libxess.dll")->shortVersion(), u"unknown"_s);
        QCOMPARE(file(libs, u"libxess_fg.dll")->shortVersion(), u"2.0.2"_s);
    }

    // Items 8, 9: libraries grouped by folder, columns per folder (the table's per-folder tooltips, L5).
    void folderLinesAndColumns()
    {
        QTemporaryDir dir;
        test::writeDll(dir.filePath(u"binaries/nvngx_dlss.dll"_s), ver(310, 9, 1, 0));
        test::writeDll(dir.filePath(u"binaries/nvngx_dlssg.dll"_s), ver(310, 2, 0, 0));
        test::writeDll(dir.filePath(u"binaries/sl.interposer.dll"_s), ver(2, 14, 1, 0));
        test::writeDll(dir.filePath(u"launcher/nvngx_dlss.dll"_s), ver(3, 7, 20, 0));
        const GameLibraries libs = LibraryScanner(catalogue(), nullptr).scan(dir.path());
        QCOMPARE(libs.folders(), (QStringList{u"binaries"_s, u"launcher"_s}));
        QCOMPARE(libs.columnText(u"binaries"_s, u"DLSS"_s), u"310.9.1"_s);
        QCOMPARE(libs.columnText(u"binaries"_s, u"DLSS FG"_s), u"310.2.0"_s);
        QCOMPARE(libs.columnText(u"launcher"_s, u"DLSS"_s), u"3.7.20"_s);
        QCOMPARE(libs.columnText(u"launcher"_s, u"DLSS FG"_s), QString());
        QCOMPARE(file(libs, u"binaries/sl.interposer.dll")->entry->column, QString()); // panel only
    }

    // Items 5, 10 (verification 6): DLSS Updater backups give the original.
    void otherToolBackups()
    {
        QTemporaryDir dir;
        test::writeDll(dir.filePath(u"nvngx_dlss.dll"_s), ver(310, 9, 1, 0));
        test::writeDll(dir.filePath(u"nvngx_dlss.dlsss"_s), ver(310, 6, 0, 0));
        test::writeDll(dir.filePath(u"old/nvngx_dlssg.dlsss"_s), ver(3, 7, 10, 0)); // no live file
        const QDateTime stamp = QDateTime(QDate(2025, 1, 2), QTime(3, 4, 5), QTimeZone::UTC);
        for (const char *f : {"nvngx_dlss.dll", "nvngx_dlss.dlsss", "old/nvngx_dlssg.dlsss"})
            setModified(dir.filePath(QLatin1StringView(f)), stamp);

        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(u"Backup with no library beside it.*nvngx_dlssg.dlsss"_s));
        const GameLibraries libs = LibraryScanner(catalogue(), nullptr).scan(dir.path());
        QCOMPARE(paths(libs), QStringList{u"nvngx_dlss.dll"_s}); // backups aren't libraries
        const LibraryFile *dlss = file(libs, u"nvngx_dlss.dll");
        QCOMPARE(dlss->original, ver(310, 6, 0, 0));
        QCOMPARE(dlss->originalSource, u"DLSS Updater backup"_s);
        QCOMPARE(libs.columnOriginal(u""_s, u"DLSS"_s), u"Original: 310.6.0 (DLSS Updater backup)"_s);
        // Read-only: nothing was touched.
        for (const char *f : {"nvngx_dlss.dll", "nvngx_dlss.dlsss", "old/nvngx_dlssg.dlsss"})
            QCOMPARE(QFileInfo(dir.filePath(QLatin1StringView(f))).lastModified(QTimeZone::UTC), stamp);
    }

    // Item 11 (verification 7): re-read only when changed; lower version flags the game.
    void changeTracking()
    {
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        const QString dll = game + u"/nvngx_dlss.dll"_s;
        test::writeDll(dll, ver(310, 9, 1, 0));
        LibraryRecords store(dir.filePath(u"libraries.json"_s));

        auto scan = [&] {
            GameLibraries libs = LibraryScanner(catalogue(), &store).scan(game);
            store.replaceGame(libs.root, libs.records);
            return libs;
        };
        GameLibraries libs = scan();
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->originalSource, u"first seen"_s);
        QVERIFY(!libs.changedByGameUpdate);
        QVERIFY(store.save());

        // Same size and time: the saved version is used, the file isn't read.
        // (Proved by corrupting the file while keeping its size and time.)
        const QDateTime time = QFileInfo(dll).lastModified(QTimeZone::UTC);
        QByteArray garbage(QFileInfo(dll).size(), 'x');
        test::writeFile(dll, garbage);
        setModified(dll, time);
        LibraryRecords reloaded(dir.filePath(u"libraries.json"_s));
        QVERIFY(reloaded.load());
        QCOMPARE(reloaded.size(), 1);
        store = reloaded;
        libs = scan();
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->version, ver(310, 9, 1, 0));

        // A new time: re-read (now garbage: unknown, never "older").
        setModified(dll, time.addSecs(60));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Unknown version"_s));
        libs = scan();
        QVERIFY(!file(libs, u"nvngx_dlss.dll")->version);
        QVERIFY(!libs.changedByGameUpdate);

        // Back to a real version, then a game update puts an older one in.
        test::writeDll(dll, ver(310, 9, 1, 0));
        scan();
        test::writeDll(dll, ver(310, 2, 0, 0));
        setModified(dll, time.addSecs(120));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Version went down.*nvngx_dlss.dll 310.9.1 -> 310.2.0"_s));
        libs = scan();
        QVERIFY(libs.changedByGameUpdate);
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->wentDownFrom, ver(310, 9, 1, 0));
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->original, ver(310, 9, 1, 0)); // first seen is kept
    }

    // Spec 07 U7: the scan marks NVIDIA development builds, read with the
    // version; unchanged files take the mark from the records, which keep it.
    void developmentBuilds()
    {
        QTemporaryDir dir;
        const QString game = dir.filePath(u"Game"_s);
        const QString dll = game + u"/nvngx_dlss.dll"_s;
        test::writeFile(dll, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        test::PeOptions release;
        release.pdbPath = test::ReleasePdb;
        test::writeFile(game + u"/nvngx_dlssg.dll"_s, test::makePe(ver(310, 9, 1, 0), release));
        // Only NVIDIA's files are checked.
        test::PeOptions other;
        other.pdbPath = "C:\\x_develop\\libxess.pdb";
        test::writeFile(game + u"/libxess.dll"_s, test::makePe(ver(2, 0, 2, 0), other));
        LibraryRecords store(dir.filePath(u"libraries.json"_s));
        auto scan = [&] {
            GameLibraries libs = LibraryScanner(catalogue(), &store).scan(game);
            store.replaceGame(libs.root, libs.records);
            return libs;
        };
        GameLibraries libs = scan();
        QVERIFY(file(libs, u"nvngx_dlss.dll")->developmentBuild);
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->version, ver(310, 9, 1, 0));
        QVERIFY(!file(libs, u"nvngx_dlssg.dll")->developmentBuild);
        QVERIFY(!file(libs, u"libxess.dll")->developmentBuild);
        QVERIFY(store.save());

        // Unchanged: from the saved records (the file isn't read: garbage with
        // the same size and time still counts as a development build).
        const QDateTime time = QFileInfo(dll).lastModified(QTimeZone::UTC);
        test::writeFile(dll, QByteArray(QFileInfo(dll).size(), 'x'));
        setModified(dll, time);
        LibraryRecords reloaded(dir.filePath(u"libraries.json"_s));
        QVERIFY(reloaded.load());
        QVERIFY(reloaded.find(QFileInfo(dll).canonicalFilePath())->developmentBuild);
        store = reloaded;
        libs = scan();
        QVERIFY(file(libs, u"nvngx_dlss.dll")->developmentBuild);
        QCOMPARE(file(libs, u"nvngx_dlss.dll")->version, ver(310, 9, 1, 0));

        // Records saved before spec 07 have no mark: read once although unchanged.
        test::writeFile(dll, test::makeDevelopmentPe(ver(310, 9, 1, 0)));
        setModified(dll, time);
        QFile json(dir.filePath(u"libraries.json"_s));
        QVERIFY(json.open(QIODevice::ReadOnly));
        QByteArray old = json.readAll();
        json.close();
        old.replace("\"developmentBuild\": true", "\"installedBySsu\": false");
        old.replace("\"developmentBuild\": false", "\"installedBySsu\": false");
        test::writeFile(json.fileName(), old);
        QVERIFY(store.load());
        QVERIFY(store.find(QFileInfo(dll).canonicalFilePath())->developmentBuildUnread);
        libs = scan();
        QVERIFY(file(libs, u"nvngx_dlss.dll")->developmentBuild);
        QVERIFY(!file(libs, u"nvngx_dlssg.dll")->developmentBuild);
        QVERIFY(!store.find(QFileInfo(dll).canonicalFilePath())->developmentBuildUnread);
    }
};

QTEST_GUILESS_MAIN(TestLibraries)
#include "tst_libraries.moc"
