#include "GamesTab.h"
#include "AppSettings.h"
#include "GamePanel.h"
#include "GamesModel.h"

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace ssu {

GamesTab::GamesTab(GamesModel *model, AppSettings *settings, QWidget *parent)
    : QWidget(parent), m_model(model), m_settings(settings)
{
    m_proxy = new GamesProxy(this);
    m_proxy->setSourceModel(m_model);

    auto *layout = new QVBoxLayout(this);

    auto *top = new QHBoxLayout;
    m_filter = new QLineEdit;
    m_filter->setPlaceholderText(u"Filter games…"_s);
    m_filter->setClearButtonEnabled(true);
    connect(m_filter, &QLineEdit::textChanged, m_proxy, &GamesProxy::setNameFilter);
    top->addWidget(m_filter, 1);
    top->addStretch(1);
    m_expand = new QToolButton;
    m_expand->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_expand, &QToolButton::clicked, this, [this] { setExpanded(!m_expanded); });
    top->addWidget(m_expand);
    layout->addLayout(top);

    m_view = new QTreeView;
    m_view->setModel(m_proxy);
    m_view->setSortingEnabled(true);
    m_view->setAlternatingRowColors(true);
    m_view->setUniformRowHeights(true);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->header()->setSectionsMovable(true);
    m_view->header()->setFirstSectionMovable(false);
    m_view->header()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_view->header(), &QHeaderView::customContextMenuRequested, this, &GamesTab::showColumnMenu);

    m_placeholder = new QLabel(m_view->viewport());
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setTextFormat(Qt::RichText);
    m_placeholder->setContentsMargins(24, 24, 24, 24);
    QPalette grey = m_placeholder->palette();
    grey.setColor(QPalette::WindowText, grey.color(QPalette::PlaceholderText));
    m_placeholder->setPalette(grey);
    m_placeholder->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    connect(m_placeholder, &QLabel::linkActivated, this, &GamesTab::openSettingsRequested);
    m_view->viewport()->installEventFilter(this);

    m_panel = new GamePanel;
    connect(m_panel, &GamePanel::closeRequested, this, &GamesTab::closePanel);
#ifdef SSU_PANEL_SELECTORS // MERGE: drop this guard once GamePanel has the selector API (spec 06 phase 2)
    connect(m_panel, &GamePanel::choiceRequested, this, [this](const QString &selector, const VersionChoice &choice) {
        Q_EMIT versionPicked(m_panelFolder, selector, choice);
    });
    connect(m_panel, &GamePanel::noteEdited, this,
            [this](const QString &selector, const Version &version, const QString &note) {
                Q_EMIT noteEdited(m_panelFolder, selector, version, note);
            });
    connect(m_panel, &GamePanel::ratingChanged, this,
            [this](const QString &selector, const Version &version, Rating rating) {
                Q_EMIT ratingChanged(m_panelFolder, selector, version, rating);
            });
