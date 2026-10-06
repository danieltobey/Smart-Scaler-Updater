#include "GameWriter.h"
#include "Log.h"
#include "Originals.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>

#include <filesystem>
#include <optional>
#include <system_error>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

// Copies `source` to a temporary file beside `target`, checks it, gives it
// `permissions` (and `modified`, when set), then renames it over `target` (V7).
bool placeFile(const QString &source, const QString &target, const QString &expectedSha256,
               QFileDevice::Permissions permissions, std::optional<qint64> modified, QString *error)
{
    const QFileInfo targetInfo(target);
    const QString temporary = targetInfo.path() + u"/."_s + targetInfo.fileName() + u".ssu-new"_s;
    QFile::remove(temporary); // left over from an interrupted write
    const auto fail = [&](const QString &text) {
        QFile::remove(temporary);
        setError(error, text);
        return false;
    };
    if (!QFile::copy(source, temporary))
        return fail(u"can't write %1"_s.arg(temporary));
    {
        QFile file(temporary);
        if (!file.open(QIODevice::ReadWrite) || ::fsync(file.handle()) != 0)
            return fail(u"can't write %1"_s.arg(temporary));
        if (modified
            && !file.setFileTime(QDateTime::fromMSecsSinceEpoch(*modified, QTimeZone::UTC),
                                 QFileDevice::FileModificationTime))
            return fail(u"can't set the modification time of %1"_s.arg(temporary));
    }
    if (fileSha256(temporary) != expectedSha256)
        return fail(u"the copy written to %1 doesn't match its source"_s.arg(temporary));
    if (!QFile::setPermissions(temporary, permissions))
        return fail(u"can't set the permissions of %1"_s.arg(temporary));
    std::error_code ec;
    std::filesystem::rename(temporary.toStdString(), target.toStdString(), ec);
    if (ec)
        return fail(u"can't replace %1: %2"_s.arg(target, QString::fromStdString(ec.message())));
    return true;
}

qint64 modifiedMs(const QString &path)
{
    return QFileInfo(path).lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
}

} // namespace

bool GameWriter::install(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
                         const QString &sourceFile, QString *error)
{
    if (!isSafeRelativePath(relativePath)) {
        setError(error, u"unsafe path %1"_s.arg(relativePath));
        return false;
    }
    const QString target = gameFolder + u'/' + relativePath;
    const QString sourceSha = fileSha256(sourceFile);
    if (sourceSha.isEmpty()) {
        setError(error, u"can't read %1"_s.arg(sourceFile));
        return false;
    }
    if (!m_originals.keep(gameKey, gameFolder, relativePath, error))
        return false;
    const auto original = m_originals.find(gameKey, relativePath);
    if (!original) {
        setError(error, u"no original kept for %1"_s.arg(relativePath));
        return false;
    }

    if (QFileInfo(target).isFile() && fileSha256(target) == sourceSha) {
        // Already there: nothing to write.
    } else {
        const QFileDevice::Permissions permissions =
            QFileInfo::exists(target) ? QFile::permissions(target)
                                      : (QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser
                                         | QFileDevice::WriteUser | QFileDevice::ReadGroup | QFileDevice::ReadOther);
        if (!placeFile(sourceFile, target, sourceSha, permissions, std::nullopt, error))
            return false;
    }
    if (!original->absent && original->sha256 == sourceSha)
        m_originals.setInstalled(gameKey, relativePath, {}, 0, 0); // that's the original
    else
        m_originals.setInstalled(gameKey, relativePath, sourceSha, QFileInfo(target).size(), modifiedMs(target));
    return true;
}

bool GameWriter::restore(const QString &gameKey, const QString &gameFolder, const QString &relativePath,
                         QString *error)
{
    if (!isSafeRelativePath(relativePath)) {
        setError(error, u"unsafe path %1"_s.arg(relativePath));
        return false;
    }
    const auto original = m_originals.find(gameKey, relativePath);
    if (!original)
        return true; // SSU never changed it
    const QString target = gameFolder + u'/' + relativePath;
    if (original->absent) {
        if (QFileInfo::exists(target) && !QFile::remove(target)) {
            setError(error, u"can't remove %1"_s.arg(target));
            return false;
        }
    } else {
        if (!m_originals.check(*original, error))
            return false;
        // A copy, not a link: the kept file must stay independent of the game's.
        if (!placeFile(m_originals.filePath(*original), target, original->sha256, original->permissions,
                       original->modified, error))
            return false;
    }
    m_originals.setInstalled(gameKey, relativePath, {}, 0, 0);
    return true;
}

} // namespace ssu
