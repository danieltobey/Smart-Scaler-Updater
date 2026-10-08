#pragma once

#include <QDateTime>
#include <QObject>
#include <QSettings>
#include <QStringList>

namespace ssu {

// SSU's settings and window state, saved at once in an INI file (spec 04 W10, W11).
class AppSettings : public QObject {
    Q_OBJECT
public:
    explicit AppSettings(const QString &path, QObject *parent = nullptr);

    static QString defaultPath();

    // True until the window has been shown once (spec 01 item 23).
    bool firstLaunch() const;
    void setLaunched();

    // Discovery settings (spec 02 items 12-13): changing one emits discoveryChanged.
    QStringList extraFolders() const;
    void setExtraFolders(const QStringList &folders);
    bool compatibilityMode() const;
    void setCompatibilityMode(bool on);

    // Scan for games is in Update All (spec 01 item 16).
    bool scanManual() const;
    void setScanManual(bool on);
    // Download newer libraries is in Update All (spec 05 S6, ticked by default).
    bool downloadManual() const;
    void setDownloadManual(bool on);
    // Upgrade games is in Update All (spec 07 U1, ticked by default).
    bool upgradeManual() const;
    void setUpgradeManual(bool on);

    // Warnings and errors logged up to this time have been seen (spec 04 item 16).
    QDateTime logReadUpTo() const;
    void setLogReadUpTo(const QDateTime &time);

    // Window state (W7): not settings, only remembered.
    QByteArray state(const QString &key) const;
    void setState(const QString &key, const QByteArray &value);
    bool flag(const QString &key, bool fallback) const;
    void setFlag(const QString &key, bool value);

Q_SIGNALS:
    void discoveryChanged();
    void scanManualChanged(bool on);
    void downloadManualChanged(bool on);
    void upgradeManualChanged(bool on);

private:
    QSettings m_settings;
};

} // namespace ssu
