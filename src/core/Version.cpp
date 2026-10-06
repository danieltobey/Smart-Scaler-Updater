#include "Version.h"

#include <QStringList>
#include <QStringTokenizer>

using namespace Qt::StringLiterals;

namespace ssu {

QString Version::toString() const
{
    return u"%1.%2.%3.%4"_s.arg(parts[0]).arg(parts[1]).arg(parts[2]).arg(parts[3]);
}

QString Version::toShortString(bool fourthIsBuild) const
{
    int count = fourthIsBuild ? 3 : 4;
    while (count > 3 && parts[count - 1] == 0)
        --count;
    QStringList out;
    for (int i = 0; i < count; ++i)
        out << QString::number(parts[i]);
    return out.join(u'.');
}

std::optional<Version> Version::fromString(QStringView text)
{
    Version v;
    int i = 0;
    for (QStringView part : QStringTokenizer(text, u'.')) {
        if (i == 4)
            return std::nullopt;
        bool ok = false;
        const uint n = part.toUInt(&ok);
        if (!ok || n > 0xFFFF)
            return std::nullopt;
        v.parts[i++] = quint16(n);
    }
    if (i == 0)
        return std::nullopt;
    return v;
}

} // namespace ssu
