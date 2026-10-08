// Originals and the safe writer (spec 06 V6, V7, V8, V9; verification 3-5).
// Works only in temporary folders standing in for game folders (CLAUDE.md
// rule 6): never touches a real game.

#include "GameWriter.h"
#include "Originals.h"
#include "TestSupport.h"

#include <QDateTime>
#include <QTemporaryDir>
#include <QTest>

#include <filesystem>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

const QString Dll = u"bin/nvngx_dlss.dll"_s;
const QString Key = u"steam:100"_s;

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void setModified(const QString &path, const QDateTime &time)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.setFileTime(time, QFileDevice::FileModificationTime));
}

qint64 modifiedMs(const QString &path)
{
    return QFileInfo(path).lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
}

std::uintmax_t links(const QString &path)
{
    return std::filesystem::hard_link_count(path.toStdString());
}

const QDateTime OldTime = QDateTime(QDate(2024, 3, 1), QTime(12, 0), QTimeZone::UTC);

} // namespace

class TestGameWriter : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString game() const { return m_dir.filePath(u"game"_s); }
    QString store() const { return m_dir.filePath(u"store"_s); }
    QString originalsRoot() const { return m_dir.filePath(u"originals"_s); }
    QString live() const { return game() + u'/' + Dll; }

    // A game with DLSS 310.7.128 (an unpublished build) and a newer file in the "store".
    void makeGame()
    {
        test::writeDll(live(), ver(310, 7, 128, 0));
        QFile::setPermissions(live(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup);
        setModified(live(), OldTime);
        test::writeFile(store() + u"/new.dll"_s, test::makePe(ver(310, 9, 1, 0)) + QByteArray(64, 'n'));
    }

private Q_SLOTS:
    void init()
    {
        QDir(game()).removeRecursively();
        QDir(store()).removeRecursively();
        QDir(originalsRoot()).removeRecursively();
    }

    // V6, V7: the original is kept (as a link, costing no space), then replaced in one step.
    void installKeepsOriginalAsLink()
    {
        makeGame();
        const QByteArray before = readAll(live());
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QString error;
        QVERIFY2(writer.install(Key, game(), Dll, store() + u"/new.dll"_s, &error), qPrintable(error));

        QCOMPARE(readAll(live()), readAll(store() + u"/new.dll"_s));
        const auto kept = originals.find(Key, Dll);
        QVERIFY(kept);
        QCOMPARE(kept->source, u"game"_s);
        QCOMPARE(kept->version, ver(310, 7, 128, 0));
        QCOMPARE(readAll(originals.filePath(*kept)), before);
        // The game's old data now lives only in the store: one name, no copy.
        QCOMPARE(links(originals.filePath(*kept)), 1u);
        QVERIFY(!QFileInfo::exists(game() + u"/bin/.nvngx_dlss.dll.ssu-new"_s));
        QVERIFY(!kept->absent);
        QVERIFY(!originals.find(Key, Dll)->installedSha256.isEmpty());
    }

    // Before the swap the kept original is a second name for the game's file.
    void keepLinksBeforeSwap()
    {
        makeGame();
        Originals originals(originalsRoot());
        QVERIFY(originals.keep(Key, game(), Dll));
        QCOMPARE(links(live()), 2u);
    }

    // V7: Original puts back a byte-identical file with its permissions and time.
    void restoreIsExact()
    {
        makeGame();
        const QByteArray before = readAll(live());
        const auto permissions = QFile::permissions(live());
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        QString error;
        QVERIFY2(writer.restore(Key, game(), Dll, &error), qPrintable(error));
        QCOMPARE(readAll(live()), before);
        QCOMPARE(modifiedMs(live()), OldTime.toMSecsSinceEpoch());
        QCOMPARE(QFile::permissions(live()), permissions);
        QVERIFY(originals.find(Key, Dll)->installedSha256.isEmpty());
        // The restored file is a copy: the kept one stays independent.
        QCOMPARE(links(live()), 1u);
        QVERIFY(!originals.changedByOthers(Key, Dll, QFileInfo(live()).size(), modifiedMs(live())));
    }

    // V6, answer 3: a DLSS Updater backup is the original, and is never touched.
    void dlssUpdaterBackupIsOriginal()
    {
        makeGame();
        const QString backup = game() + u"/bin/nvngx_dlss.dlsss"_s;
        test::writeDll(backup, ver(310, 6, 0, 0));
        setModified(backup, OldTime);
        const QByteArray backupBytes = readAll(backup);
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        const auto kept = originals.find(Key, Dll);
        QCOMPARE(kept->source, u"DLSS Updater backup"_s);
        QCOMPARE(kept->version, ver(310, 6, 0, 0));
        QVERIFY(writer.restore(Key, game(), Dll));
        QCOMPARE(readAll(live()), backupBytes);
        QCOMPARE(readAll(backup), backupBytes);
        QCOMPARE(modifiedMs(backup), OldTime.toMSecsSinceEpoch());
    }

    // V6: a file SSU adds is recorded as absent, and Original removes it.
    void addedFileIsRemoved()
    {
        test::writeFile(store() + u"/new.dll"_s, test::makePe(ver(310, 9, 1, 0)));
        QDir().mkpath(game() + u"/bin"_s);
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        QVERIFY(originals.find(Key, Dll)->absent);
        QVERIFY(QFileInfo::exists(live()));
        QVERIFY(writer.restore(Key, game(), Dll));
        QVERIFY(!QFileInfo::exists(live()));
    }

    // B2a: on another file system the original is copied.
    void copiesWithoutHardLinks()
    {
        makeGame();
        Originals originals(originalsRoot(), false);
        QVERIFY(originals.keep(Key, game(), Dll));
        QCOMPARE(links(live()), 1u);
        QCOMPARE(readAll(originals.filePath(*originals.find(Key, Dll))), readAll(live()));
    }

    // Stored once per content, whatever game it came from.
    void storedOncePerContent()
    {
        makeGame();
        const QString other = m_dir.filePath(u"other"_s);
        QDir(other).removeRecursively();
        QDir().mkpath(other);
        QVERIFY(QFile::copy(live(), other + u"/x.dll"_s));
        Originals originals(originalsRoot());
        QVERIFY(originals.keep(Key, game(), Dll));
        QVERIFY(originals.keep(u"steam:200"_s, other, u"x.dll"_s));
        QCOMPARE(QDir(originalsRoot() + u"/files"_s).entryList(QDir::Files).size(), 1);
    }

    // V7: if the original can't be kept, the game isn't changed.
    void failedKeepChangesNothing()
    {
        makeGame();
        const QByteArray before = readAll(live());
        QDir().mkpath(originalsRoot());
        QVERIFY(QFile::setPermissions(originalsRoot(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QString error;
        QVERIFY(!writer.install(Key, game(), Dll, store() + u"/new.dll"_s, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(readAll(live()), before);
        QFile::setPermissions(originalsRoot(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    }

    // Every original is checked before use; a damaged one is never written into a game.
    void damagedOriginalIsRefused()
    {
        makeGame();
        Originals originals(originalsRoot(), false);
        GameWriter writer(originals);
        QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        const QByteArray installed = readAll(live());
        {
            QFile f(originals.filePath(*originals.find(Key, Dll)));
            QVERIFY(f.open(QIODevice::ReadWrite));
            f.seek(10);
            f.write("X");
        }
        QString error;
        QVERIFY(!writer.restore(Key, game(), Dll, &error));
        QVERIFY(error.contains(u"damaged"_s));
        QCOMPARE(readAll(live()), installed);
    }

    // V8: a game update replaces the original; the old one is released.
    void gameUpdateReplacesOriginal()
    {
        makeGame();
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        const QString oldFile = originals.filePath(*originals.find(Key, Dll));
        QVERIFY(!originals.changedByOthers(Key, Dll, QFileInfo(live()).size(), modifiedMs(live())));

        // The game update writes its own DLSS (a new file, as launchers do).
        QFile::remove(live());
        test::writeFile(live(), test::makePe(ver(310, 8, 0, 0)) + QByteArray(32, 'u'));
        QVERIFY(originals.changedByOthers(Key, Dll, QFileInfo(live()).size(), modifiedMs(live())));
        QString error;
        QVERIFY2(originals.replace(Key, game(), Dll, &error), qPrintable(error));
        const auto kept = originals.find(Key, Dll);
        QCOMPARE(kept->version, ver(310, 8, 0, 0));
        QVERIFY(kept->installedSha256.isEmpty());
        QVERIFY(!QFileInfo::exists(oldFile));
        QVERIFY(!originals.changedByOthers(Key, Dll, QFileInfo(live()).size(), modifiedMs(live())));
    }

    // V9: releasing a game deletes its originals but keeps files other games use.
    void releaseKeepsShared()
    {
        makeGame();
        const QString other = m_dir.filePath(u"other"_s);
        QDir(other).removeRecursively();
        QDir().mkpath(other);
        QVERIFY(QFile::copy(live(), other + u"/x.dll"_s));
        test::writeDll(game() + u"/bin/libxess.dll"_s, ver(1, 3, 0, 0));
        Originals originals(originalsRoot());
        QVERIFY(originals.keep(Key, game(), Dll));
        QVERIFY(originals.keep(Key, game(), u"bin/libxess.dll"_s));
        QVERIFY(originals.keep(u"steam:200"_s, other, u"x.dll"_s));
        QCOMPARE(QDir(originalsRoot() + u"/files"_s).entryList(QDir::Files).size(), 2);
        originals.release(Key);
        QVERIFY(originals.forGame(Key).isEmpty());
        QCOMPARE(QDir(originalsRoot() + u"/files"_s).entryList(QDir::Files).size(), 1);
        QVERIFY(originals.check(*originals.find(u"steam:200"_s, u"x.dll"_s)));
    }

    void persists()
    {
        makeGame();
        {
            Originals originals(originalsRoot());
            GameWriter writer(originals);
            QVERIFY(writer.install(Key, game(), Dll, store() + u"/new.dll"_s));
        }
        Originals loaded(originalsRoot());
        QVERIFY(loaded.load());
        const auto kept = loaded.find(Key, Dll);
        QVERIFY(kept);
        QCOMPARE(kept->version, ver(310, 7, 128, 0));
        QCOMPARE(kept->modified, OldTime.toMSecsSinceEpoch());
        QVERIFY(!kept->installedSha256.isEmpty());
        QVERIFY(loaded.check(*kept));
    }

    void rejectsUnsafePaths()
    {
        makeGame();
        Originals originals(originalsRoot());
        GameWriter writer(originals);
        for (const QString &bad : {u"../escape.dll"_s, u"/abs.dll"_s, u"bin/../../x.dll"_s, u""_s}) {
            QVERIFY(!writer.install(Key, game(), bad, store() + u"/new.dll"_s));
            QVERIFY(!writer.restore(Key, game(), bad));
        }
        QVERIFY(originals.forGame(Key).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGameWriter)
#include "tst_gamewriter.moc"
