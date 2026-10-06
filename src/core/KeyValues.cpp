#include "KeyValues.h"

#include <QFile>
#include <QStringTokenizer>
#include <QtEndian>

#include <cstring>

using namespace Qt::StringLiterals;

namespace ssu {

const KvNode *KvNode::child(QStringView name) const
{
    for (const KvNode &c : children) {
        if (c.key.compare(name, Qt::CaseInsensitive) == 0)
            return &c;
    }
    return nullptr;
}

const KvNode *KvNode::find(std::initializer_list<QStringView> path) const
{
    const KvNode *node = this;
    for (QStringView step : path) {
        node = node->child(step);
        if (!node)
            return nullptr;
    }
    return node;
}

QString KvNode::valueOf(QStringView name) const
{
    const KvNode *c = child(name);
    return c ? c->value : QString();
}

namespace {

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

// ---- Text KeyValues -------------------------------------------------------

class TextParser {
public:
    explicit TextParser(QByteArrayView data) : m_data(data) {}

    std::optional<KvNode> parse(QString *error)
    {
        KvNode root;
        if (!parseChildren(root, 0, /*topLevel=*/true)) {
            setError(error, m_error);
            return std::nullopt;
        }
        return root;
    }

private:
    enum class Token { String, Open, Close, End, Error };

    // Nesting deeper than this is treated as a damaged file, not recursed into.
    static constexpr int MaxDepth = 64;

    bool parseChildren(KvNode &parent, int depth, bool topLevel)
    {
        if (depth > MaxDepth)
            return fail(u"nesting too deep"_s);
        for (;;) {
            QString key;
            const Token t = next(key);
            if (t == Token::Error)
                return false;
            if (t == Token::End)
                return topLevel ? true : fail(u"unexpected end of file, missing '}'"_s);
            if (t == Token::Close)
                return topLevel ? fail(u"unexpected '}'"_s) : true;
            if (t == Token::Open)
                return fail(u"'{' without a key"_s);

            KvNode node;
            node.key = key;
            QString value;
            const Token v = next(value);
            if (v == Token::String) {
                node.value = value;
            } else if (v == Token::Open) {
                if (!parseChildren(node, depth + 1, false))
                    return false;
            } else if (v == Token::Error) {
                return false;
            } else {
                return fail(u"key '%1' has no value"_s.arg(key));
            }
            parent.children.append(std::move(node));
        }
    }

    Token next(QString &out)
    {
        for (;;) {
            skipSpace();
            if (m_pos >= m_data.size())
                return Token::End;
            const char c = m_data[m_pos];
            if (c == '/' && m_pos + 1 < m_data.size() && m_data[m_pos + 1] == '/') {
                while (m_pos < m_data.size() && m_data[m_pos] != '\n')
                    ++m_pos;
                continue;
            }
            if (c == '[') { // platform conditional such as [$WIN32]: ignored
                while (m_pos < m_data.size() && m_data[m_pos] != ']')
                    ++m_pos;
                ++m_pos;
                continue;
            }
            if (c == '{') { ++m_pos; return Token::Open; }
            if (c == '}') { ++m_pos; return Token::Close; }
            if (c == '"')
                return quoted(out);
            return bare(out);
        }
    }

    Token quoted(QString &out)
    {
        ++m_pos; // opening quote
        QByteArray bytes;
        while (m_pos < m_data.size()) {
            const char c = m_data[m_pos++];
            if (c == '"') {
                out = QString::fromUtf8(bytes);
                return Token::String;
            }
            if (c == '\\' && m_pos < m_data.size()) {
                const char e = m_data[m_pos++];
                switch (e) {
                case 'n': bytes += '\n'; break;
                case 't': bytes += '\t'; break;
                case '\\': bytes += '\\'; break;
                case '"': bytes += '"'; break;
                default: bytes += '\\'; bytes += e; break; // Windows paths keep their backslash
                }
                continue;
            }
            bytes += c;
        }
        fail(u"unterminated string"_s);
        return Token::Error;
    }

    Token bare(QString &out)
    {
        const qsizetype start = m_pos;
        while (m_pos < m_data.size()) {
            const char c = m_data[m_pos];
            if (isSpace(c) || c == '{' || c == '}' || c == '"')
                break;
            ++m_pos;
        }
        out = QString::fromUtf8(m_data.sliced(start, m_pos - start));
        return Token::String;
    }

