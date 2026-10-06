#pragma once

#include <QLoggingCategory>
#include <QString>

Q_DECLARE_LOGGING_CATEGORY(lcDiscovery)
Q_DECLARE_LOGGING_CATEGORY(lcLibraries)
Q_DECLARE_LOGGING_CATEGORY(lcApp)

namespace ssu {

// Structured fields of the messages logged on this thread (spec 04 design
// notes): the game a message is about and the Important flag (spec 01 item 20).
// The app's message handler reads them; the text stays free of them.
struct LogContext {
    QString game;       // empty: the message's feature is its source
    QString gameFolder; // identifies the game, for "Open game"
    bool important = false;
};

const LogContext &currentLogContext();

// Sets the log context for its lifetime, restoring the outer one after.
class LogScope {
public:
    enum Flag { Normal, Important };
    LogScope(const QString &game, const QString &gameFolder, Flag flag = Normal);
    // Marks messages important, keeping the game of the outer scope.
    explicit LogScope(Flag flag);
    ~LogScope();
    LogScope(const LogScope &) = delete;
    LogScope &operator=(const LogScope &) = delete;

private:
    LogContext m_saved;
};

} // namespace ssu
