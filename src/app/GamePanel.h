#pragma once

#include "Scan.h"

#include <QHash>
#include <QWidget>

class QFormLayout;
class QLabel;
class QTreeWidget;

namespace ssu {

// The game panel beside the Games table (spec 04 W3): read-only facts and
// every library file. Later specs add a "Settings for this game" group.
class GamePanel : public QWidget {
    Q_OBJECT
public:
    explicit GamePanel(QWidget *parent = nullptr);

    // `checked`: the install state is current (W4).
    void showGame(const ScannedGame &game, bool checked);
    QString folder() const { return m_folder; }
    // The text of a fact row, e.g. fact(u"State:"); empty if there is none.
    QString fact(const QString &label) const;
    // The newest stored version of each library (spec 05 S7); shown beside a
    // library when it is newer than the game's copy. Takes effect at the next showGame().
    void setNewest(const QHash<QString, Version> &newest) { m_newest = newest; }
    QTreeWidget *files() const { return m_files; }
    enum FileColumn { FileName, FileVersion, FileNewest, FileLibrary, FileOriginal };

Q_SIGNALS:
    void closeRequested();

private:
    QLabel *m_title;
    QFormLayout *m_facts;
    QTreeWidget *m_files;
    QLabel *m_noFiles;
    QString m_folder;
    QHash<QString, Version> m_newest;
};

} // namespace ssu
