#pragma once

#include "Scan.h"
#include "SelectorRows.h"

#include <QHash>
#include <QList>
#include <QWidget>

class QFormLayout;
class QLabel;
class QTreeWidget;
class QVBoxLayout;

namespace ssu {

class VersionSelector;

// The game panel beside the Games table (spec 04 W3): read-only facts, the
// version selectors (spec 06 V1-V5) and every library file.
class GamePanel : public QWidget {
    Q_OBJECT
public:
    explicit GamePanel(QWidget *parent = nullptr);

    // `checked`: the install state is current (W4). Clears the version
    // selectors; setSelectors() follows.
    void showGame(const ScannedGame &game, bool checked);
    // The game's version selectors (spec 06 V1), hidden when empty. Rows for
    // the same selectors as shown update in place, keeping a note being typed.
    void setSelectors(const QList<SelectorRow> &rows);
    // The selector widget of `selector` ("DLSS", ...), or null.
    VersionSelector *selector(const QString &selector) const;
    QList<VersionSelector *> selectors() const { return m_selectors; }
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
    // The user picked a version (V3), typed a note (V4) or set a rating (V5).
    void choiceRequested(const QString &selector, const ssu::VersionChoice &choice);
    void noteEdited(const QString &selector, const ssu::Version &version, const QString &note);
    void ratingChanged(const QString &selector, const ssu::Version &version, ssu::Rating rating);

private:
    QLabel *m_title;
    QFormLayout *m_facts;
    QWidget *m_versions;
    QVBoxLayout *m_versionRows;
    QList<VersionSelector *> m_selectors;
    QTreeWidget *m_files;
    QLabel *m_noFiles;
    QString m_folder;
    QHash<QString, Version> m_newest;
};

} // namespace ssu
