// The game panel's version selectors (spec 06 V1-V5, item 1, 6), and what it
// says about Upgrade games (spec 07 U3a, U4, U5, U7).

#include "GamePanel.h"
#include "TestSupport.h"
#include "UpgradeController.h"
#include "VersionSelector.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QLocale>
#include <QTest>
#include <QToolButton>

using namespace Qt::StringLiterals;
using namespace ssu;
using test::ver;

namespace {

SelectorEntry entry(SelectorEntry::Kind kind, std::optional<Version> version, bool downloaded = false,
                    bool original = false, const QString &note = {}, Rating rating = Rating::None)
{
    SelectorEntry e;
    e.kind = kind;
    e.version = version;
    e.downloaded = downloaded;
    e.original = original || kind == SelectorEntry::Original;
    e.note = note;
    e.rating = rating;
    if (kind == SelectorEntry::Release)
        e.date = QDate(QDate::currentDate().year(), 9, 8);
    return e;
}

// DLSS with original 310.7.128 (not a vendor release): Latest, two releases, Original.
SelectorRow dlssRow()
{
    SelectorRow row;
    row.selector = u"DLSS"_s;
    row.entries = {entry(SelectorEntry::Latest, ver(310, 9, 1, 0), true, false, u"Smooth"_s, Rating::Up),
                   entry(SelectorEntry::Release, ver(310, 9, 1, 0), true, false, u"Smooth"_s, Rating::Up),
                   entry(SelectorEntry::Release, ver(310, 7, 0, 0), false, false, {}, Rating::Down),
                   entry(SelectorEntry::Original, ver(310, 7, 128, 0))};
    return row;
}

// XeSS FG whose original is also a vendor release.
SelectorRow xessRow()
{
    SelectorRow row;
    row.selector = u"XeSS FG"_s;
    row.entries = {entry(SelectorEntry::Latest, ver(2, 1, 0, 5)),
                   entry(SelectorEntry::Release, ver(2, 1, 0, 5), true),
                   entry(SelectorEntry::Release, ver(2, 0, 2, 68), false, true)};
    return row;
}

} // namespace

