#pragma once

#include "Scan.h"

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

Q_SIGNALS:
    void closeRequested();

private:
    QLabel *m_title;
    QFormLayout *m_facts;
    QTreeWidget *m_files;
    QLabel *m_noFiles;
    QString m_folder;
};

} // namespace ssu
