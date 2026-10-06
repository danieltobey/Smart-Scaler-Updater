#pragma once

#include "LogModel.h"

#include <QSet>
#include <QSortFilterProxyModel>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QScrollArea;
class QTableView;
class QVBoxLayout;

namespace ssu {

// The Log tab's filters (spec 04 W8): types ticked, one source or all, text.
class LogProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit LogProxy(QObject *parent = nullptr);
    void setTypeShown(LogType type, bool shown);
    void setSource(const QString &source); // empty: all
    void setText(const QString &text);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QSet<int> m_hidden;
    QString m_source;
    QString m_text;
};

// The Log tab: Important area, filters, and every message newest first.
class LogTab : public QWidget {
    Q_OBJECT
public:
    explicit LogTab(LogModel *model, QWidget *parent = nullptr);

    LogProxy *proxy() const { return m_proxy; }
    QScrollArea *importantArea() const { return m_important; }
    // Important messages currently shown.
    int importantCount() const;

Q_SIGNALS:
    void openGameRequested(const QString &folder);

private:
    void rebuildImportant();
    void updateSources();

    LogModel *m_model;
    LogProxy *m_proxy;
    QScrollArea *m_important;
    QVBoxLayout *m_importantLayout;
    QComboBox *m_source;
    QLineEdit *m_text;
    QTableView *m_view;
};

} // namespace ssu
