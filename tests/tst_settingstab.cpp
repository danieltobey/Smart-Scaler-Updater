// The Settings tab's Restore all games to original upscaler versions button
// (spec 06 V11, item 12): one confirmation naming how many games change.

#include "AppSettings.h"
#include "SettingsTab.h"

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace Qt::StringLiterals;
using namespace ssu;

class TestSettingsTab : public QObject {
    Q_OBJECT
private:
    QTemporaryDir m_dir;

    // Presses the restore button and answers the dialog it opens with the
    // button whose text is `answer`. Returns the dialog's text.
    QString press(SettingsTab &tab, const QString &answer)
    {
        QString text;
        bool seen = false;
        QTimer::singleShot(0, this, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            seen = true;
            text = box->text();
            for (QAbstractButton *b : box->buttons()) {
                if (b->text().remove(u'&') == answer) {
                    b->click();
                    return;
                }
            }
            QFAIL(qPrintable(u"no button "_s + answer));
        });
        tab.restoreButton()->click();
        [&] { QVERIFY(seen); }();
        return text;
    }

private Q_SLOTS:
    void restoreAll()
    {
        AppSettings settings(m_dir.filePath(u"settings.ini"_s));
        SettingsTab tab(&settings);
        QCOMPARE(tab.restoreButton()->text(), u"Restore all games to original upscaler versions"_s);
        QSignalSpy requested(&tab, &SettingsTab::restoreAllRequested);

        // No counter, or nothing changed: a message, no request.
        QCOMPARE(press(tab, u"OK"_s), u"Every game already has its original upscaler files."_s);
        int games = 0;
        tab.setRestoreCounter([&] { return games; });
        press(tab, u"OK"_s);
        QCOMPARE(requested.count(), 0);

        games = 1;
        QCOMPARE(press(tab, u"Cancel"_s), u"1 game will get its original upscaler files back."_s);
        QCOMPARE(requested.count(), 0);
        QCOMPARE(press(tab, u"Restore"_s), u"1 game will get its original upscaler files back."_s);
        QCOMPARE(requested.count(), 1);

        games = 14;
        QCOMPARE(press(tab, u"Restore"_s), u"14 games will get their original upscaler files back."_s);
        QCOMPARE(requested.count(), 2);
    }
};

QTEST_MAIN(TestSettingsTab)
#include "tst_settingstab.moc"
