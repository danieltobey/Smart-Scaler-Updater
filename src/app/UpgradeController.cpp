#include "UpgradeController.h"
#include "ChoiceController.h"
#include "LaunchOptions.h"
#include "LauncherReader.h"
#include "SteamReader.h"
#include "SteamRunning.h"

#include <QCollator>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// U4: the folder check's anti-cheats and the list's together. The folder
// check's plain "anti-cheat" (only a file name said so) goes when a name is known.
QStringList combinedAntiCheats(const ScannedGame &game, const AntiCheatList &list)
{
    QStringList all = game.libraries.antiCheatFiles + list.antiCheats(game.game);
    all.removeDuplicates();
    if (all.size() > 1)
        all.removeAll(u"anti-cheat"_s);
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::sort(all, [&](const QString &a, const QString &b) { return collator.compare(a, b) < 0; });
    return all;
}

} // namespace

UpgradeController::UpgradeController(ChoiceController *choices, LibraryRecords *records, QString home,
                                     QString sysRoot, QString antiCheatList, QObject *parent)
    : QObject(parent), m_choices(choices), m_records(records), m_home(std::move(home)),
      m_sysRoot(std::move(sysRoot)), m_listPath(std::move(antiCheatList)), m_list(AntiCheatList::load(m_listPath)),
      m_gpus(readGpuVendors(m_sysRoot))
{
}

UpgradeController::~UpgradeController()
{
    if (m_thread)
        m_thread->wait();
}

GpuVendors UpgradeController::readGpus()
{
    m_gpus = readGpuVendors(m_sysRoot);
    return m_gpus;
}

QStringList UpgradeController::antiCheats(const ScannedGame &game) const
{
    return combinedAntiCheats(game, m_list);
}

QHash<QString, UpgradeStatus> UpgradeController::statuses(const QList<ScannedGame> &games)
{
    UpgradeContext context;
    context.gpus = m_gpus;
    context.antiCheats = [this](const ScannedGame &g) { return antiCheats(g); };

    QHash<QString, UpgradeStatus> out;
    m_choices->withApplier(nullptr, [&](ChoiceApplier &applier) {
        const GameUpgrader upgrader(applier, m_choices->choices(), m_choices->originals());
        for (const ScannedGame &g : games) {
            if (g.libraries.isEmpty())
                continue;
            UpgradeStatus status = UpgradeStatus::None;
            if (m_updating.contains(g.game.folder))
                status = UpgradeStatus::WaitingForUpdate;
            else if (m_waiting.contains(g.game.folder))
                status = UpgradeStatus::Waiting;
            else if (upgrader.skipsForAntiCheat(g, context))
                status = UpgradeStatus::SkippedAntiCheat; // whether or not it is up to date (Daniel, 2026-10-10)
            else if (upgrader.skipsForFilesPutBack(g))
                status = UpgradeStatus::SkippedFilesPutBack;
            else if (upgrader.upgradeAvailable(g, context))
                status = UpgradeStatus::Available;
            if (status != UpgradeStatus::None)
                out.insert(g.game.folder, status);
        }
    });
    return out;
}

bool UpgradeController::leftForAntiCheat(const ScannedGame &game)
{
    UpgradeContext context;
    context.gpus = m_gpus;
    context.antiCheats = [this](const ScannedGame &g) { return antiCheats(g); };
    bool left = false;
    m_choices->withApplier(nullptr, [&](ChoiceApplier &applier) {
        left = GameUpgrader(applier, m_choices->choices(), m_choices->originals()).skipsForAntiCheat(game, context);
    });
    return left;
}

