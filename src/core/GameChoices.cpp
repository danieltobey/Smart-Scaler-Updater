#include "GameChoices.h"
#include "Log.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

QString choiceText(const VersionChoice &c)
{
    switch (c.kind) {
    case VersionChoice::Latest: return u"latest"_s;
    case VersionChoice::Original: return u"original"_s;
    case VersionChoice::Specific: return c.version.toString();
    }
    return {};
}

std::optional<VersionChoice> choiceFromText(const QString &text)
{
    if (text == "latest"_L1)
        return VersionChoice::latest();
    if (text == "original"_L1)
        return VersionChoice::original();
    if (const auto v = Version::fromString(text))
        return VersionChoice::specific(*v);
    return std::nullopt;
}

QString ratingText(Rating r)
{
    switch (r) {
    case Rating::Up: return u"up"_s;
    case Rating::Down: return u"down"_s;
    case Rating::None: break;
    }
    return {};
}

Rating ratingFromText(const QString &text)
{
    if (text == "up"_L1)
        return Rating::Up;
    if (text == "down"_L1)
        return Rating::Down;
    return Rating::None;
}

} // namespace

GameChoices::GameChoices(QString path) : m_path(path.isEmpty() ? defaultPath() : std::move(path)) {}

QString GameChoices::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/game-choices.json"_s;
}

bool GameChoices::load()
{
    QMutexLocker lock(&m_mutex);
    m_games.clear();
    QFile file(m_path);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't open" << m_path << ":" << file.errorString();
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value("format"_L1).toInt() != 1) {
        qCWarning(lcLibraries).noquote() << "Ignoring unreadable" << m_path;
        return false;
    }
    const QJsonObject games = root.value("games"_L1).toObject();
    for (auto g = games.begin(); g != games.end(); ++g) {
        GameData game;
        const QJsonObject selectors = g.value().toObject();
        for (auto s = selectors.begin(); s != selectors.end(); ++s) {
            const QJsonObject o = s.value().toObject();
            SelectorData data;
            data.choice = choiceFromText(o.value("choice"_L1).toString(u"latest"_s)).value_or(VersionChoice::latest());
            data.waiting = o.value("waiting"_L1).toBool();
            const QJsonObject versions = o.value("versions"_L1).toObject();
            for (auto v = versions.begin(); v != versions.end(); ++v) {
                const auto version = Version::fromString(v.key());
                if (!version)
                    continue;
                const QJsonObject vo = v.value().toObject();
                VersionData vd{vo.value("note"_L1).toString(), ratingFromText(vo.value("rating"_L1).toString())};
                if (!vd.note.isEmpty() || vd.rating != Rating::None)
                    data.versions.insert(*version, vd);
            }
            if (!data.isEmpty())
                game.insert(s.key(), data);
        }
        if (!game.isEmpty())
            m_games.insert(g.key(), game);
    }
    return true;
}

bool GameChoices::save() const
{
    QMutexLocker lock(&m_mutex);
    return saveLocked();
}

bool GameChoices::saveLocked() const
{
    QJsonObject games;
    for (auto g = m_games.begin(); g != m_games.end(); ++g) {
        QJsonObject selectors;
        for (auto s = g->begin(); s != g->end(); ++s) {
            QJsonObject o;
            if (s->choice.isLocked())
                o.insert("choice"_L1, choiceText(s->choice));
            if (s->waiting)
                o.insert("waiting"_L1, true);
            QJsonObject versions;
            for (auto v = s->versions.begin(); v != s->versions.end(); ++v) {
                QJsonObject vo;
                if (!v->note.isEmpty())
                    vo.insert("note"_L1, v->note);
                if (v->rating != Rating::None)
                    vo.insert("rating"_L1, ratingText(v->rating));
                versions.insert(v.key().toString(), vo);
            }
            if (!versions.isEmpty())
                o.insert("versions"_L1, versions);
            selectors.insert(s.key(), o);
        }
        games.insert(g.key(), selectors);
    }
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(lcLibraries).noquote() << "Can't write" << m_path << ":" << file.errorString();
        return false;
    }
    file.write(QJsonDocument(QJsonObject{{"format"_L1, 1}, {"games"_L1, games}}).toJson());
    return file.commit();
}

