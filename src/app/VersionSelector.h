#pragma once

#include "SelectorRows.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QToolButton;

namespace ssu {

// One version selector of the game panel (spec 06 V2-V5): the selector's
// name, its list of versions with their marks, thumbs up/down and a note for
// the selected version, and a status line. Signals are emitted only for the
// user's own actions, never for setRow().
class VersionSelector : public QWidget {
    Q_OBJECT
public:
    explicit VersionSelector(QWidget *parent = nullptr);

    // Shows a row. With the same selector and entry kinds as before it updates
    // in place: a note being typed keeps its text, and focus stays where it is.
    void setRow(const SelectorRow &row);
    // Whether setRow() can update in place.
    bool sameShape(const SelectorRow &row) const;
    const SelectorRow &row() const { return m_row; }

    QLabel *nameLabel() const { return m_name; }
    QComboBox *combo() const { return m_combo; }
    QToolButton *thumbUp() const { return m_up; }
    QToolButton *thumbDown() const { return m_down; }
    QLineEdit *note() const { return m_note; }
    QLabel *status() const { return m_status; }
    // The row's notes (spec 07), one per line; hidden when there are none.
    QLabel *notes() const { return m_notes; }

    // The text of an entry in the list: "Latest (310.9.1)", "310.9.1 (Sep 8)", "Original (310.7.128)".
    static QString entryLabel(const SelectorEntry &entry, bool fourthIsBuild);

    // Item data roles of the list, for the marks (also read by the delegate).
    enum Role {
        DownloadedRole = Qt::UserRole + 1,
        OriginalRole,
        NoteRole,
        RatingRole, // int(Rating)
    };

Q_SIGNALS:
    void choiceRequested(const QString &selector, const ssu::VersionChoice &choice);
    void noteEdited(const QString &selector, const ssu::Version &version, const QString &note);
    void ratingChanged(const QString &selector, const ssu::Version &version, ssu::Rating rating);

private:
    void fillItems();
    void updateItem(int index);
    // The thumbs and note show the selected entry's (V4, V5).
    void showSelected(bool keepTypedNote);
    void onActivated(int index);
    void onNoteEdited(const QString &text);
    void onThumb(Rating clicked, bool checked);
    // Every entry for `version` gets the note or rating: Latest and the
    // release it means share them (V4).
    void setForVersion(const Version &version, const QString *note, const Rating *rating);
    void updateEnabled();

    SelectorRow m_row;
    bool m_fourthIsBuild = false;
    QLabel *m_name;
    QComboBox *m_combo;
    QToolButton *m_up;
    QToolButton *m_down;
    QLineEdit *m_note;
    QLabel *m_status;
    QLabel *m_notes;
};

} // namespace ssu
