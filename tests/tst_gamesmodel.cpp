// The Games table model and proxy (spec 04 items 5-8, verification 1-2).

#include "GamesModel.h"
#include "Scan.h"
#include "TestSupport.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

const QStringList &cols() { return Catalogue::columns(); }
int col(const QString &name) { return GamesModel::libraryColumn(int(cols().indexOf(name))); }

} // namespace

class TestGamesModel : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_dir;
    QList<ScannedGame> m_games;

    ScannedGame scan(const QString &name)
    {
        Game g;
        g.name = name;
        g.folder = QFileInfo(m_dir.filePath(name)).canonicalFilePath();
        return ScannedGame{g, LibraryScanner(Catalogue::builtIn(), nullptr).scan(g.folder)};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        // Two folders (Darktide-like), one folder, a 3.x DLSS to sort against 310.x, and no library.
        test::writeDll(m_dir.filePath(u"Delta/binaries/nvngx_dlss.dll"_s), ver(310, 2, 0, 0));
        test::writeDll(m_dir.filePath(u"Delta/binaries/plugins/nvngx_dlss.dll"_s), ver(310, 10, 0, 0));
        test::writeDll(m_dir.filePath(u"Delta/binaries/plugins/nvngx_dlssg.dll"_s), ver(310, 9, 1, 0));
        test::writeDll(m_dir.filePath(u"Alpha/nvngx_dlss.dll"_s), ver(310, 9, 1, 0));
        test::writeDll(m_dir.filePath(u"Alpha/libxess.dll"_s), ver(2, 0, 2, 68));
        test::writeDll(m_dir.filePath(u"Echo/nvngx_dlss.dll"_s), ver(3, 7, 20, 0));
        test::writeFile(m_dir.filePath(u"Bravo/bravo.exe"_s), "MZ");
        for (const QString &n : {u"Delta"_s, u"Alpha"_s, u"Echo"_s, u"Bravo"_s})
            m_games << scan(n);
    }

    // Item 5, 6 (verification 1): rows, folder lines, highest version, empty cells.
    void rows()
    {
        GamesModel model;
        model.setGames(m_games, true);
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(model.columnCount(), 2 + int(cols().size()) + 1);

        const QModelIndex delta = model.index(0, 0);
        QCOMPARE(delta.data().toString(), u"Delta"_s);
        QCOMPARE(model.rowCount(delta), 2); // one line per folder
        QCOMPARE(model.index(0, 0, delta).data().toString(), u"binaries"_s);
        QCOMPARE(model.index(1, 0, delta).data().toString(), u"binaries/plugins"_s);
        QCOMPARE(model.index(0, col(u"DLSS"_s), delta).data().toString(), u"310.2.0"_s);
        QCOMPARE(model.index(1, col(u"DLSS"_s), delta).data().toString(), u"310.10.0"_s);
        QCOMPARE(model.index(0, col(u"DLSS"_s)).data().toString(), u"310.10.0"_s); // highest on the game row
        QCOMPARE(model.index(0, col(u"DLSS FG"_s)).data().toString(), u"310.9.1"_s);
        QVERIFY(!model.index(0, col(u"XeSS"_s)).data().isValid());
        QCOMPARE(model.parent(model.index(1, 0, delta)), delta);
        QCOMPARE(model.game(model.index(1, 3, delta))->game.name, u"Delta"_s);

        const QModelIndex alpha = model.index(1, 0);
        QCOMPARE(model.rowCount(alpha), 0); // one folder: no child lines
        QCOMPARE(model.index(1, col(u"XeSS"_s)).data().toString(), u"2.0.2"_s); // short form (spec 03 L4)
        QCOMPARE(model.index(1, GamesModel::LauncherColumn).data().toString(), u"Steam"_s);
        QVERIFY(!model.index(3, col(u"DLSS"_s)).data().isValid()); // Bravo: none
        QCOMPARE(model.gamesWithLibraries(), 3);
    }

    // Item 6: original in the tooltip, version that went down in the warning colour.
    void cellDetails()
    {
        QList<ScannedGame> games = m_games;
        LibraryFile &f = games[1].libraries.files[1]; // Alpha's DLSS (files sort by path)
        QCOMPARE(f.entry->column, u"DLSS"_s);
        f.original = ver(310, 1, 0, 0);
        f.originalSource = u"DLSS Updater backup"_s;
        GamesModel model;
        model.setGames(games, true);
        QVERIFY(model.index(1, col(u"DLSS"_s)).data(Qt::ToolTipRole).toString().contains(u"Original: 310.1.0, from DLSS Updater's backup"_s));
        QVERIFY(!model.index(1, col(u"DLSS"_s)).data(Qt::ForegroundRole).isValid());
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), QString());

        games[1].libraries.files[1].wentDownFrom = ver(310, 9, 2, 0);
        games[1].game.installState = InstallState::Installed;
        model.setGames(games, true);
        QVERIFY(model.index(1, col(u"DLSS"_s)).data(Qt::ForegroundRole).isValid());
        QVERIFY(model.index(1, col(u"DLSS"_s)).data(Qt::ToolTipRole).toString().contains(u"Went down from 310.9.2"_s));
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), u"Version went down"_s);

        // Install state comes first, but only when it is current (spec 02 R9).
        games[1].game.installState = InstallState::Busy;
        model.setGames(games, true);
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), u"Installing or updating"_s);
        model.setGames(games, false);
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), u"Version went down"_s);
        games[1].game.installState = InstallState::UpdatePending;
        model.setGames(games, true);
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), u"Update pending"_s);
        model.setGames(games, false);
        QCOMPARE(model.index(1, GamesModel::statusColumn()).data().toString(), u"Version went down"_s);
    }

    // Spec 06 V1: six library columns, no FSR FG; the FSR cell shows the
    // upscaler, with the SDK 2.x frame generation in its tooltip.
    void fsrFrameGeneration()
    {
        QCOMPARE(cols(), (QStringList{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s, u"FSR"_s, u"XeSS"_s, u"XeSS FG"_s}));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        test::writeDll(dir.filePath(u"Fox/amd_fidelityfx_upscaler_dx12.dll"_s), ver(4, 0, 2, 0));
        test::writeDll(dir.filePath(u"Fox/amd_fidelityfx_framegeneration_dx12.dll"_s), ver(3, 1, 4, 0));
        test::writeDll(dir.filePath(u"Fox/amd_fidelityfx_loader_dx12.dll"_s), ver(1, 0, 0, 0));
        Game g;
        g.name = u"Fox"_s;
        g.folder = QFileInfo(dir.filePath(u"Fox"_s)).canonicalFilePath();
        GamesModel model;
        model.setGames({ScannedGame{g, LibraryScanner(Catalogue::builtIn(), nullptr).scan(g.folder)}}, true);
        QCOMPARE(model.columnCount(), 2 + 6 + 1);
        QCOMPARE(model.headerData(col(u"FSR"_s), Qt::Horizontal, Qt::DisplayRole).toString(), u"FSR"_s);
        QCOMPARE(model.headerData(col(u"XeSS"_s), Qt::Horizontal, Qt::DisplayRole).toString(), u"XeSS"_s);
        QCOMPARE(model.index(0, col(u"FSR"_s)).data().toString(), u"4.0.2"_s);
        const QString tip = model.index(0, col(u"FSR"_s)).data(Qt::ToolTipRole).toString();
        QVERIFY2(tip.contains(u"Frame generation: 3.1.4"_s), qPrintable(tip));
        QVERIFY(!tip.contains(u"1.0.0"_s)); // the loader isn't listed
        // FSR 3.1's single file: no separate frame generation line.
        QVERIFY(!model.index(0, col(u"XeSS"_s)).data(Qt::ToolTipRole).isValid());
    }

    // Items 5, 7, 8 (verification 2): only games with libraries, name filter, numeric version sort.
    void proxy()
    {
        GamesModel model;
        model.setGames(m_games, true);
        GamesProxy proxy;
        proxy.setSourceModel(&model);
        auto names = [&] {
            QStringList out;
            for (int r = 0; r < proxy.rowCount(); ++r)
                out << proxy.index(r, 0).data().toString();
            return out;
        };
        proxy.sort(GamesModel::GameColumn, Qt::AscendingOrder);
        QCOMPARE(names(), (QStringList{u"Alpha"_s, u"Delta"_s, u"Echo"_s})); // Bravo has no library
        QCOMPARE(proxy.rowCount(proxy.index(1, 0)), 2);                       // Delta's folder lines stay

        // Numerically: 3.7.20 < 310.9.1 < 310.10.0 (as text 310.10 would come first); empty last both ways.
        proxy.sort(col(u"DLSS"_s), Qt::AscendingOrder);
        QCOMPARE(names(), (QStringList{u"Echo"_s, u"Alpha"_s, u"Delta"_s}));
        proxy.sort(col(u"DLSS"_s), Qt::DescendingOrder);
        QCOMPARE(names(), (QStringList{u"Delta"_s, u"Alpha"_s, u"Echo"_s}));

        proxy.setNameFilter(u"ELT"_s); // case-insensitive
        QCOMPARE(names(), QStringList{u"Delta"_s});
        proxy.setNameFilter({});
        QCOMPARE(proxy.rowCount(), 3);
    }
};

QTEST_MAIN(TestGamesModel)
#include "tst_gamesmodel.moc"
