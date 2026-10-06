#include "AppSettings.h"

#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ssu {

AppSettings::AppSettings(const QString &path, QObject *parent)
    : QObject(parent), m_settings(path, QSettings::IniFormat)
{
}

QString AppSettings::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/settings.ini"_s;
}

bool AppSettings::firstLaunch() const
{
    return !m_settings.value(u"window/launched"_s).toBool();
}

void AppSettings::setLaunched()
{
    m_settings.setValue(u"window/launched"_s, true);
}

bool AppSettings::showAllGames() const
{
    return m_settings.value(u"games/showAll"_s, false).toBool();
}

void AppSettings::setShowAllGames(bool on)
{
    m_settings.setValue(u"games/showAll"_s, on);
}

QStringList AppSettings::extraFolders() const
{
    return m_settings.value(u"discovery/extraFolders"_s).toStringList();
}

void AppSettings::setExtraFolders(const QStringList &folders)
{
    if (folders == extraFolders())
        return;
    m_settings.setValue(u"discovery/extraFolders"_s, folders);
    Q_EMIT discoveryChanged();
}

bool AppSettings::compatibilityMode() const
{
    return m_settings.value(u"discovery/compatibilityMode"_s, false).toBool();
}

void AppSettings::setCompatibilityMode(bool on)
{
    if (on == compatibilityMode())
        return;
    m_settings.setValue(u"discovery/compatibilityMode"_s, on);
    Q_EMIT discoveryChanged();
}

bool AppSettings::scanManual() const
{
    return m_settings.value(u"tasks/scan/manual"_s, true).toBool();
}

void AppSettings::setScanManual(bool on)
{
    if (on == scanManual())
        return;
    m_settings.setValue(u"tasks/scan/manual"_s, on);
    Q_EMIT scanManualChanged(on);
}

bool AppSettings::downloadManual() const
{
    return m_settings.value(u"tasks/download/manual"_s, true).toBool();
}

void AppSettings::setDownloadManual(bool on)
{
    if (on == downloadManual())
        return;
    m_settings.setValue(u"tasks/download/manual"_s, on);
    Q_EMIT downloadManualChanged(on);
}

QDateTime AppSettings::logReadUpTo() const
{
    return m_settings.value(u"log/readUpTo"_s).toDateTime();
}

void AppSettings::setLogReadUpTo(const QDateTime &time)
{
    m_settings.setValue(u"log/readUpTo"_s, time);
}

QByteArray AppSettings::state(const QString &key) const
{
    return m_settings.value(u"window/"_s + key).toByteArray();
}

void AppSettings::setState(const QString &key, const QByteArray &value)
{
    m_settings.setValue(u"window/"_s + key, value);
}

bool AppSettings::flag(const QString &key, bool fallback) const
{
    return m_settings.value(u"window/"_s + key, fallback).toBool();
}

void AppSettings::setFlag(const QString &key, bool value)
{
    m_settings.setValue(u"window/"_s + key, value);
}

} // namespace ssu
