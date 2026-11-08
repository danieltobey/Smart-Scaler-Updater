#include "GameUpgrader.h"
#include "ChoiceApplier.h"
#include "GameChoices.h"
#include "Log.h"
#include "Originals.h"
#include "Scan.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// Skip reasons remembered in GameChoices::loggedSkips, so each is logged once
// per game (U10).
const QString NoNvidiaReason = u"no NVIDIA"_s;
const QString WaitingReason = u"waiting"_s;

// The selectors only an NVIDIA card can use (U5).
bool isDlssSelector(const QString &selector)
{
    return selector == "DLSS"_L1 || selector == "DLSS FG"_L1 || selector == "DLSS RR"_L1;
}

// The game's selectors with upgradable files, in display order. Streamline
// (sl.*) has no selector, so it is never touched (U9).
QStringList selectorsOf(const ScannedGame &game)
{
    QStringList selectors;
    for (const QString &selector : Catalogue::selectors()) {
        const bool has = std::ranges::any_of(game.libraries.files, [&](const LibraryFile &f) {
            return f.entry && f.entry->role == LibraryRole::Upgradable && f.entry->selector == selector;
        });
        if (has)
            selectors.append(selector);
    }
    return selectors;
}

// "Easy Anti-Cheat", "Easy Anti-Cheat and BattlEye", "A, B and C".
QString joinNames(const QStringList &names)
{
    if (names.size() <= 1)
        return names.value(0);
    return names.first(names.size() - 1).join(u", "_s) + u" and "_s + names.last();
}

QStringList antiCheatsOf(const ScannedGame &game, const UpgradeContext &context)
{
    QStringList list = context.antiCheats ? context.antiCheats(game) : QStringList();
    list.sort();
    list.removeDuplicates();
    list.removeAll(QString());
    return list;
}

// U6: Steam is running the game (it or another app sharing its folder). Its
// log also names non-Steam shortcuts, by the same ID SSU gives them.
bool isRunning(const ScannedGame &game, const UpgradeContext &context)
{
    if (game.game.launcher != Launcher::Steam && game.game.launcher != Launcher::SteamShortcut)
        return false;
    if (context.steamRunning.contains(game.game.storeId))
        return true;
    return std::ranges::any_of(game.game.sharedStoreIds,
                               [&](const QString &id) { return context.steamRunning.contains(id); });
}

} // namespace

GameUpgrader::GameUpgrader(ChoiceApplier &applier, GameChoices &choices, Originals &originals)
    : m_applier(applier), m_choices(choices), m_originals(originals)
{
}

GameUpgradeResult GameUpgrader::upgrade(const ScannedGame &game, const UpgradeContext &context)
{
    GameUpgradeResult result;
    result.gameKey = gameKey(game.game);
    result.folder = game.game.folder;
    const QStringList selectors = selectorsOf(game);
    if (selectors.isEmpty())
        return result;
    const QString &key = result.gameKey;
    const LogScope scope(game.game.name, game.game.folder);

    // Each skip reason is logged once, and forgotten when it no longer applies.
    QStringList logged = m_choices.loggedSkips(key);
    const auto skipApplies = [&](const QString &reason, bool applies, const QString &message) {
        if (applies && !logged.contains(reason)) {
            qCInfo(lcLibraries).noquote() << message;
            logged.append(reason);
        } else if (!applies) {
            logged.removeAll(reason);
        }
    };
    const auto finish = [&] {
        m_choices.setLoggedSkips(key, logged);
        return result;
    };

    // U4: the first time the task finds a game's anti-cheat, it leaves the
    // game on Original: every selector still on Latest is set to Original,
    // which changes no file, since the files are the originals. Picking
    // Latest in the panel upgrades it from then on. A game already upgraded
    // then keeps what the user set (Daniel, rounds 2 and 3).
    result.antiCheats = antiCheatsOf(game, context);
    const bool firstFound = !result.antiCheats.isEmpty() && m_choices.knownAntiCheats(key).isEmpty();
    m_choices.setKnownAntiCheats(key, result.antiCheats);
    if (firstFound) {
        const QString names = joinNames(result.antiCheats);
        const QString verb = result.antiCheats.size() > 1 ? u"were"_s : u"was"_s;
        if (differsFromOriginals(m_originals, game)) {
            result.keptUpgrading = true;
            qCInfo(lcLibraries).noquote() << u"Kept upgrading: it was already upgraded when %1 %2 found"_s.arg(names, verb);
        } else {
            for (const QString &selector : selectors) {
                if (m_choices.choice(key, selector).kind == VersionChoice::Latest)
                    m_choices.setChoice(key, selector, VersionChoice::original());
            }
            qCInfo(lcLibraries).noquote()
                << u"Left on Original: %1. Upgrading may stop the game working online or get the account banned. "
                   "Pick Latest in the game's panel to upgrade it"_s.arg(names);
            result.outcome = GameUpgradeResult::SkippedAntiCheat;
            return finish();
        }
    }

    // U4: an anti-cheat game with nothing left on Latest stays as it is.
    if (skipsForAntiCheat(game, context)) {
        result.outcome = GameUpgradeResult::SkippedAntiCheat;
        return finish();
    }

    // U6: never while the launcher installs or updates the game, or while
    // Steam runs it. An update that is only pending doesn't stop it.
    const bool waiting = game.game.installState == InstallState::Busy || isRunning(game, context);
    skipApplies(WaitingReason, waiting, u"Waiting until the game closes; it will be upgraded at a later pass"_s);
    if (waiting) {
        result.outcome = GameUpgradeResult::Waiting;
        return finish();
    }
    ScannedGame idle = game;
    idle.game.installState = InstallState::Installed; // UpdatePending goes ahead (U6)

    for (const QString &selector : selectors) {
        // Locked versions and Original are the user's: never touched (U1).
        if (m_choices.choice(key, selector).kind != VersionChoice::Latest)
            continue;
        // U5: DLSS only with an NVIDIA card (or no readable card at all).
        if (isDlssSelector(selector) && !context.gpus.canUseDlss()) {
            result.skippedSelectors.append(selector);
            continue;
        }
        const ApplyResult applied = m_applier.apply(idle, selector);
        result.changes += applied.changes;
        switch (applied.status) {
        case ApplyResult::Done:
            break;
        case ApplyResult::NeedsDownload:
            // Latest only uses stored files (U2): nothing is fetched here.
            qCDebug(lcLibraries).noquote() << selector << "needs a download; left as it is";
            break;
        case ApplyResult::Waiting:
            if (result.outcome != GameUpgradeResult::Failed)
                result.outcome = GameUpgradeResult::Waiting;
            break;
        case ApplyResult::Failed:
            // Logged by the applier as an Important error.
            if (result.error.isEmpty())
                result.error = applied.error;
            result.outcome = GameUpgradeResult::Failed;
            break;
        }
    }
    skipApplies(NoNvidiaReason, !result.skippedSelectors.isEmpty(),
                u"%1 not upgraded: no NVIDIA graphics card"_s.arg(joinNames(result.skippedSelectors)));
    if (result.outcome == GameUpgradeResult::UpToDate && !result.changes.isEmpty())
        result.outcome = GameUpgradeResult::Upgraded;
    return finish();
}

