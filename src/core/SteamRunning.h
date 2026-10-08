#pragma once

#include <QSet>
#include <QString>

namespace ssu {

// Spec 07 U6: the Steam app IDs Steam is running a game for, from
// <steam root>/logs/gameprocess_log.txt ("AppID N adding PID P as a tracked
// process" starts one, "Remove N from running list" ends it). Only the part
// of the log written since Steam last started counts. The sandbox can't see
// the host's processes, so this is the only running check. Empty when the
// log can't be read.
QSet<QString> readSteamRunning(const QString &steamRoot);
// The same from the log's text (tests).
QSet<QString> parseSteamRunning(const QString &logText);

} // namespace ssu
