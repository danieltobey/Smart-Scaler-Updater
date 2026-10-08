#include "SteamRunning.h"

#include <QFile>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// Steam writes this line each time it starts.
constexpr QLatin1StringView kSteamStart("] Client version: ");

// A Steam app ID from the log. Non-Steam shortcuts show up as a 64-bit game
// ID when they start ((app ID << 32) | 0x02000000) and as the app ID read as
// a signed 32-bit number when they stop; both become the unsigned app ID,
// which is what SSU keeps as their store ID.
QString appIdFrom(QStringView text)
{
    bool ok = false;
    if (text.startsWith(u'-')) {
        const qint64 id = text.toLongLong(&ok);
        if (!ok || id < -0x80000000LL)
            return {};
        return QString::number(quint32(qint32(id)));
    }
    const quint64 id = text.toULongLong(&ok);
    if (!ok)
        return {};
    return QString::number(id > 0xffffffffULL ? id >> 32 : id);
}

// The part of the text after the last Steam start, or all of it.
QStringView sinceSteamStarted(QStringView text)
{
    const qsizetype start = text.lastIndexOf(kSteamStart);
    if (start < 0)
        return text;
    const qsizetype lineStart = text.lastIndexOf(u'\n', start) + 1;
    return text.sliced(lineStart);
}

} // namespace

QSet<QString> parseSteamRunning(const QString &logText)
{
    // "[2026-10-07 20:07:57] AppID 2806050 adding PID 51472 as a tracked process ..."
    // "[2026-10-07 20:08:58] Remove 2806050 from running list"
    QSet<QString> running;
    for (QStringView line : sinceSteamStarted(logText).tokenize(u'\n')) {
        const qsizetype close = line.indexOf(u"] ");
        if (close < 0)
            continue;
        line = line.sliced(close + 2).trimmed();
        if (line.startsWith(u"AppID ") && line.contains(u" as a tracked process")) {
            const QStringView rest = line.sliced(6);
            const qsizetype space = rest.indexOf(u' ');
            if (space > 0 && rest.sliced(space).startsWith(u" adding PID ")) {
                const QString id = appIdFrom(rest.first(space));
                if (!id.isEmpty())
                    running.insert(id);
            }
        } else if (line.startsWith(u"Remove ") && line.endsWith(u" from running list")) {
            const QString id = appIdFrom(line.sliced(7).chopped(18));
            if (!id.isEmpty())
                running.remove(id);
        }
    }
    return running;
}

QSet<QString> readSteamRunning(const QString &steamRoot)
{
    QFile file(steamRoot + u"/logs/gameprocess_log.txt"_s);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // The log only grows (30 000 lines after a few months), so read back from
    // the end until the last Steam start is in view.
    const qint64 size = file.size();
    qint64 chunk = 256 * 1024;
    QByteArray tail;
    for (;;) {
        const qint64 from = std::max<qint64>(0, size - chunk);
        if (!file.seek(from))
            return {};
        tail = file.read(size - from);
        if (from == 0 || tail.lastIndexOf(QByteArrayView(kSteamStart.data(), kSteamStart.size())) >= 0)
            break;
        chunk *= 4;
    }
    return parseSteamRunning(QString::fromUtf8(tail));
}

} // namespace ssu
