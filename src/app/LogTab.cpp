#include "LogTab.h"

#include <KMessageWidget>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QScrollArea>
#include <QTableView>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace ssu {

LogProxy::LogProxy(QObject *parent) : QSortFilterProxyModel(parent) {}

void LogProxy::setTypeShown(LogType type, bool shown)
{
    beginFilterChange();
    if (shown)
        m_hidden.remove(int(type));
    else
        m_hidden.insert(int(type));
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void LogProxy::setSource(const QString &source)
{
    beginFilterChange();
    m_source = source;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void LogProxy::setText(const QString &text)
{
    beginFilterChange();
    m_text = text;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

bool LogProxy::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex index = sourceModel()->index(sourceRow, LogModel::Message, sourceParent);
    if (m_hidden.contains(index.data(LogModel::TypeRole).toInt()))
        return false;
    if (!m_source.isEmpty() && index.data(LogModel::SourceRole).toString() != m_source)
        return false;
    return m_text.isEmpty() || index.data().toString().contains(m_text, Qt::CaseInsensitive)
        || index.data(LogModel::SourceRole).toString().contains(m_text, Qt::CaseInsensitive);
}

LogTab::LogTab(LogModel *model, QWidget *parent) : QWidget(parent), m_model(model)
{
    auto *layout = new QVBoxLayout(this);

    // Important messages stay at the top until dismissed (W8).
    m_important = new QScrollArea;
    m_important->setWidgetResizable(true);
    m_important->setFrameShape(QFrame::NoFrame);
    m_important->setMaximumHeight(220);
    auto *importantWidget = new QWidget;
    m_importantLayout = new QVBoxLayout(importantWidget);
    m_importantLayout->setContentsMargins(0, 0, 0, 0);
    m_important->setWidget(importantWidget);
    layout->addWidget(m_important);

    auto *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(u"Show:"_s));
    // Notifications arrive with the notifications spec (W1: only what works).
    for (LogType type : {LogType::Info, LogType::Warning, LogType::Error}) {
        auto *box = new QCheckBox(logTypeName(type));
        box->setChecked(true);
        connect(box, &QCheckBox::toggled, this, [this, type](bool on) { m_proxy->setTypeShown(type, on); });
        filters->addWidget(box);
    }
    filters->addSpacing(12);
    filters->addWidget(new QLabel(u"Source:"_s));
    m_source = new QComboBox;
    m_source->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    filters->addWidget(m_source);
    filters->addSpacing(12);
    m_text = new QLineEdit;
    m_text->setPlaceholderText(u"Filter messages…"_s);
    m_text->setClearButtonEnabled(true);
    filters->addWidget(m_text, 1);
    layout->addLayout(filters);

    m_proxy = new LogProxy(this);
    m_proxy->setSourceModel(m_model);
    connect(m_text, &QLineEdit::textChanged, m_proxy, &LogProxy::setText);
    connect(m_source, &QComboBox::currentIndexChanged, this,
            [this] { m_proxy->setSource(m_source->currentData().toString()); });

    m_view = new QTableView;
    m_view->setModel(m_proxy);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setWordWrap(false);
    m_view->setAlternatingRowColors(true);
    m_view->verticalHeader()->hide();
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setSectionResizeMode(LogModel::Time, QHeaderView::ResizeToContents);
    m_view->horizontalHeader()->setSectionResizeMode(LogModel::Type, QHeaderView::ResizeToContents);
    m_view->horizontalHeader()->setSectionResizeMode(LogModel::Source, QHeaderView::ResizeToContents);
    layout->addWidget(m_view, 1);

    connect(m_model, &LogModel::importantChanged, this, &LogTab::rebuildImportant);
    connect(m_model, &LogModel::entryAdded, this, [this](const LogEntry &e) {
        if (m_source->findData(e.source) < 0)
            updateSources();
    });
    rebuildImportant();
    updateSources();
}

int LogTab::importantCount() const
{
    return m_importantLayout->count();
}

void LogTab::rebuildImportant()
{
    while (QLayoutItem *item = m_importantLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    const QList<LogEntry> entries = m_model->importantEntries();
    // Newest first, as in the table.
    for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
        const LogEntry &e = *it;
        auto *message = new KMessageWidget;
        message->setMessageType(e.type == LogType::Error ? KMessageWidget::Error
                                : e.type == LogType::Warning ? KMessageWidget::Warning
                                                             : KMessageWidget::Information);
        message->setWordWrap(true);
        message->setText(u"<b>%1</b> (%2): %3"_s.arg(e.source.toHtmlEscaped(),
                                                     QLocale().toString(e.time, QLocale::ShortFormat),
                                                     e.text.toHtmlEscaped()));
        message->setCloseButtonVisible(false);
        if (!e.gameFolder.isEmpty()) {
            auto *open = new QAction(QIcon::fromTheme(u"go-next"_s), u"Open game"_s, message);
            connect(open, &QAction::triggered, this, [this, folder = e.gameFolder] { Q_EMIT openGameRequested(folder); });
            message->addAction(open);
        }
        auto *dismiss = new QAction(QIcon::fromTheme(u"dialog-close"_s), u"Dismiss"_s, message);
        connect(dismiss, &QAction::triggered, this, [this, id = e.id] { m_model->dismiss(id); });
        message->addAction(dismiss);
        m_importantLayout->addWidget(message);
    }
    m_important->setVisible(!entries.isEmpty());
}

void LogTab::updateSources()
{
    // Features first, then games, each A to Z (W8).
    static const QStringList features{u"SSU"_s, u"Scan"_s, u"Libraries"_s};
    QStringList present = m_model->sources();
    QStringList featureList, games;
    for (const QString &s : std::as_const(present))
        (features.contains(s) ? featureList : games).append(s);
    std::ranges::sort(featureList);
    std::ranges::sort(games, [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
    QStringList wanted = featureList + games;
    QStringList current;
    for (int i = 1; i < m_source->count(); ++i)
        current << m_source->itemData(i).toString();
    if (wanted == current && m_source->count() > 0)
        return;
    const QString selected = m_source->currentData().toString();
    const QSignalBlocker block(m_source);
    m_source->clear();
    m_source->addItem(u"All"_s, QString());
    for (const QString &s : std::as_const(wanted))
        m_source->addItem(s, s);
    m_source->setCurrentIndex(std::max(0, m_source->findData(selected)));
    m_proxy->setSource(m_source->currentData().toString());
}

} // namespace ssu