#endif
    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
    connect(esc, &QShortcut::activated, this, &GamesTab::closePanel);

    m_splitter = new QSplitter;
    m_splitter->addWidget(m_view);
    m_splitter->addWidget(m_panel);
    m_splitter->setStretchFactor(0, 3);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);
    layout->addWidget(m_splitter, 1);
    m_panel->hide();

    auto *bottom = new QHBoxLayout;
    m_status = new QLabel;
    bottom->addWidget(m_status, 1);
    m_updateAll = new QPushButton(QIcon::fromTheme(u"view-refresh"_s), u"Update All"_s);
    m_updateAll->setDefault(true);
    connect(m_updateAll, &QPushButton::clicked, this, &GamesTab::updateAllRequested);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(0);
    actions->addWidget(m_updateAll);
    m_taskMenu = new QToolButton;
    m_taskMenu->setMinimumHeight(m_updateAll->sizeHint().height());
    m_taskMenu->setArrowType(Qt::DownArrow);
    m_taskMenu->setPopupMode(QToolButton::InstantPopup);
    m_taskMenu->setToolTip(u"Run an individual task"_s);
    m_taskMenu->setAccessibleName(u"Run an individual task"_s);
    auto *menu = new QMenu(m_taskMenu);
    m_scanAction = menu->addAction(u"Scan for games"_s);
    connect(m_scanAction, &QAction::triggered, this, &GamesTab::runScanRequested);
    m_downloadAction = menu->addAction(u"Download newer libraries"_s);
    connect(m_downloadAction, &QAction::triggered, this, &GamesTab::downloadRequested);
    m_taskMenu->setMenu(menu);
    actions->addWidget(m_taskMenu);
    bottom->addLayout(actions);
    layout->addLayout(bottom);

    connect(m_view->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex &current) {
                if (current.isValid())
                    showPanelFor(current);
            });
    connect(m_model, &QAbstractItemModel::modelReset, this, &GamesTab::onModelReset);
    for (auto signal : {&QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved})
        connect(m_proxy, signal, this, &GamesTab::updatePlaceholder);
    connect(m_proxy, &QAbstractItemModel::modelReset, this, &GamesTab::updatePlaceholder);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, &GamesTab::updatePlaceholder);

    restoreState();
    onModelReset();
}

void GamesTab::setStatus(const QString &text)
{
    m_status->setText(text);
}

void GamesTab::setUpdateAllEnabled(bool enabled, const QString &toolTip)
{
    m_updateAll->setEnabled(enabled);
    m_updateAll->setToolTip(toolTip);
}

void GamesTab::setTaskRunning(bool running)
{
    m_taskMenu->setEnabled(!running);
    m_scanAction->setEnabled(!running);
    m_downloadAction->setEnabled(!running);
}

void GamesTab::setNewestLibraries(const QHash<QString, Version> &newest)
{
    m_panel->setNewest(newest);
    if (m_panel->isVisible() && !m_panelFolder.isEmpty()) {
        const QModelIndex index = m_proxy->mapFromSource(m_model->indexOfFolder(m_panelFolder));
        if (index.isValid())
            showPanelFor(index);
    }
}

void GamesTab::setScanned(bool scanned)
{
    m_scanned = scanned;
    updatePlaceholder();
}

void GamesTab::updatePlaceholder()
{
    const bool empty = m_proxy->rowCount() == 0;
    QString text;
    if (!m_scanned)
        text = u"No games scanned yet. Press <b>Update All</b> to find games."_s;
    else if (!m_filter->text().isEmpty())
        text = u"No game names contain “%1”."_s.arg(m_filter->text().toHtmlEscaped());
    else
        text = u"No games with upscaler libraries found."_s;
    m_placeholder->setText(text);
    m_placeholder->setVisible(empty);
    m_placeholder->setGeometry(m_view->viewport()->rect());
}

bool GamesTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view->viewport() && event->type() == QEvent::Resize)
        m_placeholder->setGeometry(m_view->viewport()->rect());
    return QWidget::eventFilter(watched, event);
}

void GamesTab::onModelReset()
{
    // Games with several library folders show their folder lines unless collapsed (W2).
    setExpanded(m_expanded);
    if (m_fitColumns && m_model->rowCount() > 0) {
        m_fitColumns = false;
        for (int c = 0; c < m_model->columnCount(); ++c)
            m_view->resizeColumnToContents(c);
        m_view->setColumnWidth(GamesModel::GameColumn, std::min(m_view->columnWidth(GamesModel::GameColumn), 360));
    }
    if (!m_panelFolder.isEmpty()) {
        const QModelIndex source = m_model->indexOfFolder(m_panelFolder);
        const QModelIndex index = m_proxy->mapFromSource(source);
        if (index.isValid()) {
            m_view->setCurrentIndex(index);
            showPanelFor(index);
        } else {
            closePanel();
        }
    }
    updatePlaceholder();
}

