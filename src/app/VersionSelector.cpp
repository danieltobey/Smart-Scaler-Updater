#include "VersionSelector.h"
#include "Catalogue.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// A theme icon, else the fallback's; may still be null without an icon theme.
QIcon themeIcon(const QString &name, const QString &fallback)
{
    return QIcon::fromTheme(name, QIcon::fromTheme(fallback));
}

QIcon downloadedIcon() { return themeIcon(u"download"_s, u"folder-download"_s); }
QIcon originalIcon() { return themeIcon(u"package"_s, u"application-x-executable"_s); }
QIcon noteIcon() { return themeIcon(u"note"_s, u"document-edit"_s); }
QIcon upIcon() { return themeIcon(u"thumb-up"_s, u"rating"_s); }
QIcon downIcon() { return themeIcon(u"thumb-down"_s, u"rating-unrated"_s); }

// One mark of an entry: its icon, or a short text when there is no icon theme.
struct Mark {
    QIcon icon;
    QString glyph;
};

QList<Mark> marksOf(const QModelIndex &index)
{
    QList<Mark> marks;
    if (index.data(VersionSelector::DownloadedRole).toBool())
        marks.append({downloadedIcon(), u"↓"_s});
    if (index.data(VersionSelector::OriginalRole).toBool())
        marks.append({originalIcon(), u"◆"_s});
    if (!index.data(VersionSelector::NoteRole).toString().isEmpty())
        marks.append({noteIcon(), u"✎"_s});
    switch (Rating(index.data(VersionSelector::RatingRole).toInt())) {
    case Rating::Up:
        marks.append({upIcon(), u"👍"_s});
        break;
    case Rating::Down:
        marks.append({downIcon(), u"👎"_s});
        break;
    case Rating::None:
        break;
    }
    return marks;
}

// Draws an entry's marks after its text (V2): downloaded, original, note, thumb.
class MarksDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    static constexpr int Gap = 4;

    static int markSize(const QStyleOptionViewItem &option) { return option.fontMetrics.height(); }

    static int marksWidth(const QModelIndex &index, const QStyleOptionViewItem &option)
    {
        const qsizetype n = marksOf(index).size();
        return n == 0 ? 0 : int(n) * (markSize(option) + Gap) + Gap;
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const QList<Mark> marks = marksOf(index);
        QStyleOptionViewItem textOption = option;
        textOption.rect.setRight(option.rect.right() - marksWidth(index, option));
        QStyledItemDelegate::paint(painter, textOption, index);
        const int size = markSize(option);
        int x = option.rect.right() - marksWidth(index, option) + Gap;
        const int y = option.rect.center().y() - size / 2;
        for (const Mark &m : marks) {
            const QRect r(x, y, size, size);
            if (!m.icon.isNull()) {
                m.icon.paint(painter, r);
            } else {
                painter->save();
                painter->setPen(option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText
                                                                                            : QPalette::Text));
                painter->drawText(r, Qt::AlignCenter, m.glyph);
                painter->restore();
            }
            x += size + Gap;
        }
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.rwidth() += marksWidth(index, option);
        return s;
    }
};

// The entry's marks in words, for its tooltip.
QString entryToolTip(const SelectorEntry &e)
{
    QStringList lines;
    if (e.kind == SelectorEntry::Latest)
        lines << u"Always the newest version"_s;
    if (e.downloaded)
        lines << u"Downloaded"_s;
    if (e.original)
        lines << u"The game's own file"_s;
    if (e.rating == Rating::Up)
        lines << u"Thumbs up"_s;
    else if (e.rating == Rating::Down)
        lines << u"Thumbs down"_s;
    if (!e.note.isEmpty())
        lines << u"Note: "_s + e.note;
    return lines.join(u'\n');
}

} // namespace

