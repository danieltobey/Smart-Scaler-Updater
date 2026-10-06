#include "SettingsTab.h"
#include "AppSettings.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFontMetrics>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

QLabel *explanation(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    QPalette grey = label->palette();
    grey.setColor(QPalette::WindowText, grey.color(QPalette::PlaceholderText));
    label->setPalette(grey);
    return label;
}

} // namespace

SettingsTab::SettingsTab(AppSettings *settings, QWidget *parent) : QWidget(parent), m_settings(settings)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    scroll->setWidget(page);

    // Tasks: one row per task (W10). Automatic arrives with the background service spec.
    auto *tasks = new QGroupBox(u"Tasks"_s);
    auto *tasksLayout = new QVBoxLayout(tasks);
    tasksLayout->addWidget(new QLabel(u"When Update All is pressed:"_s));
    auto *manual = new QCheckBox(u"Scan for games"_s);
    manual->setToolTip(u"Update All scans for games and their upscaler libraries"_s);
    manual->setChecked(m_settings->scanManual());
    connect(manual, &QCheckBox::toggled, m_settings, &AppSettings::setScanManual);
    tasksLayout->addWidget(manual);
    auto *download = new QCheckBox(u"Download newer libraries"_s);
    download->setToolTip(u"Update All downloads newer versions of the upscaler libraries your games use, from "
                         "NVIDIA, AMD and Intel, and checks they are the vendors' own files"_s);
    download->setChecked(m_settings->downloadManual());
    connect(download, &QCheckBox::toggled, m_settings, &AppSettings::setDownloadManual);
    tasksLayout->addWidget(download);
    layout->addWidget(tasks);

    // Games (spec 02 items 12-13).
    auto *games = new QGroupBox(u"Games"_s);
    auto *gamesLayout = new QVBoxLayout(games);
    gamesLayout->addWidget(new QLabel(u"Extra game folders"_s));
    auto *foldersRow = new QHBoxLayout;
    m_folders = new QListWidget;
    m_folders->addItems(m_settings->extraFolders());
    m_folders->setFixedHeight(3 * (m_folders->fontMetrics().height() + 4) + 2 * m_folders->frameWidth());
    foldersRow->addWidget(m_folders, 1);
    auto *buttons = new QVBoxLayout;
    auto *add = new QPushButton(QIcon::fromTheme(u"list-add"_s), u"Add…"_s);
    connect(add, &QPushButton::clicked, this, &SettingsTab::addFolder);
    buttons->addWidget(add);
    m_remove = new QPushButton(QIcon::fromTheme(u"list-remove"_s), u"Remove"_s);
    connect(m_remove, &QPushButton::clicked, this, &SettingsTab::removeFolder);
    buttons->addWidget(m_remove);
    buttons->addStretch(1);
    foldersRow->addLayout(buttons);
    gamesLayout->addLayout(foldersRow);
    gamesLayout->addWidget(explanation(
        u"Folders where you keep games no launcher knows about. Each folder inside one that holds an upscaler "
        "library is listed as a game."_s));
    m_remove->setEnabled(false);
    connect(m_folders, &QListWidget::currentRowChanged, this, [this](int row) { m_remove->setEnabled(row >= 0); });

    gamesLayout->addSpacing(4);
    auto *compat = new QCheckBox(u"Compatibility mode"_s);
    compat->setChecked(m_settings->compatibilityMode());
    connect(compat, &QCheckBox::toggled, m_settings, &AppSettings::setCompatibilityMode);
    gamesLayout->addWidget(compat);
    gamesLayout->addWidget(explanation(
        u"Also look through Steam's and Heroic's game folders and ~/Games for games the launchers don't list. "
        "Only needed if a game is missing."_s));
    layout->addWidget(games);

    layout->addStretch(1);
}

void SettingsTab::addFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(this, u"Add an extra game folder"_s);
    if (folder.isEmpty() || !m_folders->findItems(folder, Qt::MatchExactly).isEmpty())
        return;
    m_folders->addItem(folder);
    saveFolders();
}

void SettingsTab::removeFolder()
{
    delete m_folders->takeItem(m_folders->currentRow());
    saveFolders();
}

void SettingsTab::saveFolders()
{
    QStringList folders;
    for (int i = 0; i < m_folders->count(); ++i)
        folders << m_folders->item(i)->text();
    m_settings->setExtraFolders(folders);
}

} // namespace ssu
