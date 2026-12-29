#include "LaunchOptions.h"
#include "KeyValues.h"
#include "Log.h"

#include <QDir>
#include <QFileInfo>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

struct KnownOption {
    QLatin1StringView variable;
    QStringList selectors;
    bool anyProton; // works on every Proton (NVIDIA's driver does it), not only the ones bundling umu-protonfixes
};

const QList<KnownOption> &knownOptions()
{
    static const QStringList dlss{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s};
    static const QStringList fsr{u"FSR"_s};
    static const QList<KnownOption> list{
        {"PROTON_DLSS_UPGRADE"_L1, dlss, false},
        {"PROTON_XESS_UPGRADE"_L1, {u"XeSS"_s, u"XeSS FG"_s}, false},
        {"PROTON_FFX3_UPGRADE"_L1, fsr, false},
        {"PROTON_FFX4_UPGRADE"_L1, fsr, false},
        {"PROTON_FSR4_UPGRADE"_L1, fsr, false},
        {"PROTON_FSR4_RDNA3_UPGRADE"_L1, fsr, false},
        {"PROTON_MLFG_UPGRADE"_L1, fsr, false},
        {"PROTON_ENABLE_NGX_UPDATER"_L1, dlss, true},
    };
    return list;
}

// The Protons that bundle umu-protonfixes, which reads PROTON_*_UPGRADE.
bool supportsProtonUpgrades(const QString &compatTool)
{
    for (const auto prefix : {"GE-Proton"_L1, "Proton-CachyOS"_L1, "Proton-EM"_L1})
        if (compatTool.startsWith(prefix, Qt::CaseInsensitive))
            return true;
    return false;
}

// The words of the launch options before %command%, unquoted as a shell
// would. Without %command%, Steam adds the options to the game's own command
// line, so they set no variables and nothing is returned.
QStringList wordsBeforeCommand(const QString &options)
{
    QStringList words;
    QString word;
    bool inWord = false;
    const auto endWord = [&] {
        if (inWord)
            words << word;
        word.clear();
        inWord = false;
    };
    for (qsizetype i = 0; i < options.size(); ++i) {
        const QChar c = options.at(i);
        if (c.isSpace()) {
            endWord();
        } else if (c == u'\'') {
            inWord = true;
            const qsizetype close = options.indexOf(u'\'', i + 1);
            const qsizetype end = close < 0 ? options.size() : close;
            word += QStringView(options).sliced(i + 1, end - i - 1);
            i = end;
        } else if (c == u'"') {
            inWord = true;
            for (++i; i < options.size() && options.at(i) != u'"'; ++i) {
                if (options.at(i) == u'\\' && i + 1 < options.size()
                    && QStringView(u"\"\\$`").contains(options.at(i + 1)))
                    ++i;
                word += options.at(i);
            }
        } else if (c == u'\\' && i + 1 < options.size()) {
            inWord = true;
            word += options.at(++i);
        } else {
            inWord = true;
            word += c;
        }
    }
    endWord();
    for (qsizetype i = 0; i < words.size(); ++i)
        if (words.at(i).contains(u"%command%"_s))
            return words.first(i);
    return {};
}

} // namespace

QHash<QString, QString> readSteamLaunchOptions(const QString &steamRoot)
{
    QHash<QString, QString> options;
    const QDir userdata(steamRoot + u"/userdata"_s);
    for (const QString &user : userdata.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString path = userdata.filePath(user + u"/config/localconfig.vdf"_s);
        if (!QFileInfo::exists(path))
            continue;
        QString error;
        const auto vdf = readKeyValuesFile(path, parseTextKeyValues, &error);
        if (!vdf) {
            qCWarning(lcDiscovery).noquote() << "Steam: can't read" << path << ":" << error;
            continue;
        }
        const KvNode *apps = vdf->find({u"UserLocalConfigStore", u"Software", u"Valve", u"Steam", u"apps"});
        if (!apps)
            continue;
        for (const KvNode &app : apps->children) {
            const QString value = app.valueOf(u"LaunchOptions").trimmed();
            if (!value.isEmpty() && !options.contains(app.key))
                options.insert(app.key, value);
        }
    }
    return options;
}

QList<LaunchUpgrade> findLaunchUpgrades(const QString &options, const QString &compatTool)
{
    // Variable assignments (NAME=value) before %command%; the last one wins.
    QHash<QString, QString> variables;
    for (const QString &word : wordsBeforeCommand(options)) {
        const qsizetype eq = word.indexOf(u'=');
        if (eq > 0)
            variables.insert(word.first(eq), word.sliced(eq + 1));
    }
    QList<LaunchUpgrade> found;
    const bool supported = supportsProtonUpgrades(compatTool);
    for (const KnownOption &known : knownOptions()) {
        const auto it = variables.constFind(QString(known.variable));
        if (it == variables.constEnd() || it->isEmpty() || *it == u"0")
            continue;
        found.append({QString(known.variable), known.selectors, known.anyProton || supported});
    }
    return found;
}

QString launchUpgradeText(const LaunchUpgrade &upgrade, const QString &selector)
{
    if (upgrade.variable == u"PROTON_ENABLE_NGX_UPDATER")
        return u"NVIDIA's driver replaces DLSS when the game starts (%1); this choice has no effect while that option is set."_s
            .arg(upgrade.variable);
    if (!upgrade.hasEffect)
        return u"%1 has no effect on Valve's Proton."_s.arg(upgrade.variable);
    const QString s = selector.isEmpty() ? upgrade.selectors.value(0) : selector;
    const QString brand = s.startsWith(u"DLSS") ? u"DLSS"_s : s.startsWith(u"XeSS") ? u"XeSS"_s : u"FSR"_s;
    return u"Proton replaces %1 when the game starts (%2); this choice has no effect while that option is set."_s
        .arg(brand, upgrade.variable);
}

} // namespace ssu