VersionSelector::VersionSelector(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setVerticalSpacing(2);
    m_name = new QLabel;
    layout->addWidget(m_name, 0, 0);
    m_combo = new QComboBox;
    m_combo->setItemDelegate(new MarksDelegate(m_combo));
    m_combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_combo, &QComboBox::activated, this, &VersionSelector::onActivated);
    layout->addWidget(m_combo, 0, 1);

    auto *line = new QHBoxLayout;
    line->setSpacing(2);
    auto thumb = [this, line](const QIcon &icon, const QString &glyph, const QString &tip) {
        auto *b = new QToolButton;
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setIcon(icon);
        if (icon.isNull())
            b->setText(glyph);
        b->setToolTip(tip);
        line->addWidget(b);
        return b;
    };
    m_up = thumb(upIcon(), u"👍"_s, u"Thumbs up for this version, for your own reference"_s);
    m_down = thumb(downIcon(), u"👎"_s, u"Thumbs down for this version, for your own reference"_s);
    connect(m_up, &QToolButton::clicked, this, [this](bool checked) { onThumb(Rating::Up, checked); });
    connect(m_down, &QToolButton::clicked, this, [this](bool checked) { onThumb(Rating::Down, checked); });
    m_note = new QLineEdit;
    m_note->setPlaceholderText(u"Note for this version"_s);
    m_note->setClearButtonEnabled(true);
    connect(m_note, &QLineEdit::textEdited, this, &VersionSelector::onNoteEdited);
    line->addWidget(m_note, 1);
    layout->addLayout(line, 1, 1);

    m_status = new QLabel;
    m_status->setWordWrap(true);
    m_status->hide();
    layout->addWidget(m_status, 2, 1);
    m_notes = new QLabel;
    m_notes->setWordWrap(true);
    m_notes->setTextFormat(Qt::PlainText);
    QPalette grey = m_notes->palette();
    grey.setColor(QPalette::WindowText, grey.color(QPalette::PlaceholderText));
    m_notes->setPalette(grey);
    m_notes->hide();
    layout->addWidget(m_notes, 3, 1);
    layout->setColumnStretch(1, 1);
}

QString VersionSelector::entryLabel(const SelectorEntry &e, bool fourthIsBuild)
{
    const QString version = e.version ? e.version->toShortString(fourthIsBuild) : QString();
    switch (e.kind) {
    case SelectorEntry::Latest:
        return version.isEmpty() ? u"Latest"_s : u"Latest (%1)"_s.arg(version);
    case SelectorEntry::Original:
    case SelectorEntry::Release:
        break;
    }
    QString date;
    if (e.date.isValid())
        date = QLocale().toString(e.date, e.date.year() == QDate::currentDate().year() ? u"MMM d"_s : u"MMM d, yyyy"_s);
    if (e.kind == SelectorEntry::Original) {
        // "Original (310.7.128, Jun 12)": dated by its build (V2).
        QStringList parts;
        if (!version.isEmpty())
            parts << version;
        if (!date.isEmpty())
            parts << date;
        return parts.isEmpty() ? u"Original"_s : u"Original (%1)"_s.arg(parts.join(u", "_s));
    }
    return date.isEmpty() ? version : u"%1 (%2)"_s.arg(version, date);
}

bool VersionSelector::sameShape(const SelectorRow &row) const
{
    if (row.selector != m_row.selector || row.entries.size() != m_row.entries.size())
        return false;
    for (qsizetype i = 0; i < row.entries.size(); ++i) {
        if (row.entries.at(i).kind != m_row.entries.at(i).kind)
            return false;
    }
    return true;
}

void VersionSelector::setRow(const SelectorRow &row)
{
    const bool inPlace = sameShape(row) && m_combo->count() == row.entries.size();
    const bool sameCurrent = inPlace && m_combo->currentIndex() == row.current;
    m_row = row;
    m_fourthIsBuild = false;
    for (const CatalogueEntry &e : Catalogue::builtIn().entries()) {
        if (e.selector == row.selector && e.isLead()) {
            m_fourthIsBuild = e.fourthIsBuild;
            break;
        }
    }
    m_name->setText(row.selector + u':');
    if (inPlace) {
        for (int i = 0; i < m_combo->count(); ++i)
            updateItem(i);
    } else {
        fillItems();
    }
    {
        const QSignalBlocker blocker(m_combo);
        m_combo->setCurrentIndex(row.entries.isEmpty() ? -1 : int(qBound(0, row.current, int(row.entries.size()) - 1)));
    }
    m_combo->setToolTip(m_combo->currentData(Qt::ToolTipRole).toString());
    showSelected(sameCurrent);
    m_status->setText(row.status);
    m_status->setVisible(!row.status.isEmpty());
    m_notes->setText(row.notes.join(u'\n'));
    m_notes->setVisible(!row.notes.isEmpty());
    updateEnabled();
}

