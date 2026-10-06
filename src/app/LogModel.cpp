#include "LogModel.h"
#include "Log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ssu {

QString logTypeName(LogType type)
{
    switch (type) {
    case LogType::Info: return u"Info"_s;
    case LogType::Notification: return u"Notification"_s;
    case LogType::Warning: return u"Warning"_s;
    case LogType::Error: return u"Error"_s;
    }
    return {};
}

namespace {

QIcon typeIcon(LogType type)
{
    switch (type) {
    case LogType::Info: return QIcon::fromTheme(u"dialog-information"_s);
    case LogType::Notification: return QIcon::fromTheme(u"preferences-desktop-notification"_s);
    case LogType::Warning: return QIcon::fromTheme(u"dialog-warning"_s);
    case LogType::Error: return QIcon::fromTheme(u"dialog-error"_s);
    }
    return {};
}

QByteArray toLine(const LogEntry &e)
{
    QJsonObject o{{"time"_L1, e.time.toString(Qt::ISODateWithMs)},
                  {"type"_L1, int(e.type)},
                  {"source"_L1, e.source},
                  {"text"_L1, e.text}};
    if (!e.gameFolder.isEmpty())
        o.insert("gameFolder"_L1, e.gameFolder);
    if (e.important)
        o.insert("important"_L1, true);
    if (e.dismissed)
        o.insert("dismissed"_L1, true);
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

std::optional<LogEntry> fromLine(const QByteArray &line)
{
    const QJsonObject o = QJsonDocument::fromJson(line).object();
    LogEntry e;
    e.time = QDateTime::fromString(o.value("time"_L1).toString(), Qt::ISODateWithMs);
    if (!e.time.isValid())
        return std::nullopt;
    e.type = LogType(std::clamp(o.value("type"_L1).toInt(), 0, int(LogType::Error)));
    e.source = o.value("source"_L1).toString();
    e.gameFolder = o.value("gameFolder"_L1).toString();
    e.text = o.value("text"_L1).toString();
    e.important = o.value("important"_L1).toBool();
    e.dismissed = o.value("dismissed"_L1).toBool();
    return e;
}

} // namespace

LogModel::LogModel(const QString &path, QObject *parent) : QAbstractTableModel(parent), m_path(path)
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-KeepDays);
    bool dropped = false;
    while (!file.atEnd()) {
        std::optional<LogEntry> e = fromLine(file.readLine());
        if (!e || e->time < cutoff) {
            dropped = true;
            continue;
        }
        e->id = m_nextId++;
        m_entries.append(*e);
    }
    file.close();
    if (dropped)
        rewriteFile();
}

QString LogModel::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/log.jsonl"_s;
}

void LogModel::record(LogEntry entry)
{
    entry.id = m_nextId++;
    {
        const QMutexLocker lock(&m_fileMutex);
        QDir().mkpath(QFileInfo(m_path).path());
        QFile file(m_path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Append))
            file.write(toLine(entry));
    }
    QMetaObject::invokeMethod(this, [this, entry] { add(entry); }, Qt::QueuedConnection);
}

void LogModel::add(const LogEntry &entry)
{
    beginInsertRows({}, 0, 0);
    m_entries.append(entry);
    endInsertRows();
    Q_EMIT entryAdded(entry);
    if (entry.important)
        Q_EMIT importantChanged();
}

void LogModel::dismiss(qint64 id)
{
    const auto it = std::ranges::find(m_entries, id, &LogEntry::id);
    if (it == m_entries.end() || it->dismissed)
        return;
    it->dismissed = true;
    rewriteFile();
    Q_EMIT importantChanged();
}

void LogModel::rewriteFile()
{
    const QMutexLocker lock(&m_fileMutex);
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    for (const LogEntry &e : std::as_const(m_entries))
        file.write(toLine(e));
    file.commit();
}

QList<LogEntry> LogModel::importantEntries() const
{
    QList<LogEntry> out;
    for (const LogEntry &e : m_entries) {
        if (e.important && !e.dismissed)
            out.append(e);
    }
    return out;
}

QStringList LogModel::sources() const
{
    QStringList out;
    for (const LogEntry &e : m_entries) {
        if (!out.contains(e.source))
            out.append(e.source);
    }
    return out;
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_entries.size());
}

int LogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const LogEntry &e = entryAt(index.row());
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case Time: return QLocale().toString(e.time, QLocale::ShortFormat);
        case Type: return logTypeName(e.type);
        case Source: return e.source;
        case Message: return e.text;
        }
        break;
    case Qt::DecorationRole:
        if (index.column() == Type)
            return typeIcon(e.type);
        break;
    case Qt::ToolTipRole:
        if (index.column() == Message)
            return e.text;
        if (index.column() == Time)
            return QLocale().toString(e.time, QLocale::LongFormat);
        break;
    case TypeRole: return int(e.type);
    case SourceRole: return e.source;
    case EntryRole: return e.id;
    }
    return {};
}

QVariant LogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case Time: return u"Time"_s;
    case Type: return u"Type"_s;
    case Source: return u"Source"_s;
    case Message: return u"Message"_s;
    }
    return {};
}

namespace {

QPointer<LogModel> target;
QtMessageHandler previous = nullptr;

QString featureName(QLatin1StringView category)
{
    if (category == "ssu.discovery"_L1)
        return u"Scan"_s;
    if (category == "ssu.libraries"_L1)
        return u"Libraries"_s;
    return u"SSU"_s;
}

void handler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (previous)
        previous(type, context, message);
    const QLatin1StringView category(context.category ? context.category : "");
    if (type == QtDebugMsg || !category.startsWith("ssu."_L1))
        return;
    LogModel *model = target.data();
    if (!model)
        return;
    const LogContext &ctx = currentLogContext();
    LogEntry e;
    e.time = QDateTime::currentDateTime();
    switch (type) {
    case QtWarningMsg: e.type = LogType::Warning; break;
    case QtCriticalMsg:
    case QtFatalMsg: e.type = LogType::Error; break;
    default: e.type = LogType::Info; break;
    }
    e.source = ctx.game.isEmpty() ? featureName(category) : ctx.game;
    e.gameFolder = ctx.gameFolder;
    e.text = message;
    // Errors always need the user's attention (spec 01 item 20).
    e.important = ctx.important || e.type == LogType::Error;
    model->record(std::move(e));
}

} // namespace

void installLogHandler(LogModel *model)
{
    if (model && !target) {
        target = model;
        previous = qInstallMessageHandler(handler);
    } else if (!model && target) {
        qInstallMessageHandler(previous);
        previous = nullptr;
        target = nullptr;
    }
}

LogModel::~LogModel()
{
    if (target == this)
        installLogHandler(nullptr);
}

} // namespace ssu
