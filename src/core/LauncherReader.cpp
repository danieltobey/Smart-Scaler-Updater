#include "LauncherReader.h"

#include <QDir>
#include <QFileInfo>

using namespace Qt::StringLiterals;

namespace ssu {

QString LauncherReader::home(QStringView relative) const
{
    return QDir(m_home).filePath(relative.toString());
}

QStringList LauncherReader::existingFolders(const QStringList &candidates)
{
    QStringList out;
    for (const QString &c : candidates) {
        const QString canonical = QFileInfo(c).canonicalFilePath();
        if (!canonical.isEmpty() && QFileInfo(canonical).isDir() && !out.contains(canonical))
            out << canonical;
    }
    return out;
}

} // namespace ssu