    static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
    void skipSpace()
    {
        while (m_pos < m_data.size() && isSpace(m_data[m_pos]))
            ++m_pos;
    }
    bool fail(const QString &message)
    {
        if (m_error.isEmpty())
            m_error = message;
        return false;
    }

    QByteArrayView m_data;
    qsizetype m_pos = 0;
    QString m_error;
};

// ---- Binary KeyValues (shortcuts.vdf) -------------------------------------

class BinaryParser {
public:
    explicit BinaryParser(QByteArrayView data) : m_data(data) {}

    std::optional<KvNode> parse(QString *error)
    {
        KvNode root;
        if (!parseChildren(root, 0)) {
            setError(error, m_error.isEmpty() ? u"damaged binary KeyValues"_s : m_error);
            return std::nullopt;
        }
        return root;
    }

private:
    enum : quint8 { Map = 0x00, String = 0x01, Int32 = 0x02, Float = 0x03, UInt64 = 0x07,
                    End = 0x08, AltEnd = 0x0B };
    static constexpr int MaxDepth = 64;

    bool parseChildren(KvNode &parent, int depth)
    {
        if (depth > MaxDepth)
            return fail(u"nesting too deep"_s);
        for (;;) {
            if (m_pos >= m_data.size())
                return depth == 0; // the top level may end without a marker
            const quint8 type = quint8(m_data[m_pos++]);
            if (type == End || type == AltEnd)
                return true;
            KvNode node;
            if (!readCString(node.key))
                return false;
            switch (type) {
            case Map:
                if (!parseChildren(node, depth + 1))
                    return false;
                break;
            case String:
                if (!readCString(node.value))
                    return false;
                break;
            case Int32:
            case Float: {
                if (m_pos + 4 > m_data.size())
                    return fail(u"truncated number"_s);
                const quint32 raw = qFromLittleEndian<quint32>(m_data.data() + m_pos);
                m_pos += 4;
                if (type == Int32) {
                    node.value = QString::number(raw); // unsigned: Steam's shortcut app IDs
                } else {
                    float f;
                    std::memcpy(&f, &raw, sizeof f);
                    node.value = QString::number(f);
                }
                break;
            }
            case UInt64: {
                if (m_pos + 8 > m_data.size())
                    return fail(u"truncated number"_s);
                node.value = QString::number(qFromLittleEndian<quint64>(m_data.data() + m_pos));
                m_pos += 8;
                break;
            }
            default:
                return fail(u"unknown value type 0x%1"_s.arg(type, 2, 16, u'0'));
            }
            parent.children.append(std::move(node));
        }
    }

    bool readCString(QString &out)
    {
        const qsizetype end = m_data.indexOf('\0', m_pos);
        if (end < 0)
            return fail(u"unterminated string"_s);
        out = QString::fromUtf8(m_data.sliced(m_pos, end - m_pos));
        m_pos = end + 1;
        return true;
    }

    bool fail(const QString &message)
    {
        if (m_error.isEmpty())
            m_error = message;
        return false;
    }