void VersionSelector::fillItems()
{
    const QSignalBlocker blocker(m_combo);
    m_combo->clear();
    for (int i = 0; i < m_row.entries.size(); ++i) {
        m_combo->addItem(QString());
        updateItem(i);
    }
    // The popup is at least as wide as its widest entry with its marks.
    QStyleOptionViewItem option;
    option.initFrom(m_combo->view());
    int width = 0;
    for (int i = 0; i < m_combo->count(); ++i)
        width = std::max(width, m_combo->itemDelegate()->sizeHint(option, m_combo->model()->index(i, 0)).width());
    m_combo->view()->setMinimumWidth(width + m_combo->view()->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 8);
}

void VersionSelector::updateItem(int index)
{
    const SelectorEntry &e = m_row.entries.at(index);
    m_combo->setItemText(index, entryLabel(e, m_fourthIsBuild));
    m_combo->setItemData(index, e.downloaded, DownloadedRole);
    m_combo->setItemData(index, e.original, OriginalRole);
    m_combo->setItemData(index, e.note, NoteRole);
    m_combo->setItemData(index, int(e.rating), RatingRole);
    m_combo->setItemData(index, entryToolTip(e), Qt::ToolTipRole);
}

void VersionSelector::showSelected(bool keepTypedNote)
{
    const int index = m_combo->currentIndex();
    const SelectorEntry *e = index >= 0 && index < m_row.entries.size() ? &m_row.entries.at(index) : nullptr;
    const Rating rating = e ? e->rating : Rating::None;
    m_up->setChecked(rating == Rating::Up);
    m_down->setChecked(rating == Rating::Down);
    // A note being typed is the newest text for it; the resent row may predate the last keystroke.
    if (keepTypedNote && m_note->hasFocus()) {
        if (e && e->version && e->note != m_note->text()) {
            const QString typed = m_note->text();
            setForVersion(*e->version, &typed, nullptr);
        }
    } else {
        m_note->setText(e ? e->note : QString());
    }
}

void VersionSelector::updateEnabled()
{
    const int index = m_combo->currentIndex();
    const bool hasVersion = index >= 0 && index < m_row.entries.size() && m_row.entries.at(index).version;
    m_combo->setEnabled(!m_row.busy && !m_row.entries.isEmpty());
    for (QWidget *w : {static_cast<QWidget *>(m_up), static_cast<QWidget *>(m_down), static_cast<QWidget *>(m_note)})
        w->setEnabled(!m_row.busy && hasVersion);
}

void VersionSelector::onActivated(int index)
{
    if (index < 0 || index >= m_row.entries.size() || index == m_row.current)
        return;
    m_row.current = index;
    m_combo->setToolTip(m_combo->currentData(Qt::ToolTipRole).toString());
    showSelected(false);
    updateEnabled();
    Q_EMIT choiceRequested(m_row.selector, m_row.entries.at(index).choice());
}

void VersionSelector::onNoteEdited(const QString &text)
{
    const int index = m_combo->currentIndex();
    if (index < 0 || index >= m_row.entries.size() || !m_row.entries.at(index).version)
        return;
    const Version version = *m_row.entries.at(index).version;
    setForVersion(version, &text, nullptr);
    Q_EMIT noteEdited(m_row.selector, version, text);
}

void VersionSelector::onThumb(Rating clicked, bool checked)
{
    const int index = m_combo->currentIndex();
    if (index < 0 || index >= m_row.entries.size() || !m_row.entries.at(index).version)
        return;
    const Rating rating = checked ? clicked : Rating::None;
    // Up and down exclude each other; both may be off.
    m_up->setChecked(rating == Rating::Up);
    m_down->setChecked(rating == Rating::Down);
    const Version version = *m_row.entries.at(index).version;
    setForVersion(version, nullptr, &rating);
    Q_EMIT ratingChanged(m_row.selector, version, rating);
}

void VersionSelector::setForVersion(const Version &version, const QString *note, const Rating *rating)
{
    for (int i = 0; i < m_row.entries.size(); ++i) {
        SelectorEntry &e = m_row.entries[i];
        if (e.version != version)
            continue;
        if (note)
            e.note = *note;
        if (rating)
            e.rating = *rating;
        updateItem(i);
    }
    m_combo->setToolTip(m_combo->currentData(Qt::ToolTipRole).toString());
}

} // namespace ssu
