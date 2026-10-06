#include "GamePanel.h"

#include <QDesktopServices>
#include <QFormLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

QLabel *valueLabel(const QString &text, bool wrap = false)
{
    auto *label = new QLabel(text.isEmpty() ? u"—"_s : text);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setWordWrap(wrap);
    return label;
}

QString versionText(const std::optional<Version> &v)
{
    return v ? v->toString() : QString();
}

} // namespace

GamePanel::GamePanel(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);

    auto *top = new QHBoxLayout;
    m_title = new QLabel;
    QFont titleFont = m_title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.3);
    titleFont.setBold(true);
    m_title->setFont(titleFont);
    m_title->setWordWrap(true);
    top->addWidget(m_title, 1);
    auto *close = new QToolButton;
    close->setIcon(QIcon::fromTheme(u"window-close"_s));
    close->setAutoRaise(true);
    close->setToolTip(u"Close (Esc)"_s);
    connect(close, &QToolButton::clicked, this, &GamePanel::closeRequested);
    top->addWidget(close, 0, Qt::AlignTop);
    layout->addLayout(top);

    m_facts = new QFormLayout;
    layout->addLayout(m_facts);

    auto *filesLabel = new QLabel(u"Upscaler libraries"_s);
    QFont bold = filesLabel->font();
    bold.setBold(true);
    filesLabel->setFont(bold);
    layout->addSpacing(8);
    layout->addWidget(filesLabel);
    m_files = new QTreeWidget;
    m_files->setHeaderLabels({u"File"_s, u"Version"_s, u"Newest"_s, u"Library"_s, u"Original"_s});
    m_files->headerItem()->setToolTip(FileNewest, u"A newer version SSU has downloaded and checked"_s);
    m_files->header()->setStretchLastSection(false);
    m_files->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    layout->addWidget(m_files, 1);
    m_noFiles = new QLabel(u"None found."_s);
    layout->addWidget(m_noFiles);
    layout->addStretch(0);
}

void GamePanel::showGame(const ScannedGame &s, bool checked)
{
    const Game &g = s.game;
    m_folder = g.folder;
    m_title->setText(g.name);

    while (m_facts->rowCount() > 0)
        m_facts->removeRow(0);
    m_facts->addRow(u"Launcher:"_s, valueLabel(g.launchersText()));
    if (!g.store.isEmpty())
        m_facts->addRow(u"Store:"_s, valueLabel(g.store));
    if (!g.storeId.isEmpty()) {
        QStringList ids{g.storeId};
        ids += g.sharedStoreIds;
        m_facts->addRow(u"Store ID:"_s, valueLabel(ids.join(u", "_s)));
    }
    m_facts->addRow(u"Platform:"_s, valueLabel(platformName(g.platform)));
    if (!g.compatTool.isEmpty())
        m_facts->addRow(u"Proton/Wine:"_s, valueLabel(g.compatTool));
    const QString state = checked ? installStateName(g.installState) : u"Not checked since the last scan"_s;
    m_facts->addRow(u"State:"_s, valueLabel(state));

    auto *folderRow = new QWidget;
    auto *folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    folderLayout->addWidget(valueLabel(g.folder, true), 1);
    auto *open = new QPushButton(QIcon::fromTheme(u"document-open-folder"_s), u"Open folder"_s);
    connect(open, &QPushButton::clicked, this,
            [folder = g.folder] { QDesktopServices::openUrl(QUrl::fromLocalFile(folder)); });
    folderLayout->addWidget(open, 0, Qt::AlignTop);
    m_facts->addRow(u"Folder:"_s, folderRow);

    // Grouped by folder, the version next to the name, so the pane can stay narrow.
    m_files->clear();
    QHash<QString, QTreeWidgetItem *> folders;
    bool anyNewest = false;
    for (const LibraryFile &f : s.libraries.files) {
        QTreeWidgetItem *&parent = folders[f.folder()];
        if (!parent) {
            parent = new QTreeWidgetItem({f.folder().isEmpty() ? u"(game folder)"_s : f.folder() + u'/'});
            m_files->addTopLevelItem(parent);
            parent->setFirstColumnSpanned(true); // a long folder doesn't widen the File column
        }
        // "DLSS super resolution", but "Streamline", not "Streamline Streamline".
        QString library = f.entry->feature.startsWith(f.entry->brand) ? f.entry->feature
                                                                      : f.entry->brand + u' ' + f.entry->feature;
        if (f.version) {
            const QString family = f.entry->familyFor(*f.version);
            if (!family.isEmpty())
                library += u" ("_s + family + u')';
        }
        QString newest;
        if (const auto it = m_newest.constFind(f.entry->name); it != m_newest.cend() && f.version && *it > *f.version) {
            newest = f.entry->shortVersion(*it);
            anyNewest = true;
        }
        auto *item = new QTreeWidgetItem(
            parent, {f.relativePath.section(u'/', -1), f.version ? versionText(f.version) : u"unknown"_s, newest,
                     library, f.original ? u"%1 (%2)"_s.arg(versionText(f.original), f.originalSource) : QString()});
        item->setToolTip(0, f.relativePath);
        if (!f.version && !f.versionError.isEmpty())
            item->setToolTip(1, f.versionError);
        if (f.wentDownFrom)
            item->setToolTip(1, u"Went down from %1, probably a game update"_s.arg(f.wentDownFrom->toString()));
    }
    m_files->setColumnHidden(FileNewest, !anyNewest);
    m_files->expandAll();
    m_files->setVisible(!s.libraries.files.isEmpty());
    m_noFiles->setVisible(s.libraries.files.isEmpty());
}

QString GamePanel::fact(const QString &label) const
{
    for (int row = 0; row < m_facts->rowCount(); ++row) {
        const auto *name = qobject_cast<QLabel *>(m_facts->itemAt(row, QFormLayout::LabelRole)->widget());
        if (name && name->text() == label) {
            if (const auto *value = qobject_cast<QLabel *>(m_facts->itemAt(row, QFormLayout::FieldRole)->widget()))
                return value->text();
        }
    }
    return {};
}

} // namespace ssu