void UpgradeController::start(const QList<ScannedGame> &games)
{
    if (m_thread)
        return;
    QList<ScannedGame> withLibraries;
    for (const ScannedGame &g : games) {
        if (!g.libraries.isEmpty())
            withLibraries.append(g);
    }
    // Read again at each run: a card added or removed, a newer list (U4.2).
    readGpus();
    m_list = AntiCheatList::load(m_listPath);
    m_thread = QThread::create([this, games = std::move(withLibraries), list = m_list, gpus = m_gpus]() mutable {
        // U6: never while Steam installs or updates a game. The games may come
        // from the saved scan, whose install state isn't known: Steam's
        // manifests say what it is now. Other launchers keep what the scan said.
        for (ScannedGame &g : games) {
            if (g.game.launcher == Launcher::Steam) {
                if (const auto state = readSteamInstallState(g.game.folder, g.game.storeId))
                    g.game.installState = *state;
            }
        }
        QSet<QString> busy;
        for (const ScannedGame &g : std::as_const(games)) {
            if (g.game.installState == InstallState::Busy)
                busy.insert(g.game.folder);
        }
        UpgradeContext context;
        context.gpus = gpus;
        // U6: Steam's process log, read now that the task has permission.
        for (const QString &root : steamRoots(m_home))
            context.steamRunning.unite(readSteamRunning(root));
        context.antiCheats = [&list](const ScannedGame &g) { return combinedAntiCheats(g, list); };

        QList<GameUpgradeResult> results;
        m_choices->withApplier(m_records, [&](ChoiceApplier &applier) {
            GameUpgrader upgrader(applier, m_choices->choices(), m_choices->originals());
            results = upgrader.upgradeAll(games, context, [this](int done, int total) {
                Q_EMIT progress(done, total); // queued to the GUI thread
            });
        });
        // The changed games, scanned again for the table and panel.
        for (const GameUpgradeResult &r : std::as_const(results)) {
            if (r.changes.isEmpty())
                continue;
            const auto it = std::ranges::find_if(games, [&](const ScannedGame &g) {
                return r.folder.isEmpty() ? gameKey(g.game) == r.gameKey : g.game.folder == r.folder;
            });
            if (it != games.end())
                Q_EMIT gameUpdated(m_choices->rescan(*it));
        }
        m_results = std::move(results); // read on this object's thread once the task's thread ends
        m_busyAtRun = std::move(busy);
    });
    m_thread->setObjectName(u"ssu-upgrade"_s);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread = nullptr;
        const QList<GameUpgradeResult> results = std::exchange(m_results, {});
        const QSet<QString> busy = std::exchange(m_busyAtRun, {});
        m_waiting.clear();
        m_updating.clear();
        for (const GameUpgradeResult &r : results) {
            if (r.outcome == GameUpgradeResult::Waiting)
                (busy.contains(r.folder) ? m_updating : m_waiting).insert(r.folder);
        }
        Q_EMIT finished(results);
    });
    Q_EMIT started();
    m_thread->start();
}

QHash<QString, QString> readLaunchOptions(const QString &home)
{
    QHash<QString, QString> all;
    for (const QString &root : steamRoots(home)) {
        const QHash<QString, QString> options = readSteamLaunchOptions(root);
        for (auto it = options.cbegin(); it != options.cend(); ++it) {
            if (!all.contains(it.key()))
                all.insert(it.key(), it.value());
        }
    }
    return all;
}

QString noNvidiaText()
{
    return u"Not upgraded: no NVIDIA graphics card"_s;
}

void addUpgradeNotes(QList<SelectorRow> &rows, const ScannedGame &game, const GpuVendors &gpus,
                     const QHash<QString, QString> &launchOptions)
{
    static const QStringList dlss{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s};
    const QString options = game.game.launcher == Launcher::Steam ? launchOptions.value(game.game.storeId) : QString();
    const QList<LaunchUpgrade> upgrades =
        options.isEmpty() ? QList<LaunchUpgrade>() : findLaunchUpgrades(options, game.game.compatTool);
    for (SelectorRow &row : rows) {
        const bool onLatest = row.current >= 0 && row.current < row.entries.size()
                              && row.entries.at(row.current).kind == SelectorEntry::Latest;
        if (onLatest && !gpus.canUseDlss() && dlss.contains(row.selector))
            row.notes << noNvidiaText();
        for (const LaunchUpgrade &upgrade : upgrades) {
            if (upgrade.selectors.contains(row.selector))
                row.notes << launchUpgradeText(upgrade, row.selector);
        }
    }
}

QString upgradeProgressText(int done, int total)
{
    if (total <= 0)
        return u"Upgrading games…"_s;
    return u"Upgrading games… %1 of %2"_s.arg(done).arg(total);
}

} // namespace ssu
