#pragma once

#include <QAbstractTableModel>
#include <QDateTime>
#include <QList>
#include <QMutex>

namespace ssu {

enum class LogType { Info, Notification, Warning, Error };

QString logTypeName(LogType type);

// One message in the Log tab (spec 04 W8).
struct LogEntry {
    qint64 id = 0;
    QDateTime time;
    LogType type = LogType::Info;
    QString source;     // a game's name, or the feature: "Scan", "Libraries", "SSU"
    QString gameFolder; // set when the source is a game
    QString text;
    bool important = false;
    bool dismissed = false; // an important message the user dismissed
};

// Every message, newest first, kept on disk for KeepDays (W9). Messages may
// be recorded from any thread; the model itself lives on the GUI thread.
class LogModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Time, Type, Source, Message, ColumnCount };
    enum Role { TypeRole = Qt::UserRole, SourceRole, EntryRole };
    static constexpr int KeepDays = 30;

    // Reads the log at `path`, dropping entries older than KeepDays.
    explicit LogModel(const QString &path, QObject *parent = nullptr);
    ~LogModel() override;

    static QString defaultPath();

    // Thread-safe: saves the entry at once, then adds it to the model on its thread.
    void record(LogEntry entry);

    void dismiss(qint64 id);
    QList<LogEntry> importantEntries() const; // not dismissed, oldest first
    const QList<LogEntry> &entries() const { return m_entries; } // oldest first
    QStringList sources() const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

Q_SIGNALS:
    void entryAdded(const ssu::LogEntry &entry);
    void importantChanged();

private:
    void add(const LogEntry &entry);
    void rewriteFile();
    const LogEntry &entryAt(int row) const { return m_entries.at(m_entries.size() - 1 - row); }

    QString m_path;
    QList<LogEntry> m_entries;
    mutable QMutex m_fileMutex;
    std::atomic<qint64> m_nextId = 1;
};

// Routes every ssu.* message (info and above) to `model`, from any thread,
// with its game and Important flag from ssu::LogScope. Messages still reach
// the previous handler (the terminal). Pass null to stop.
void installLogHandler(LogModel *model);

} // namespace ssu