void GameChoices::changedLocked(const QString &gameKey, const QString &selector)
{
    const auto g = m_games.find(gameKey);
    if (g != m_games.end()) {
        const auto s = g->find(selector);
        if (s != g->end() && s->isEmpty())
            g->erase(s);
        if (g->isEmpty())
            m_games.erase(g);
    }
    saveLocked();
}

VersionChoice GameChoices::choice(const QString &gameKey, const QString &selector) const
{
    QMutexLocker lock(&m_mutex);
    return m_games.value(gameKey).value(selector).choice;
}

void GameChoices::setChoice(const QString &gameKey, const QString &selector, const VersionChoice &choice)
{
    QMutexLocker lock(&m_mutex);
    m_games[gameKey][selector].choice = choice;
    changedLocked(gameKey, selector);
}

bool GameChoices::isWaiting(const QString &gameKey, const QString &selector) const
{
    QMutexLocker lock(&m_mutex);
    return m_games.value(gameKey).value(selector).waiting;
}

void GameChoices::setWaiting(const QString &gameKey, const QString &selector, bool waiting)
{
    QMutexLocker lock(&m_mutex);
    m_games[gameKey][selector].waiting = waiting;
    changedLocked(gameKey, selector);
}

QList<std::pair<QString, QString>> GameChoices::waiting() const
{
    QMutexLocker lock(&m_mutex);
    QList<std::pair<QString, QString>> result;
    for (auto g = m_games.begin(); g != m_games.end(); ++g) {
        for (auto s = g->begin(); s != g->end(); ++s) {
            if (s->waiting)
                result.append({g.key(), s.key()});
        }
    }
    return result;
}

QString GameChoices::note(const QString &gameKey, const QString &selector, const Version &version) const
{
    QMutexLocker lock(&m_mutex);
    return m_games.value(gameKey).value(selector).versions.value(version).note;
}

void GameChoices::setNote(const QString &gameKey, const QString &selector, const Version &version, const QString &note)
{
    QMutexLocker lock(&m_mutex);
    auto &versions = m_games[gameKey][selector].versions;
    versions[version].note = note;
    if (note.isEmpty() && versions[version].rating == Rating::None)
        versions.remove(version);
    changedLocked(gameKey, selector);
}

Rating GameChoices::rating(const QString &gameKey, const QString &selector, const Version &version) const
{
    QMutexLocker lock(&m_mutex);
    return m_games.value(gameKey).value(selector).versions.value(version).rating;
}

void GameChoices::setRating(const QString &gameKey, const QString &selector, const Version &version, Rating rating)
{
    QMutexLocker lock(&m_mutex);
    auto &versions = m_games[gameKey][selector].versions;
    versions[version].rating = rating;
    if (rating == Rating::None && versions[version].note.isEmpty())
        versions.remove(version);
    changedLocked(gameKey, selector);
}

QSet<Version> GameChoices::annotatedVersions(const QString &gameKey, const QString &selector) const
{
    QMutexLocker lock(&m_mutex);
    const auto versions = m_games.value(gameKey).value(selector).versions;
    return QSet<Version>(versions.keyBegin(), versions.keyEnd());
}

QStringList GameChoices::gameKeys() const
{
    QMutexLocker lock(&m_mutex);
    return m_games.keys();
}

QSet<Version> GameChoices::lockedVersions(const QString &selector) const
{
    QMutexLocker lock(&m_mutex);
    QSet<Version> result;
    for (const GameData &game : m_games) {
        const auto s = game.constFind(selector);
        if (s != game.cend() && s->choice.kind == VersionChoice::Specific)
            result.insert(s->choice.version);
    }
    return result;
}

void GameChoices::removeGame(const QString &gameKey)
{
    QMutexLocker lock(&m_mutex);
    if (m_games.remove(gameKey))
        saveLocked();
}

} // namespace ssu