QList<GameUpgradeResult> GameUpgrader::upgradeAll(const QList<ScannedGame> &games, const UpgradeContext &context,
                                                  const std::function<void(int done, int total)> &progress)
{
    QList<GameUpgradeResult> results;
    const int total = int(games.size());
    for (int i = 0; i < total; ++i) {
        results.append(upgrade(games.at(i), context));
        if (progress)
            progress(i + 1, total);
    }
    qCInfo(lcLibraries).noquote() << upgradeSummaryText(results);
    return results;
}

bool GameUpgrader::skipsForAntiCheat(const ScannedGame &game, const UpgradeContext &context) const
{
    if (antiCheatsOf(game, context).isEmpty())
        return false;
    const QString key = gameKey(game.game);
    if (m_choices.knownAntiCheats(key).isEmpty()) // first found: left on Original unless already upgraded
        return !differsFromOriginals(m_originals, game);
    return std::ranges::none_of(selectorsOf(game), [&](const QString &selector) {
        return m_choices.choice(key, selector).kind == VersionChoice::Latest;
    });
}

bool GameUpgrader::skipsForFilesPutBack(const ScannedGame &game) const
{
    const QString key = gameKey(game.game);
    const QStringList selectors = selectorsOf(game);
    return m_choices.filesPutBack(key) && !selectors.isEmpty() && std::ranges::none_of(selectors, [&](const QString &selector) {
        return m_choices.choice(key, selector).kind == VersionChoice::Latest;
    });
}

bool GameUpgrader::upgradeAvailable(const ScannedGame &game, const UpgradeContext &context) const
{
    const QStringList selectors = selectorsOf(game);
    if (selectors.isEmpty() || game.game.installState == InstallState::Busy || isRunning(game, context))
        return false;
    const QString key = gameKey(game.game);
    if (skipsForAntiCheat(game, context))
        return false;
    return std::ranges::any_of(selectors, [&](const QString &selector) {
        if (m_choices.choice(key, selector).kind != VersionChoice::Latest)
            return false;
        if (isDlssSelector(selector) && !context.gpus.canUseDlss())
            return false;
        return !m_applier.wouldChange(game, selector).isEmpty();
    });
}

QString upgradeSummaryText(const QList<GameUpgradeResult> &results)
{
    int games = 0;
    int files = 0;
    int failed = 0;
    int waiting = 0;
    for (const GameUpgradeResult &r : results) {
        if (r.outcome == GameUpgradeResult::Upgraded) {
            ++games;
            files += int(r.changes.size());
        } else if (r.outcome == GameUpgradeResult::Failed) {
            ++failed;
        } else if (r.outcome == GameUpgradeResult::Waiting) {
            ++waiting;
        }
    }
    QString text;
    if (games > 0) {
        text = u"Upgraded %1 %2 (%3 %4)"_s.arg(games)
                   .arg(games == 1 ? u"game"_s : u"games"_s)
                   .arg(files)
                   .arg(files == 1 ? u"file"_s : u"files"_s);
    } else if (failed == 0 && waiting == 0) {
        return u"All games are up to date"_s;
    } else {
        text = u"No games upgraded"_s;
    }
    if (failed > 0)
        text += u"; %1 couldn't be upgraded (see the log)"_s.arg(failed);
    if (waiting > 0)
        text += waiting == 1 ? u"; 1 waits until it closes"_s : u"; %1 wait until they close"_s.arg(waiting);
    return text;
}

} // namespace ssu
