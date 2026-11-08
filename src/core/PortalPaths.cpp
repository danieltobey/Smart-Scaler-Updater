#include "PortalPaths.h"
#include "Log.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <memory>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

// Captures the document id, the exported item's name, and the rest.
const QRegularExpression &portalPattern()
{
    static const QRegularExpression re(u"^/run/(?:flatpak|user/\\d+)/doc/([^/]+)/([^/]+)(/.*)?$"_s);
    return re;
}

} // namespace

bool isPortalPath(const QString &path)
{
    return portalPattern().match(QDir::cleanPath(path)).hasMatch();
}

QString hostPath(const QString &path, const DocumentHostPaths &lookup)
{
    const QRegularExpressionMatch m = portalPattern().match(QDir::cleanPath(path));
    if (!m.hasMatch() || !lookup)
        return path;
    const QString host = lookup(m.captured(1));
    if (host.isEmpty())
        return path;
    return QDir::cleanPath(host + m.captured(3));
}

DocumentHostPaths portalHostPaths()
{
    auto cache = std::make_shared<QHash<QString, QString>>();
    return [cache](const QString &id) -> QString {
        if (const auto it = cache->constFind(id); it != cache->constEnd())
            return *it;
        QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.portal.Documents"_s,
                                                           u"/org/freedesktop/portal/documents"_s,
                                                           u"org.freedesktop.portal.Documents"_s, u"GetHostPaths"_s);
        call << QStringList{id};
        const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 2000);
        QString host;
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            QMap<QString, QByteArray> paths;
            reply.arguments().constFirst().value<QDBusArgument>() >> paths;
            QByteArray bytes = paths.value(id);
            while (bytes.endsWith('\0'))
                bytes.chop(1);
            host = QFile::decodeName(bytes);
        } else {
            qCWarning(lcApp).noquote() << "The document portal doesn't know" << id << ":" << reply.errorMessage();
        }
        cache->insert(id, host);
        return host;
    };
}

} // namespace ssu
