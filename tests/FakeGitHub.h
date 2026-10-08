#pragma once

// A stand-in for GitHub serving recorded responses (tests/fixtures/github) and
// chosen file contents, for tests of the vendor release lists and downloads.
// Never touches the network.

#include "LibrarySources.h"
#include "TestSupport.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QStringList>
#include <QUrl>

namespace ssu::test {

using namespace Qt::StringLiterals;

inline const QString DlssRepo = u"NVIDIA/DLSS"_s;
inline const QString FsrRepo = u"GPUOpen-LibrariesAndSDKs/FidelityFX-SDK"_s;
inline const QString Api = u"https://api.github.com/repos/"_s;
inline const QString Raw = u"https://raw.githubusercontent.com/"_s;
inline const QString DlssCommits = Api + u"NVIDIA/DLSS/commits?path=lib/Windows_x86_64/rel&per_page=100"_s;
inline const QString FsrSetCommits = Api + u"GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/commits?path=Kits/FidelityFX/signedbin&per_page=100"_s;
inline const QByteArray CommitsEtag = "W/\"commits-1\"";

inline QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

inline QByteArray recorded(const QString &name)
{
    return readFile(test::fixturesDir() + u"/github/"_s + name);
}

inline QByteArray realDll(const QString &name)
{
    return readFile(test::fixturesDir() + u"/real-dlls/"_s + name);
}

inline QString fullCommit(const QString &recording, const QString &prefix)
{
    for (const QJsonValue &v : QJsonDocument::fromJson(recorded(recording)).array()) {
        const QString sha = v.toObject().value("sha"_L1).toString();
        if (sha.startsWith(prefix))
            return sha;
    }
    return {};
}

// A folder listing (contents API) holding one file with this content.
inline QJsonObject listed(const QString &folder, const QString &name, const QByteArray &file)
{
    return {{"name"_L1, name}, {"path"_L1, folder + u'/' + name}, {"type"_L1, u"file"_s},
            {"sha"_L1, gitBlobSha(file)}, {"size"_L1, file.size()}};
}

// Commits of NVIDIA/DLSS's rel folder, from the recorded list.
inline const QString C310_9_1 = fullCommit(u"dlss-commits-rel.json"_s, u"374959484e"_s);
inline const QString C310_7_0 = fullCommit(u"dlss-commits-rel.json"_s, u"a291cc7d2c"_s);
inline const QString C310_6_0 = fullCommit(u"dlss-commits-rel.json"_s, u"d1bef2006b"_s);
inline const QString C310_5_3 = fullCommit(u"dlss-commits-rel.json"_s, u"982b0d19f9"_s);

class FakeGitHub {
public:
    struct Route {
        int status = 200;
        QByteArray body;
    };
    void route(const QString &url, const Route &r)
    {
        QMutexLocker lock(&m_mutex);
        m_routes.insert(url, r);
    }
    QStringList requested() const
    {
        QMutexLocker lock(&m_mutex);
        return m_requested;
    }
    qsizetype count(const QString &prefix) const
    {
        return std::ranges::count_if(requested(), [&](const QString &u) { return u.startsWith(prefix); });
    }
    void clearLog()
    {
        QMutexLocker lock(&m_mutex);
        m_requested.clear();
    }

    HttpReply serve(const QUrl &url, const QByteArray &etag, qint64 from = -1, qint64 length = 0)
    {
        const QString key = url.toString();
        Route r;
        {
            QMutexLocker lock(&m_mutex);
            m_requested.append(key);
            const auto it = m_routes.constFind(key);
            if (it == m_routes.cend())
                return {404, {}, {}, {}, false};
            r = *it;
        }
        HttpReply reply;
        reply.status = r.status;
        if (r.status != 200)
            return reply;
        if (key.contains(u"/commits?"_s)) {
            reply.etag = CommitsEtag;
            if (etag == CommitsEtag) {
                reply.status = 304;
                return reply;
            }
        }
        if (from >= 0) {
            reply.status = 206;
            reply.totalSize = r.body.size();
            reply.body = r.body.mid(from, length);
            return reply;
        }
        reply.body = r.body;
        return reply;
    }

private:
    mutable QMutex m_mutex;
    QHash<QString, Route> m_routes;
    QStringList m_requested;
};

class FakeHttp : public Http {
public:
    explicit FakeHttp(FakeGitHub &server) : m_server(server) {}
    HttpReply get(const QUrl &url, const QByteArray &etag) override { return m_server.serve(url, etag); }
    HttpReply download(const QUrl &url, QIODevice *out, const std::function<void(qint64)> &received) override
    {
        HttpReply r = m_server.serve(url, {});
        if (r.status == 200) {
            out->write(r.body);
            if (received)
                received(r.body.size());
            r.body.clear();
        }
        return r;
    }
    HttpReply getRange(const QUrl &url, qint64 from, qint64 length) override
    {
        return m_server.serve(url, {}, from, length);
    }

private:
    FakeGitHub &m_server;
};

inline QString dlssRaw(const QString &commit, const QString &name)
{
    return Raw + DlssRepo + u'/' + commit + u"/lib/Windows_x86_64/rel/"_s + name;
}


} // namespace ssu::test
