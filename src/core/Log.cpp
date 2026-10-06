#include "Log.h"

Q_LOGGING_CATEGORY(lcDiscovery, "ssu.discovery")
Q_LOGGING_CATEGORY(lcLibraries, "ssu.libraries")
Q_LOGGING_CATEGORY(lcApp, "ssu.app")

namespace ssu {

namespace {
thread_local LogContext context;
}

const LogContext &currentLogContext()
{
    return context;
}

LogScope::LogScope(const QString &game, const QString &gameFolder, Flag flag) : m_saved(context)
{
    context = {game, gameFolder, flag == Important};
}

LogScope::LogScope(Flag flag) : m_saved(context)
{
    context.important = flag == Important;
}

LogScope::~LogScope()
{
    context = m_saved;
}

} // namespace ssu