void GamesTab::setExpanded(bool expanded)
{
    m_expanded = expanded;
    if (expanded)
        m_view->expandAll();
    else
        m_view->collapseAll();
    m_expand->setText(expanded ? u"Collapse all"_s : u"Expand all"_s);
    m_expand->setIcon(QIcon::fromTheme(expanded ? u"collapse-all"_s : u"expand-all"_s));
    m_expand->setToolTip(expanded ? u"Show one line per game"_s : u"Show each game's library folders"_s);
}

void GamesTab::showPanelFor(const QModelIndex &proxyIndex)
{
    const ScannedGame *game = m_model->game(m_proxy->mapToSource(proxyIndex));
    if (!game)
        return;
    m_panelFolder = game->game.folder;
    m_panel->showGame(*game, m_model->installStateChecked());
#ifdef SSU_PANEL_SELECTORS // MERGE: drop this guard once GamePanel has the selector API (spec 06 phase 2)
    if (m_selectors)
        m_panel->setSelectors(m_selectors(*game));
#endif
    m_panel->show();
}

void GamesTab::refreshPanel(const QString &folder)
{
    if (m_panelFolder.isEmpty() || m_panel->isHidden() || (!folder.isEmpty() && folder != m_panelFolder))
        return;
    const QModelIndex index = m_proxy->mapFromSource(m_model->indexOfFolder(m_panelFolder));
    if (index.isValid())
        showPanelFor(index);
}

void GamesTab::openGame(const QString &folder)
{
    const QModelIndex source = m_model->indexOfFolder(folder);
    if (!source.isValid())
        return;
    if (!m_proxy->mapFromSource(source).isValid())
        m_filter->clear();
    const QModelIndex index = m_proxy->mapFromSource(source);
    if (!index.isValid())
        return;
    m_view->setCurrentIndex(index);
    m_view->scrollTo(index);
    showPanelFor(index);
}

void GamesTab::closePanel()
{
    m_panelFolder.clear();
    m_panel->hide();
    m_view->setFocus();
}

void GamesTab::showColumnMenu(const QPoint &pos)
{
    QHeaderView *header = m_view->header();
    QMenu menu(this);
    for (int c = 0; c < m_model->columnCount(); ++c) {
        if (c == GamesModel::GameColumn)
            continue; // the Game column can't be hidden
        QAction *action = menu.addAction(m_model->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString());
        action->setCheckable(true);
        action->setChecked(!header->isSectionHidden(c));
        connect(action, &QAction::toggled, header, [header, c](bool on) { header->setSectionHidden(c, !on); });
    }
    menu.exec(header->mapToGlobal(pos));
}

void GamesTab::restoreState()
{
    QHeaderView *header = m_view->header();
    // A layout saved with other columns (before spec 06 V1 removed FSR FG)
    // would put widths and hidden flags on the wrong columns: start afresh.
    const bool sameColumns = m_settings->state(u"gamesHeaderColumns"_s).toInt() == GamesModel::columnTotal();
    if (sameColumns && header->restoreState(m_settings->state(u"gamesHeader"_s))) {
        m_view->sortByColumn(header->sortIndicatorSection(), header->sortIndicatorOrder());
    } else {
        m_view->sortByColumn(GamesModel::GameColumn, Qt::AscendingOrder);
        m_fitColumns = true; // first time: fit the columns to the first games shown
    }
    m_panelFolder = QString::fromUtf8(m_settings->state(u"gamesPanelFolder"_s));
    m_expanded = m_settings->flag(u"gamesExpanded"_s, true);
    if (!m_splitter->restoreState(m_settings->state(u"gamesSplitter"_s)))
        m_splitter->setSizes({600, 400});
}

void GamesTab::saveState()
{
    m_settings->setState(u"gamesHeader"_s, m_view->header()->saveState());
    m_settings->setState(u"gamesHeaderColumns"_s, QByteArray::number(GamesModel::columnTotal()));
    m_settings->setState(u"gamesSplitter"_s, m_splitter->saveState());
    m_settings->setState(u"gamesPanelFolder"_s, m_panelFolder.toUtf8());
    m_settings->setFlag(u"gamesExpanded"_s, m_expanded);
}

} // namespace ssu