    QByteArrayView m_data;
    qsizetype m_pos = 0;
    QString m_error;
};

// ---- Simple YAML ----------------------------------------------------------

QString yamlScalar(QStringView raw)
{
    QStringView s = raw.trimmed();
    if (s.size() >= 2 && s.front() == u'\'' && s.back() == u'\'')
        return s.sliced(1, s.size() - 2).toString().replace(u"''"_s, u"'"_s);
    if (s.size() >= 2 && s.front() == u'"' && s.back() == u'"') {
        QString out;
        const QStringView inner = s.sliced(1, s.size() - 2);
        for (qsizetype i = 0; i < inner.size(); ++i) {
            if (inner[i] == u'\\' && i + 1 < inner.size()) {
                const QChar e = inner[++i];
                out += e == u'n' ? QChar(u'\n') : e == u't' ? QChar(u'\t') : e;
            } else {
                out += inner[i];
            }
        }
        return out;
    }
    if (s == u"{}" || s == u"[]" || s == u"null" || s == u"~")
        return {};
    // Drop a trailing comment on a plain scalar.
    const qsizetype hash = s.indexOf(u" #");
    if (hash >= 0)
        s = s.first(hash).trimmed();
    return s.toString();
}

// Finds the "key: value" separator outside quotes; -1 if none.
qsizetype yamlColon(QStringView line)
{
    QChar quote;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (!quote.isNull()) {
            if (c == quote)
                quote = QChar();
            continue;
        }
        if (c == u'\'' || c == u'"') {
            if (i == 0)
                quote = c;
            continue;
        }
        if (c == u':' && (i + 1 == line.size() || line[i + 1] == u' '))
            return i;
    }
    return -1;
}

std::optional<KvNode> parseYaml(QByteArrayView data, QString *error)
{
    KvNode root;
    // Open containers: the node and the indentation of its children
    // (-1 until the first child sets it).
    struct Open { KvNode *node; int indent; int keyIndent; };
    QList<Open> stack{{&root, 0, -1}};
    // Pointers into children lists stay valid because a node's children are
    // only appended to while it is the innermost open container.

    const QString text = QString::fromUtf8(data);
    for (QStringView line : QStringTokenizer(text, u'\n')) {
        if (line.endsWith(u'\r'))
            line.chop(1);
        int indent = 0;
        while (indent < line.size() && line[indent] == u' ')
            ++indent;
        QStringView content = line.sliced(indent);
        if (content.isEmpty() || content.startsWith(u'#') || content == u"---")
            continue;

        bool listItem = false;
        if (content == u"-" || content.startsWith(u"- ")) {
            listItem = true;
        }

        // Close containers this line is not inside of. A container's children
        // are indented more than its key, except a "- " list, which may sit at
        // the key's own indentation (PyYAML's default).
        while (stack.size() > 1) {
            const Open &top = stack.last();
            const bool inside = top.indent >= 0
                ? indent >= top.indent && (indent > top.keyIndent || listItem)
                : indent > top.keyIndent || (listItem && indent == top.keyIndent);
            if (inside)
                break;
            stack.removeLast();
        }
        Open &parent = stack.last();
        if (parent.indent < 0)
            parent.indent = indent;

        if (listItem) {
            KvNode item;
            item.key = QString::number(parent.node->children.size());
            parent.node->children.append(std::move(item));
            KvNode *itemNode = &parent.node->children.last();
            content = content.sliced(1).trimmed();
            const int innerIndent = indent + 2;
            if (content.isEmpty()) {
                stack.append({itemNode, -1, indent});
                continue;
            }
            const qsizetype colon = yamlColon(content);
            if (colon < 0) {
                itemNode->value = yamlScalar(content);
                continue;
            }
            // "- key: value": the item is a mapping whose first entry is on this line.
            stack.append({itemNode, innerIndent, indent});
            KvNode entry;
            entry.key = yamlScalar(content.first(colon));
            const QStringView rest = content.sliced(colon + 1).trimmed();
            entry.value = yamlScalar(rest);
            itemNode->children.append(std::move(entry));
            if (rest.isEmpty())
                stack.append({&itemNode->children.last(), -1, innerIndent});
            continue;
        }

        const qsizetype colon = yamlColon(content);
        if (colon < 0)
            continue; // continuation lines of multi-line scalars are skipped
        KvNode node;
        node.key = yamlScalar(content.first(colon));
        const QStringView rest = content.sliced(colon + 1).trimmed();
        node.value = yamlScalar(rest);
        parent.node->children.append(std::move(node));
        if (rest.isEmpty())
            stack.append({&parent.node->children.last(), -1, indent});
    }
    Q_UNUSED(error);
    return root;
}

} // namespace

std::optional<KvNode> parseTextKeyValues(QByteArrayView data, QString *error)
{
    return TextParser(data).parse(error);
}

std::optional<KvNode> parseBinaryKeyValues(QByteArrayView data, QString *error)
{
    return BinaryParser(data).parse(error);
}

std::optional<KvNode> parseSimpleYaml(QByteArrayView data, QString *error)
{
    return parseYaml(data, error);
}

std::optional<KvNode> readKeyValuesFile(const QString &path,
                                        std::optional<KvNode> (*parser)(QByteArrayView, QString *),
                                        QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, file.errorString());
        return std::nullopt;
    }
    const QByteArray data = file.readAll();
    return parser(data, error);
}

} // namespace ssu
