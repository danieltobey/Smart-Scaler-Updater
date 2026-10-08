// The code signature check and the development build marker (spec 05 S4.2,
// S4.4; verification 3). Uses the real DLLs copied by tests/fetch-real-dlls.sh;
// runs under sanitizers in the asan build.

#include "Authenticode.h"
#include "PeVersion.h"
#include "TestSupport.h"

#include <QFile>
#include <QTimeZone>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

namespace {

QByteArray realDll(const QString &file)
{
    QFile f(test::fixturesDir() + u"/real-dlls/"_s + file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TestAuthenticode : public QObject {
    Q_OBJECT
    AuthenticodeVerifier m_verifier;

private Q_SLOTS:
    void signedByVendor_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("signer");
        QTest::newRow("DLSS") << u"dlss-310.9.1.dll"_s << u"NVIDIA Corporation"_s;
        QTest::newRow("DLSS FG release") << u"dlssg-310.9.1-rel.dll"_s << u"NVIDIA Corporation"_s;
        QTest::newRow("Streamline") << u"sl.interposer-darktide.dll"_s << u"NVIDIA Corporation"_s;
        QTest::newRow("FSR 4") << u"fsr4-acbf.dll"_s << u"Advanced Micro Devices"_s;
        QTest::newRow("FSR 3.1") << u"fsr31-cyberpunk.dll"_s << u"Advanced Micro Devices"_s;
        // Intel's signing certificate expired in February 2026: valid only
        // because the timestamp shows it was valid when the file was signed.
        QTest::newRow("XeSS, expired certificate") << u"xess-acbf.dll"_s << u"Intel Corporation"_s;
    }
    void signedByVendor()
    {
        QFETCH(QString, file);
        QFETCH(QString, signer);
        const QByteArray dll = realDll(file);
        if (dll.isEmpty())
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");
        const SignatureCheck check = m_verifier.check(dll);
        QVERIFY2(check.valid, qPrintable(check.error));
        QCOMPARE(check.signer, signer);
        QVERIFY(check.signedAt.isValid());
        // Still valid long after every certificate has expired.
        QVERIFY(m_verifier.check(dll, QDateTime(QDate(2045, 1, 1), QTime(), QTimeZone::UTC)).valid);
    }

    void tampered()
    {
        const QByteArray dll = realDll(u"dlssg-310.9.1-rel.dll"_s);
        if (dll.isEmpty())
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");

        QByteArray changed = dll;
        changed[changed.size() / 2] = char(changed[changed.size() / 2] ^ 1);
        SignatureCheck check = m_verifier.check(changed);
        QVERIFY(!check.valid);
        QCOMPARE(check.error, u"the file was changed after it was signed"_s);

        const auto layout = readPeSignatureLayout(dll);
        QVERIFY(layout);
        QByteArray stripped = dll.first(layout->certificateTableOffset);
        test::put32(stripped, layout->certificateEntryOffset, 0);
        test::put32(stripped, layout->certificateEntryOffset + 4, 0);
        check = m_verifier.check(stripped);
        QVERIFY(!check.valid);
        QCOMPARE(check.error, u"not signed"_s);

        QVERIFY(!m_verifier.check(dll.first(dll.size() - 100)).valid); // truncated
        QVERIFY(!m_verifier.check(dll + QByteArray(16, '\0')).valid);   // unsigned data appended

        // A changed byte inside the signature itself.
        QByteArray badSignature = dll;
        const qsizetype inSignature = layout->certificateTableOffset + layout->certificateTableSize / 2;
        badSignature[inSignature] = char(badSignature[inSignature] ^ 1);
        QVERIFY(!m_verifier.check(badSignature).valid);
    }

    // Without the vendors' roots, the same files aren't trusted.
    void untrustedRoot()
    {
        const QByteArray dll = realDll(u"dlssg-310.9.1-rel.dll"_s);
        if (dll.isEmpty())
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");
        AuthenticodeVerifier noRoots(QByteArray{});
        const SignatureCheck check = noRoots.check(dll);
        QVERIFY(!check.valid);
        QVERIFY(!check.error.isEmpty());
    }

    void unsignedFiles()
    {
        QVERIFY(!m_verifier.check(test::makePe(test::ver(1, 0, 0, 0))).valid);
        QVERIFY(!m_verifier.check(QByteArray()).valid);
        QVERIFY(!m_verifier.check(QByteArray("MZ")).valid);
    }

    // NVIDIA's development builds are built in a "*_develop" folder; the
    // version strings are the same as the release build's (spec 05 S4.4).
    void debugPath()
    {
        const QByteArray rel = realDll(u"dlssg-310.9.1-rel.dll"_s);
        const QByteArray dev = realDll(u"dlssg-310.9.1-dev.dll"_s);
        if (rel.isEmpty() || dev.isEmpty())
            QSKIP("real DLLs not present; run tests/fetch-real-dlls.sh");
        QVERIFY(readPeDebugPath(rel).contains(u"wddm_amd64_release"_s));
        QVERIFY(readPeDebugPath(dev).contains(u"wddm_amd64_develop"_s));
        QVERIFY(readPeDebugPath(test::makePe(test::ver(1, 0, 0, 0))).isEmpty());
        // The same test the scan uses for game files (spec 07 U7).
        QVERIFY(!isDevelopmentBuild(rel));
        QVERIFY(isDevelopmentBuild(dev));
        QVERIFY(isDevelopmentBuild(test::makeDevelopmentPe(test::ver(1, 0, 0, 0))));
        QVERIFY(isDevelopmentBuildFile(test::fixturesDir() + u"/real-dlls/dlssg-310.9.1-dev.dll"_s));
        QVERIFY(!isDevelopmentBuildFile(test::fixturesDir() + u"/real-dlls/dlssg-310.9.1-rel.dll"_s));
        // Darktide's DLSS FG is NVIDIA's development build (spec 07 facts).
        const QString darktide = test::fixturesDir() + u"/real-dlls/dlssg-darktide.dll"_s;
        if (QFile::exists(darktide)) {
            bool development = false;
            QCOMPARE(readPeVersionFile(darktide, &development).version, test::ver(310, 9, 1, 0));
            QVERIFY(development);
        }
    }
};

QTEST_GUILESS_MAIN(TestAuthenticode)
#include "tst_authenticode.moc"
