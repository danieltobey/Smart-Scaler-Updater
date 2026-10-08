// The DLL version reader (spec 03 L3; verification 3). Runs under sanitizers
// in the asan build.

#include "PeVersion.h"
#include "TestSupport.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

class TestPeVersion : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void synthetic()
    {
        QCOMPARE(readPeVersion(test::makePe(ver(310, 9, 1, 0))).version, ver(310, 9, 1, 0));
        QCOMPARE(readPeVersion(test::makePe(ver(2, 0, 2, 68), {.pe32plus = false})).version, ver(2, 0, 2, 68));
    }

    // A stray signature before the resources must not be taken for the version.
    void decoyIgnored()
    {
        QCOMPARE(readPeVersion(test::makePe(ver(310, 9, 1, 0), {.withDecoy = true})).version, ver(310, 9, 1, 0));
    }

    void noResource()
    {
        const auto r = readPeVersion(test::makePe(ver(1, 0, 0, 0), {.withResource = false}));
        QVERIFY(!r.version);
        QCOMPARE(r.error, u"no version resource"_s);
    }

    void damaged_data()
    {
        QTest::addColumn<QByteArray>("data");
        const QByteArray pe = test::makePe(ver(310, 9, 1, 0));
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("text") << QByteArray("hello, not a dll");
        QTest::newRow("MZ only") << QByteArray("MZ");
        for (qsizetype cut : {0x3C, 0x44, 0x60, 0x150, 0x1F0, 0x210, 0x250, 0x260, 0x2A0})
            QTest::addRow("truncated at 0x%llx", qlonglong(cut)) << pe.first(cut);
        QByteArray badPeOffset = pe;
        test::put32(badPeOffset, 0x3C, 0xFFFFFFF0);
        QTest::newRow("PE offset past end") << badPeOffset;
        QByteArray loop = pe;
        test::put32(loop, 0x200 + 20, 0x80000000u); // type entry points back at the root
        test::put32(loop, 0x200 + 0x18 + 20, 0x80000000u);
        QTest::newRow("resource loop") << loop;
        QByteArray hugeSection = pe;
        test::put32(hugeSection, 0x44 + 20 + 240 + 20, 0xFFFFFF00);
        QTest::newRow("section offset past end") << hugeSection;
        QByteArray manySections = pe;
        test::put16(manySections, 0x44 + 2, 0xFFFF);
        QTest::newRow("too many sections") << manySections;
    }
    void damaged()
    {
        QFETCH(QByteArray, data);
        const auto r = readPeVersion(data);
        QVERIFY(!r.version);
        QVERIFY(!r.error.isEmpty());
    }

    void missingFile()
    {
        const auto r = readPeVersionFile(u"/nonexistent/nvngx_dlss.dll"_s);
        QVERIFY(!r.version);
        QVERIFY(!r.error.isEmpty());
    }

    // Real DLLs copied by tests/fetch-real-dlls.sh (git-ignored, vendor files).
    // Expected versions are from the files' own FileVersion strings.
    // Spec 06 V2: the original's date is its build time stamp, when plausible.
    void buildTime()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"a.dll"_s);
        QByteArray pe = test::makePe(ver(1, 0, 0, 0));
        test::writeFile(path, pe);
        QVERIFY(!readPeBuildTime(path)); // 0: none
        test::put32(pe, 0x48, 1749686400);   // 2025-06-12 00:00 UTC
        test::writeFile(path, pe);
        QCOMPARE(readPeBuildTime(path)->date(), QDate(2025, 6, 12));
        test::put32(pe, 0x48, 0xF0000000u); // 2097: a reproducible build's hash
        test::writeFile(path, pe);
        QVERIFY(!readPeBuildTime(path));
        test::writeFile(path, "MZ");
        QVERIFY(!readPeBuildTime(path));
        QVERIFY(!readPeBuildTime(dir.filePath(u"missing.dll"_s)));

        const QString real = test::fixturesDir() + u"/real-dlls/dlss-310.9.1.dll"_s;
        if (QFileInfo::exists(real))
            QCOMPARE(readPeBuildTime(real)->date(), QDate(2026, 9, 2));
    }

    void realDlls_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("expected");
        QTest::newRow("DLSS") << u"dlss-310.9.1.dll"_s << u"310.9.1.0"_s;
        QTest::newRow("DLSS FG") << u"dlssg-darktide.dll"_s << u"310.9.1.0"_s;
        QTest::newRow("Streamline") << u"sl.interposer-darktide.dll"_s << u"2.14.1.0"_s;
        QTest::newRow("FSR 4") << u"fsr4-acbf.dll"_s << u"4.0.3.604"_s;
        QTest::newRow("FSR 3.1") << u"fsr31-cyberpunk.dll"_s << u"1.0.1.41314"_s;
        QTest::newRow("XeSS") << u"xess-acbf.dll"_s << u"2.0.2.68"_s;
        QTest::newRow("FSR 3.0, no version") << u"ffx-fsr3-cyberpunk.dll"_s << QString();
    }
    void realDlls()
    {
        QFETCH(QString, file);
        QFETCH(QString, expected);
        const QString path = test::fixturesDir() + u"/real-dlls/"_s + file;
        if (!QFileInfo::exists(path))
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");
        const auto r = readPeVersionFile(path);
        if (expected.isEmpty()) {
            QVERIFY(!r.version);
        } else {
            QVERIFY2(r.version, qPrintable(r.error));
            QCOMPARE(r.version->toString(), expected);
        }
    }
};

QTEST_GUILESS_MAIN(TestPeVersion)
#include "tst_peversion.moc"
