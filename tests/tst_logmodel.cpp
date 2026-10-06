// The log model and its message handler (spec 04 items 13-17, verification 3).

#include "Log.h"
#include "LogModel.h"
#include "TestSupport.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace ssu;

Q_LOGGING_CATEGORY(lcOther, "other.thing")

class TestLogModel : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // Items 13, 15: core messages reach the model with type, source and Important flag.
    void handler()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"log.jsonl"_s);
        LogModel model(path);
        installLogHandler(&model);
        QSignalSpy added(&model, &LogModel::entryAdded);

        qCInfo(lcDiscovery) << "found things";
        {
            const LogScope scope(u"Darktide"_s, u"/games/Darktide"_s);
            qCWarning(lcLibraries) << "Unknown version";
            const LogScope important(LogScope::Important);
            qCWarning(lcLibraries) << "Version went down";
        }
        qCDebug(lcDiscovery) << "debug is not shown";
        qCWarning(lcOther) << "not SSU's";
        qCCritical(lcApp) << "broken";
        QTRY_COMPARE(added.count(), 4);

        const QList<LogEntry> &e = model.entries();
        QCOMPARE(e[0].type, LogType::Info);
        QCOMPARE(e[0].source, u"Scan"_s);
        QCOMPARE(e[1].type, LogType::Warning);
        QCOMPARE(e[1].source, u"Darktide"_s);
        QCOMPARE(e[1].gameFolder, u"/games/Darktide"_s);
        QVERIFY(!e[1].important);
        QCOMPARE(e[2].source, u"Darktide"_s); // the inner scope keeps the game
        QVERIFY(e[2].important);
        QCOMPARE(e[3].type, LogType::Error);
        QCOMPARE(e[3].source, u"SSU"_s);
        QVERIFY(e[3].important); // errors always are

        // Newest first in the table.
        QCOMPARE(model.index(0, LogModel::Message).data().toString(), u"broken"_s);
        QCOMPARE(model.index(3, LogModel::Source).data().toString(), u"Scan"_s);
        QCOMPARE(model.importantEntries().size(), 2);

        model.dismiss(e[2].id);
        QCOMPARE(model.importantEntries().size(), 1);
        installLogHandler(nullptr);

        // Item 17: kept on disk, dismissal included.
        LogModel reloaded(path);
        QCOMPARE(reloaded.entries().size(), 4);
        QCOMPARE(reloaded.entries()[1].source, u"Darktide"_s);
        QCOMPARE(reloaded.importantEntries().size(), 1);
        QCOMPARE(reloaded.importantEntries()[0].text, u"broken"_s);
    }

    // Item 17: entries older than 30 days are dropped on load.
    void keptThirtyDays()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"log.jsonl"_s);
        auto line = [](const QDateTime &t, const char *text) {
            return u"{\"time\":\"%1\",\"type\":2,\"source\":\"Scan\",\"text\":\"%2\"}\n"_s
                .arg(t.toString(Qt::ISODateWithMs), QLatin1StringView(text))
                .toUtf8();
        };
        const QDateTime now = QDateTime::currentDateTime();
        test::writeFile(path, line(now.addDays(-31), "old") + line(now.addDays(-29), "recent") + "garbage\n"
                                  + line(now, "now"));
        LogModel model(path);
        QCOMPARE(model.entries().size(), 2);
        QCOMPARE(model.entries()[0].text, u"recent"_s);
        // The file itself was trimmed.
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll().count('\n'), 2);
    }
};

QTEST_GUILESS_MAIN(TestLogModel)
#include "tst_logmodel.moc"
