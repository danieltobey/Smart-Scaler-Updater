#pragma once

#include <QString>
#include <functional>

namespace ssu {

// A path the Flatpak document portal hands out instead of the real one
// (spec 04 W10): /run/flatpak/doc/<id>/<name>/… or /run/user/<uid>/doc/<id>/<name>/….
bool isPortalPath(const QString &path);

// Gives a document id's real path, or an empty string when unknown.
using DocumentHostPaths = std::function<QString(const QString &documentId)>;

// The real path behind a portal path, from `lookup`; any other path, or one
// the lookup doesn't know, comes back unchanged.
QString hostPath(const QString &path, const DocumentHostPaths &lookup);

// Asks the document portal (org.freedesktop.portal.Documents.GetHostPaths,
// on the session bus; a short timeout). Remembers each answer.
DocumentHostPaths portalHostPaths();

} // namespace ssu
