#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>
#include <optional>

namespace ssu {

// A tree of named values, as stored in Valve's KeyValues files (.vdf/.acf, text
// and binary) and in the simple YAML files some launchers write. A node holds
// either a value or children. Key lookups ignore case, as Valve's do.
struct KvNode {
    QString key;
    QString value;
    QList<KvNode> children;

    const KvNode *child(QStringView name) const;
    // Follows a path of child names; nullptr if any step is missing.
    const KvNode *find(std::initializer_list<QStringView> path) const;
    // The value of the named child, or an empty string.
    QString valueOf(QStringView name) const;
};

// Each parser returns the root node (empty key) holding the top-level entries,
// or nothing with a message in *error.
std::optional<KvNode> parseTextKeyValues(QByteArrayView data, QString *error = nullptr);
std::optional<KvNode> parseBinaryKeyValues(QByteArrayView data, QString *error = nullptr);
// Block mappings, "- " lists, plain and quoted scalars. Enough for the files
// Bottles and Lutris write; flow collections are read as empty.
std::optional<KvNode> parseSimpleYaml(QByteArrayView data, QString *error = nullptr);

// Reads a whole file and parses it with one of the parsers above.
std::optional<KvNode> readKeyValuesFile(const QString &path,
                                        std::optional<KvNode> (*parser)(QByteArrayView, QString *),
                                        QString *error = nullptr);

} // namespace ssu