class TestGamePanel : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // Item 1, V2: labels, marks, the current entry.
    void labelsAndMarks()
    {
        GamePanel panel;
        QSignalSpy picks(&panel, &GamePanel::choiceRequested);
        SelectorRow dlss = dlssRow();
        dlss.current = 3;
        panel.setSelectors({dlss, xessRow()});
        QCOMPARE(panel.selectors().size(), 2);
        QVERIFY(!panel.selectors().first()->isHidden());

        QComboBox *combo = panel.selector(u"DLSS"_s)->combo();
        QCOMPARE(combo->count(), 4);
        const QString date = QLocale().toString(QDate(QDate::currentDate().year(), 9, 8), u"MMM d"_s);
        QCOMPARE(combo->itemText(0), u"Latest (310.9.1)"_s);
        QCOMPARE(combo->itemText(1), u"310.9.1 (%1)"_s.arg(date));
        QCOMPARE(combo->itemText(3), u"Original (310.7.128)"_s);
        QCOMPARE(combo->currentIndex(), 3);
        QVERIFY(combo->itemData(1, VersionSelector::DownloadedRole).toBool());
        QVERIFY(!combo->itemData(2, VersionSelector::DownloadedRole).toBool());
        QVERIFY(combo->itemData(3, VersionSelector::OriginalRole).toBool());
        QCOMPARE(combo->itemData(1, VersionSelector::NoteRole).toString(), u"Smooth"_s);
        QCOMPARE(Rating(combo->itemData(2, VersionSelector::RatingRole).toInt()), Rating::Down);
        QVERIFY(combo->itemData(1, Qt::ToolTipRole).toString().contains(u"Note: Smooth"_s));

        // XeSS: the fourth number is a build number; the original release carries both marks.
        QComboBox *xess = panel.selector(u"XeSS FG"_s)->combo();
        QVERIFY(xess->itemText(2).startsWith(u"2.0.2 ("_s));
        QVERIFY(xess->itemData(2, VersionSelector::OriginalRole).toBool());

        // Other years show the year; Latest and Original without a version show no number.
        SelectorEntry old = entry(SelectorEntry::Release, ver(2, 2, 16, 0));
        old.date = QDate(2021, 7, 1);
        QVERIFY(VersionSelector::entryLabel(old, false).endsWith(u"2021)"_s));
        QCOMPARE(VersionSelector::entryLabel(entry(SelectorEntry::Latest, std::nullopt), false), u"Latest"_s);
        QCOMPARE(VersionSelector::entryLabel(entry(SelectorEntry::Original, std::nullopt), false), u"Original"_s);
        SelectorEntry dated = entry(SelectorEntry::Original, ver(310, 7, 128, 0));
        dated.date = QDate(QDate::currentDate().year(), 6, 12);
        QCOMPARE(VersionSelector::entryLabel(dated, false),
                 u"Original (310.7.128, %1)"_s.arg(QLocale().toString(dated.date, u"MMM d"_s)));
        QCOMPARE(picks.count(), 0); // setting rows isn't a pick
    }

    // V3: picking emits the entry's choice; a release that is also the original picks Original.
    void picking()
    {
        GamePanel panel;
        panel.setSelectors({dlssRow(), xessRow()});
        QSignalSpy picks(&panel, &GamePanel::choiceRequested);
        QComboBox *combo = panel.selector(u"DLSS"_s)->combo();

        combo->setCurrentIndex(2);
        Q_EMIT combo->activated(2);
        QCOMPARE(picks.count(), 1);
        QCOMPARE(picks.at(0).at(0).toString(), u"DLSS"_s);
        QCOMPARE(picks.at(0).at(1).value<VersionChoice>(), VersionChoice::specific(ver(310, 7, 0, 0)));
        // The new entry's note and rating show at once.
        QVERIFY(panel.selector(u"DLSS"_s)->thumbDown()->isChecked());
        QVERIFY(panel.selector(u"DLSS"_s)->note()->text().isEmpty());

        combo->setCurrentIndex(3);
        Q_EMIT combo->activated(3);
        QCOMPARE(picks.at(1).at(1).value<VersionChoice>(), VersionChoice::original());
        combo->setCurrentIndex(0);
        Q_EMIT combo->activated(0);
        QCOMPARE(picks.at(2).at(1).value<VersionChoice>(), VersionChoice::latest());
        Q_EMIT combo->activated(0); // the same entry again: nothing to do
        QCOMPARE(picks.count(), 3);

        QComboBox *xess = panel.selector(u"XeSS FG"_s)->combo();
        xess->setCurrentIndex(2);
        Q_EMIT xess->activated(2);
        QCOMPARE(picks.at(3).at(1).value<VersionChoice>(), VersionChoice::original());
    }

    // V4, V5: note and rating of the selected entry; Latest uses the version it means.
    void notesAndRatings()
    {
        GamePanel panel;
        panel.setSelectors({dlssRow()});
        VersionSelector *s = panel.selector(u"DLSS"_s);
        QSignalSpy notes(&panel, &GamePanel::noteEdited);
        QSignalSpy ratings(&panel, &GamePanel::ratingChanged);
        QCOMPARE(s->note()->text(), u"Smooth"_s);
        QVERIFY(s->thumbUp()->isChecked());
        QVERIFY(!s->thumbDown()->isChecked());

        s->note()->setFocus();
        s->note()->selectAll();
        QTest::keyClicks(s->note(), u"Ghosting"_s);
        QCOMPARE(notes.count(), 8);
        QCOMPARE(notes.last().at(1).value<Version>(), ver(310, 9, 1, 0));
        QCOMPARE(notes.last().at(2).toString(), u"Ghosting"_s);
        // Latest and the 310.9.1 release share the note.
        QCOMPARE(s->combo()->itemData(1, VersionSelector::NoteRole).toString(), u"Ghosting"_s);

        // Down excludes up; clicking it again clears the rating.
        s->thumbDown()->click();
        QVERIFY(!s->thumbUp()->isChecked());
        QCOMPARE(ratings.last().at(1).value<Version>(), ver(310, 9, 1, 0));
        QCOMPARE(ratings.last().at(2).value<Rating>(), Rating::Down);
        QCOMPARE(Rating(s->combo()->itemData(1, VersionSelector::RatingRole).toInt()), Rating::Down);
        s->thumbDown()->click();
        QCOMPARE(ratings.last().at(2).value<Rating>(), Rating::None);
        QVERIFY(!s->thumbUp()->isChecked() && !s->thumbDown()->isChecked());
    }

    // No version (an unknown original): nothing to note or rate. Busy disables the row; status shows.
    void enabledAndStatus()
    {
        GamePanel panel;
        panel.show();
        SelectorRow row;
        row.selector = u"FSR"_s;
        row.entries = {entry(SelectorEntry::Latest, std::nullopt), entry(SelectorEntry::Original, std::nullopt)};
        panel.setSelectors({row});
        VersionSelector *s = panel.selector(u"FSR"_s);
        QVERIFY(s->combo()->isEnabled());
        QVERIFY(!s->note()->isEnabled());
        QVERIFY(!s->thumbUp()->isEnabled());
        QVERIFY(s->status()->isHidden());

        SelectorRow busy = dlssRow();
        busy.busy = true;
        busy.status = u"Downloading 310.7.0…"_s;
        panel.setSelectors({busy});
        s = panel.selector(u"DLSS"_s);
        QVERIFY(!s->combo()->isEnabled());
        QVERIFY(!s->note()->isEnabled());
        QVERIFY(!s->status()->isHidden());
        QCOMPARE(s->status()->text(), u"Downloading 310.7.0…"_s);

        busy.busy = false;
        busy.status.clear();
        panel.setSelectors({busy});
        QVERIFY(s->combo()->isEnabled() && s->note()->isEnabled());
        QVERIFY(s->status()->isHidden());
    }

    // Resent rows update in place: the typed note and focus stay.
    void inPlaceUpdate()
    {
        GamePanel panel;
        panel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&panel));
        panel.activateWindow();
        panel.setSelectors({dlssRow()});
        VersionSelector *s = panel.selector(u"DLSS"_s);
        QComboBox *combo = s->combo();
        s->note()->setFocus();
        s->note()->selectAll();
        QTest::keyClicks(s->note(), u"Typing"_s);

        SelectorRow resent = dlssRow(); // still the old note: it predates the keystrokes
        resent.status = u"Waiting until Steam has finished updating the game"_s;
        panel.setSelectors({resent});
        QCOMPARE(panel.selector(u"DLSS"_s), s);
        QCOMPARE(s->combo(), combo);
        QCOMPARE(s->note()->text(), u"Typing"_s);
        QVERIFY(s->note()->hasFocus());
        QCOMPARE(combo->itemData(1, VersionSelector::NoteRole).toString(), u"Typing"_s);
        QVERIFY(!s->status()->isHidden());

        // A reverted pick moves the selection back and shows that entry's note.
        resent.current = 2;
        panel.setSelectors({resent});
        QCOMPARE(combo->currentIndex(), 2);
        QVERIFY(s->note()->text().isEmpty());

        // A different set of selectors rebuilds.
        panel.setSelectors({xessRow()});
        QCOMPARE(panel.selectors().size(), 1);
        QVERIFY(panel.selector(u"DLSS"_s) == nullptr);
    }

    // Spec 07 U4: the anti-cheat line above the selectors, with Upgrade anyway.
    void antiCheatNotice()
    {
        GamePanel panel;
        panel.show();
        QSignalSpy toggled(&panel, &GamePanel::upgradeAnywayToggled);
        panel.setSelectors({dlssRow()});
        QVERIFY(!panel.antiCheatLabel()->isVisible()); // none until told
        panel.setAntiCheat({u"Easy Anti-Cheat"_s}, false);
        QVERIFY(panel.antiCheatLabel()->isVisible());
        QCOMPARE(panel.antiCheatLabel()->text(),
                 u"Not upgraded automatically: Easy Anti-Cheat. Upgrading may stop the game working online or get the "
                 "account banned."_s);
        QCOMPARE(panel.upgradeAnywayBox()->text(), u"Upgrade anyway"_s);
        QVERIFY(panel.upgradeAnywayBox()->isVisible());
        QVERIFY(!panel.upgradeAnywayBox()->isChecked());
        // Above the selectors.
        QVERIFY(panel.antiCheatLabel()->mapTo(&panel, QPoint()).y()
                < panel.selector(u"DLSS"_s)->mapTo(&panel, QPoint()).y());

        panel.upgradeAnywayBox()->click();
        QCOMPARE(toggled.count(), 1);
        QCOMPARE(toggled.first().first().toBool(), true);
        panel.upgradeAnywayBox()->click();
        QCOMPARE(toggled.last().first().toBool(), false);

        // Ticked by SSU (already upgraded when the anti-cheat was found): simply ticked, no signal.
        panel.setAntiCheat({u"BattlEye"_s, u"Easy Anti-Cheat"_s}, true);
        QVERIFY(panel.upgradeAnywayBox()->isChecked());
        QVERIFY(panel.antiCheatLabel()->text().startsWith(u"Not upgraded automatically: BattlEye, Easy Anti-Cheat. "_s));
        QCOMPARE(toggled.count(), 2);

        // Another game: gone until told again.
        Game g;
        g.name = u"Other"_s;
        g.folder = u"/nonexistent"_s;
        panel.showGame(ScannedGame{g, {}}, true);
        panel.setSelectors({dlssRow()});
        QVERIFY(!panel.antiCheatLabel()->isVisible());
        panel.setAntiCheat({}, false);
        QVERIFY(!panel.upgradeAnywayBox()->isVisible());
    }

    // Spec 07 U3a, U5: notes under the selectors they're about.
    void selectorNotes()
    {
        GamePanel panel;
        panel.show();
        SelectorRow dlss = dlssRow();
        dlss.notes = {u"Not upgraded: no NVIDIA graphics card"_s, u"PROTON_DLSS_UPGRADE has no effect on Valve's Proton."_s};
        panel.setSelectors({dlss, xessRow()});
        QLabel *notes = panel.selector(u"DLSS"_s)->notes();
        QVERIFY(notes->isVisible());
        QCOMPARE(notes->text(),
                 u"Not upgraded: no NVIDIA graphics card\nPROTON_DLSS_UPGRADE has no effect on Valve's Proton."_s);
        QVERIFY(!panel.selector(u"XeSS FG"_s)->notes()->isVisible());
        dlss.notes.clear();
        panel.setSelectors({dlss, xessRow()});
        QVERIFY(!notes->isVisible());
    }

    // Spec 07 U3a, U5: which selectors get which notes.
    void upgradeNotes()
    {
        Game g;
        g.name = u"Game"_s;
        g.launcher = Launcher::Steam;
        g.storeId = u"100"_s;
        g.folder = u"/nonexistent"_s;
        const ScannedGame game{g, {}};
        SelectorRow dlss = dlssRow(); // on Latest
        SelectorRow fg = dlssRow();
        fg.selector = u"DLSS FG"_s;
        fg.current = 2; // locked: not the task's business
        SelectorRow rr = dlssRow();
        rr.selector = u"DLSS RR"_s;
        SelectorRow fsr = dlssRow();
        fsr.selector = u"FSR"_s;
        const QList<SelectorRow> base{dlss, fg, rr, fsr};
        const auto notesOf = [](const QList<SelectorRow> &rows) {
            QList<QStringList> out;
            for (const SelectorRow &r : rows)
                out << r.notes;
            return out;
        };

        // An AMD card only: DLSS's selectors on Latest say why.
        QList<SelectorRow> rows = base;
        addUpgradeNotes(rows, game, GpuVendors{.amd = true}, {});
        const QString noNvidia = u"Not upgraded: no NVIDIA graphics card"_s;
        QCOMPARE(notesOf(rows), (QList<QStringList>{{noNvidia}, {}, {noNvidia}, {}}));
        // An NVIDIA card, or no card readable: nothing skipped.
        for (const GpuVendors &gpus : {GpuVendors{.nvidia = true, .amd = true}, GpuVendors{}}) {
            rows = base;
            addUpgradeNotes(rows, game, gpus, {});
            QCOMPARE(notesOf(rows), (QList<QStringList>{{}, {}, {}, {}}));
        }

        // Launch options that replace DLSS: on Valve's Proton they do nothing.
        const QHash<QString, QString> options{{u"100"_s, u"PROTON_DLSS_UPGRADE=1 %command%"_s}};
        rows = base;
        addUpgradeNotes(rows, game, GpuVendors{.nvidia = true}, options);
        QCOMPARE(rows.at(0).notes, QStringList{u"PROTON_DLSS_UPGRADE has no effect on Valve's Proton."_s});
        QVERIFY(rows.at(3).notes.isEmpty());
        // On GE-Proton they replace it.
        ScannedGame ge = game;
        ge.game.compatTool = u"GE-Proton10-34"_s;
        rows = base;
        addUpgradeNotes(rows, ge, GpuVendors{.nvidia = true}, options);
        QCOMPARE(rows.at(0).notes, QStringList{u"Proton replaces DLSS when the game starts (PROTON_DLSS_UPGRADE); this "
                                               "choice has no effect while that option is set."_s});
        // Only Steam games have them.
        ScannedGame heroic = game;
        heroic.game.launcher = Launcher::Heroic;
        rows = base;
        addUpgradeNotes(rows, heroic, GpuVendors{.nvidia = true}, options);
        QCOMPARE(notesOf(rows), (QList<QStringList>{{}, {}, {}, {}}));
    }

    // Spec 07 U7: the file list marks development builds.
    void developmentBuildMark()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        test::writeDll(dir.filePath(u"Game/nvngx_dlss.dll"_s), ver(310, 9, 1, 0));
        test::writeDll(dir.filePath(u"Game/nvngx_dlssg.dll"_s), ver(310, 9, 1, 0));
        Game g;
        g.name = u"Game"_s;
        g.folder = QFileInfo(dir.filePath(u"Game"_s)).canonicalFilePath();
        ScannedGame game{g, LibraryScanner(Catalogue::builtIn(), nullptr).scan(g.folder)};
        QCOMPARE(game.libraries.files.size(), 2);
        game.libraries.files[1].developmentBuild = true; // nvngx_dlssg.dll

        GamePanel panel;
        panel.showGame(game, true);
        const QTreeWidgetItem *folder = panel.files()->topLevelItem(0);
        QCOMPARE(folder->childCount(), 2);
        const QTreeWidgetItem *release = folder->child(0);
        const QTreeWidgetItem *development = folder->child(1);
        QCOMPARE(development->text(GamePanel::FileName), u"nvngx_dlssg.dll"_s);
        QCOMPARE(development->text(GamePanel::FileVersion), u"310.9.1.0 (development build)"_s);
        QCOMPARE(development->toolTip(GamePanel::FileVersion), u"Development build (shows a watermark)"_s);
        QCOMPARE(release->text(GamePanel::FileVersion), u"310.9.1.0"_s);
        QVERIFY(release->toolTip(GamePanel::FileVersion).isEmpty());
    }

    // showGame clears the selectors until the controller sends the new game's.
    void showGameClears()
    {
        GamePanel panel;
        panel.show();
        panel.setSelectors({dlssRow()});
        Game g;
        g.name = u"Test game"_s;
        g.folder = u"/nonexistent"_s;
        panel.showGame(ScannedGame{g, {}}, true);
        QVERIFY(panel.selectors().isEmpty());
        bool versionsVisible = false;
        for (QLabel *l : panel.findChildren<QLabel *>()) {
            if (l->text() == u"Versions"_s)
                versionsVisible = l->isVisible();
        }
        QVERIFY(!versionsVisible);
    }
};

QTEST_MAIN(TestGamePanel)
#include "tst_gamepanel.moc"
