// KeyValues (text and binary), simple YAML, Version and Catalogue.

#include "Catalogue.h"
#include "KeyValues.h"
#include "PortalPaths.h"
#include "TestSupport.h"
#include "Version.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

QByteArray readSample(const QString &name)
{
    QFile f(test::fixturesDir() + u"/samples/"_s + name);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TestParsers : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void textKeyValues()
    {
        const QByteArray vdf = readSample(u"text.vdf"_s);
        QString error;
        const auto root = parseTextKeyValues(vdf, &error);
        QVERIFY2(root, qPrintable(error));
        const KvNode *list = root->child(u"LIBRARYFOLDERS"); // case-insensitive
        QVERIFY(list);
        QCOMPARE(list->find({u"0", u"path"})->value, u"C:\\Games\\Steam"_s);
        QCOMPARE(list->valueOf(u"1"), u"/old/format/library"_s);
        QCOMPARE(list->valueOf(u"Bare"), u"value"_s);
        QCOMPARE(list->valueOf(u"escaped"), u"say \"hi\""_s);
    }

    void textKeyValuesMalformed_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("unterminated string") << QByteArray("\"a\" { \"b\" \"c");
        QTest::newRow("missing brace") << QByteArray("\"a\" { \"b\" \"c\"");
        QTest::newRow("stray brace") << QByteArray("\"a\" \"b\" }");
        QTest::newRow("key without value") << QByteArray("\"a\" { \"b\" }");
        QTest::newRow("too deep") << QByteArray("\"k\" {").repeated(100);
    }
    void textKeyValuesMalformed()
    {
        QFETCH(QByteArray, data);
        QString error;
        QVERIFY(!parseTextKeyValues(data, &error));
        QVERIFY(!error.isEmpty());
    }

    void binaryKeyValues()
    {
        test::BinWriter w;
        w.map("shortcuts");
        w.map("0");
        w.int32("appid", 3000000000u);
        w.str("AppName", u"Ünïcode game"_s);
        w.end();
        w.end();
        w.end();
        QString error;
        const auto root = parseBinaryKeyValues(w.out, &error);
        QVERIFY2(root, qPrintable(error));
        const KvNode *s = root->find({u"shortcuts", u"0"});
        QVERIFY(s);
        QCOMPARE(s->valueOf(u"appid"), u"3000000000"_s);
        QCOMPARE(s->valueOf(u"appname"), u"Ünïcode game"_s);

        QVERIFY(!parseBinaryKeyValues(w.out.first(10), &error)); // truncated
        QVERIFY(!parseBinaryKeyValues(QByteArray("\x05key\0", 5), &error)); // unknown type
    }

    void simpleYaml()
    {
        const QByteArray yml = readSample(u"simple.yml"_s);
        QString error;
        const auto root = parseSimpleYaml(yml, &error);
        QVERIFY(root);
        QCOMPARE(root->valueOf(u"Arch"), u"win64"_s);
        QCOMPARE(root->valueOf(u"DLLOverrides"), QString());
        QCOMPARE(root->find({u"External_Programs", u"abc-123", u"name"})->value, u"It's a game"_s);
        QCOMPARE(root->find({u"External_Programs", u"abc-123", u"path"})->value, u"/games/x/game.exe"_s);
        QCOMPARE(root->child(u"Installed_Dependencies")->children.size(), 2);
        QCOMPARE(root->find({u"Installed_Dependencies", u"1"})->value, u"d3dx9"_s);
        QCOMPARE(root->find({u"Items", u"0", u"value"})->value, u"1"_s);
        QCOMPARE(root->find({u"Items", u"1", u"name"})->value, u"second"_s);
        QCOMPARE(root->valueOf(u"Runner"), u"soda-9.0-1"_s);
    }

    // Spec 03 verification 4.
    void versionCompareAndDisplay()
    {
        using test::ver;
        QVERIFY(ver(310, 9, 1, 0) > ver(310, 7, 128, 0));
        QVERIFY(ver(3, 7, 20, 0) < ver(310, 1, 0, 0));
        QVERIFY(ver(2, 0, 2, 68) == ver(2, 0, 2, 68));
        QCOMPARE(ver(310, 9, 1, 0).toShortString(false), u"310.9.1"_s);
        QCOMPARE(ver(310, 2, 0, 0).toShortString(false), u"310.2.0"_s);
        QCOMPARE(ver(1, 2, 3, 4).toShortString(false), u"1.2.3.4"_s);
        QCOMPARE(ver(4, 1, 1, 2740).toShortString(true), u"4.1.1"_s);
        QCOMPARE(ver(310, 9, 1, 0).toString(), u"310.9.1.0"_s);
        QCOMPARE(Version::fromString(u"310.9.1"), ver(310, 9, 1, 0));
        QVERIFY(!Version::fromString(u"1.2.3.4.5"));
        QVERIFY(!Version::fromString(u"1.x"));
        QVERIFY(!Version::fromString(u"70000"));
    }

    // Spec 03 verification 1.
    void catalogueMatching()
    {
        const Catalogue &c = Catalogue::builtIn();
        QVERIFY(c.match(u"nvngx_dlss.dll"));
        QVERIFY(c.match(u"NVNGX_DLSS.DLL"));
        QCOMPARE(c.match(u"nvngx_dlssg.dll")->column, u"DLSS FG"_s);
        QCOMPARE(c.match(u"sl.interposer.dll")->role, LibraryRole::Streamline);
        QCOMPARE(c.match(u"ffx_fsr3_x64.dll")->role, LibraryRole::ShownOnly);
        QVERIFY(!c.match(u"mfsrcsnk.dll"));
        QVERIFY(!c.match(u"nvngx_dlss.dll.bak"));
        QVERIFY(!c.match(u"nvngx_dlss.dlsss"));
        QVERIFY(!c.match(u"my_nvngx_dlss.dll"));
        QVERIFY(!c.match(u"nvngx.dll"));

        const CatalogueEntry *dlss = c.match(u"nvngx_dlss.dll");
        QCOMPARE(dlss->familyFor(test::ver(310, 9, 1, 0)), u"DLSS 4"_s);
        QCOMPARE(dlss->familyFor(test::ver(3, 7, 20, 0)), u"DLSS 3"_s);
        QCOMPARE(dlss->shortVersion(test::ver(310, 9, 1, 0)), u"310.9.1"_s);
        QCOMPARE(c.match(u"libxess.dll")->shortVersion(test::ver(2, 0, 2, 68)), u"2.0.2"_s);
    }

    // Spec 03 item 3: a broken downloaded catalogue is ignored.
    void catalogueReplacement()
    {
        QString error;
        QVERIFY(!Catalogue::fromJson("{\"format\": 2}", &error));
        QVERIFY(!Catalogue::fromJson("not json", &error));
        QVERIFY(!Catalogue::fromJson("{\"format\":1,\"libraries\":[{\"name\":\"a.dll\",\"brand\":\"X\",\"role\":\"eat\"}]}", &error));

        const auto custom = Catalogue::fromJson(
            "{\"format\":1,\"version\":\"t\",\"libraries\":[{\"name\":\"New_Thing.dll\",\"brand\":\"DLSS\",\"feature\":\"x\",\"role\":\"upgradable\",\"column\":\"DLSS\"}]}",
            &error);
        QVERIFY2(custom, qPrintable(error));
        QVERIFY(custom->match(u"new_thing.dll"));

        QTemporaryDir dir;
        const QString bad = dir.filePath(u"catalogue.json"_s);
        test::writeFile(bad, "{ broken");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Ignoring downloaded catalogue"_s));
        const Catalogue loaded = Catalogue::load(bad);
        QCOMPARE(loaded.entries().size(), Catalogue::builtIn().entries().size());
    }

    // Spec 04 W10: document-portal paths and the real paths behind them.
    void portalPaths()
    {
        const DocumentHostPaths lookup = [](const QString &id) {
            return id == u"FP9"_s ? u"/var/home/u/Faugus/rockstar/drive_c/Program Files/Rockstar Games"_s : QString();
        };
        QVERIFY(isPortalPath(u"/run/flatpak/doc/FP9/Rockstar Games"_s));
        QVERIFY(isPortalPath(u"/run/user/1000/doc/FP9/Rockstar Games/Gta/"_s));
        QVERIFY(!isPortalPath(u"/run/flatpak/doc/FP9"_s));
        QVERIFY(!isPortalPath(u"/var/home/u/Games"_s));
        QCOMPARE(hostPath(u"/run/flatpak/doc/FP9/Rockstar Games"_s, lookup),
                 u"/var/home/u/Faugus/rockstar/drive_c/Program Files/Rockstar Games"_s);
        QCOMPARE(hostPath(u"/run/user/1000/doc/FP9/Rockstar Games/Grand Theft Auto V Enhanced"_s, lookup),
                 u"/var/home/u/Faugus/rockstar/drive_c/Program Files/Rockstar Games/Grand Theft Auto V Enhanced"_s);
        QCOMPARE(hostPath(u"/run/flatpak/doc/XYZ/Old"_s, lookup), u"/run/flatpak/doc/XYZ/Old"_s); // unknown: unchanged
        QCOMPARE(hostPath(u"/var/home/u/Games"_s, lookup), u"/var/home/u/Games"_s);
        QCOMPARE(hostPath(QString(), lookup), QString());
    }
};

QTEST_GUILESS_MAIN(TestParsers)
#include "tst_parsers.moc"
