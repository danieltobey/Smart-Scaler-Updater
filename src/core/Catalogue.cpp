#include "Catalogue.h"
#include "Log.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

namespace ssu {

QString CatalogueEntry::familyFor(const Version &v) const
{
    QString label;
    for (const FamilyLabel &f : family) {
        if (v >= f.from)
            label = f.label;
    }
    return label;
}

const QStringList &Catalogue::columns()
{
    static const QStringList list{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s, u"FSR"_s,
                                  u"FSR FG"_s, u"XeSS"_s, u"XeSS FG"_s};
    return list;
}

const QStringList &Catalogue::selectors()
{
    static const QStringList list{u"DLSS"_s, u"DLSS FG"_s, u"DLSS RR"_s, u"FSR"_s, u"XeSS"_s, u"XeSS FG"_s};
    return list;
}

std::optional<Catalogue> Catalogue::fromJson(const QByteArray &json, QString *error)
{
    auto fail = [error](const QString &message) -> std::optional<Catalogue> {
        if (error)
            *error = message;
        return std::nullopt;
    };

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (!doc.isObject())
        return fail(parseError.errorString());
    const QJsonObject root = doc.object();
    if (root.value("format"_L1).toInt() != 1)
        return fail(u"unsupported catalogue format"_s);

    Catalogue c;
    c.m_version = root.value("version"_L1).toString();
    for (const QJsonValue &value : root.value("libraries"_L1).toArray()) {
        const QJsonObject o = value.toObject();
        CatalogueEntry e;
        e.name = o.value("name"_L1).toString().toLower();
        e.brand = o.value("brand"_L1).toString();
        e.feature = o.value("feature"_L1).toString();
        const QString role = o.value("role"_L1).toString();
        if (role == "upgradable"_L1)
            e.role = LibraryRole::Upgradable;
        else if (role == "streamline"_L1)
            e.role = LibraryRole::Streamline;
        else if (role == "shown"_L1)
            e.role = LibraryRole::ShownOnly;
        else
            return fail(u"library %1 has unknown role '%2'"_s.arg(e.name, role));
        e.column = o.value("column"_L1).toString();
        if (!e.column.isEmpty() && !columns().contains(e.column))
            return fail(u"library %1 has unknown column '%2'"_s.arg(e.name, e.column));
        if (e.role == LibraryRole::Upgradable) {
            e.selector = o.value("selector"_L1).toString(e.column);
            if (!e.selector.isEmpty() && !selectors().contains(e.selector))
                return fail(u"library %1 has unknown selector '%2'"_s.arg(e.name, e.selector));
        }
        e.fourthIsBuild = o.value("fourthIsBuild"_L1).toBool();
        for (const QJsonValue &f : o.value("family"_L1).toArray()) {
            const auto from = Version::fromString(f["from"_L1].toString());
            if (!from)
                return fail(u"library %1 has a bad family version"_s.arg(e.name));
            e.family.append({*from, f["label"_L1].toString()});
        }
        std::ranges::sort(e.family, {}, &FamilyLabel::from);
        if (e.name.isEmpty() || e.brand.isEmpty())
            return fail(u"a library entry has no name or brand"_s);
        if (c.m_byName.contains(e.name))
            return fail(u"library %1 is listed twice"_s.arg(e.name));
        c.m_byName.insert(e.name, c.m_entries.size());
        c.m_entries.append(std::move(e));
    }
    if (c.m_entries.isEmpty())
        return fail(u"the catalogue lists no libraries"_s);
    return c;
}

const Catalogue &Catalogue::builtIn()
{
    static const Catalogue catalogue = [] {
        QFile file(u":/ssu/catalogue.json"_s);
        if (!file.open(QIODevice::ReadOnly))
            qFatal("built-in catalogue missing");
        QString error;
        auto c = fromJson(file.readAll(), &error);
        if (!c)
            qFatal("built-in catalogue invalid: %s", qPrintable(error));
        return std::move(*c);
    }();
    return catalogue;
}

Catalogue Catalogue::load(const QString &downloadedPath)
{
    QFile file(downloadedPath);
    if (!downloadedPath.isEmpty() && file.open(QIODevice::ReadOnly)) {
        QString error;
        if (auto c = fromJson(file.readAll(), &error))
            return std::move(*c);
        qCWarning(lcLibraries).noquote() << "Ignoring downloaded catalogue" << downloadedPath << ":" << error;
    }
    return builtIn();
}

const CatalogueEntry *Catalogue::match(QStringView fileName) const
{
    const auto it = m_byName.constFind(fileName.toString().toLower());
    return it == m_byName.cend() ? nullptr : &m_entries[*it];
}

} // namespace ssu
