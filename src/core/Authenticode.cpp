#include "Authenticode.h"
#include "PeVersion.h"

#include <QFile>
#include <QTimeZone>
#include <QtEndian>

#include <openssl/asn1.h>
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/objects.h>
#include <openssl/pem.h>
#include <openssl/pkcs7.h>
#include <openssl/ts.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <memory>

using namespace Qt::StringLiterals;

namespace ssu {

namespace {

template <auto Free>
struct Deleter {
    template <typename T>
    void operator()(T *p) const { Free(p); }
};
using Bio = std::unique_ptr<BIO, Deleter<BIO_free>>;
using Pkcs7 = std::unique_ptr<PKCS7, Deleter<PKCS7_free>>;
using TstInfo = std::unique_ptr<TS_TST_INFO, Deleter<TS_TST_INFO_free>>;
using StoreCtx = std::unique_ptr<X509_STORE_CTX, Deleter<X509_STORE_CTX_free>>;
using X509Sig = std::unique_ptr<X509_SIG, Deleter<X509_SIG_free>>;
using MdCtx = std::unique_ptr<EVP_MD_CTX, Deleter<EVP_MD_CTX_free>>;
using Signers = std::unique_ptr<STACK_OF(X509), Deleter<[](STACK_OF(X509) *s) { sk_X509_free(s); }>>;

constexpr auto SpcIndirectDataOid = "1.3.6.1.4.1.311.2.1.4";
constexpr auto TimestampTokenOid = "1.3.6.1.4.1.311.3.3.1"; // RFC 3161 token as an unsigned attribute

SignatureCheck failure(const QString &message)
{
    SignatureCheck result;
    result.error = message;
    return result;
}

bool hasOid(const ASN1_OBJECT *object, const char *oid)
{
    char text[80];
    return OBJ_obj2txt(text, sizeof text, object, 1) > 0 && qstrcmp(text, oid) == 0;
}

// Only SHA-2 digests are accepted; older signatures with SHA-1 or MD5 aren't.
const EVP_MD *acceptedDigest(const X509_ALGOR *algorithm)
{
    const int nid = OBJ_obj2nid(algorithm->algorithm);
    switch (nid) {
    case NID_sha256: return EVP_sha256();
    case NID_sha384: return EVP_sha384();
    case NID_sha512: return EVP_sha512();
    default: return nullptr;
    }
}

// The Authenticode hash: the whole file except the checksum, the certificate
// table entry and the certificate table.
QByteArray imageHash(QByteArrayView image, const PeSignatureLayout &layout, const EVP_MD *md)
{
    MdCtx ctx(EVP_MD_CTX_new());
    if (!ctx || !EVP_DigestInit_ex(ctx.get(), md, nullptr))
        return {};
    const qint64 tableEnd = qint64(layout.certificateTableOffset) + layout.certificateTableSize;
    const std::pair<qint64, qint64> ranges[] = {
        {0, layout.checksumOffset},
        {layout.checksumOffset + 4, layout.certificateEntryOffset},
        {layout.certificateEntryOffset + 8, layout.certificateTableOffset},
        {tableEnd, image.size()},
    };
    for (const auto &[from, to] : ranges) {
        if (from > to || to > image.size())
            return {};
        if (!EVP_DigestUpdate(ctx.get(), image.data() + from, size_t(to - from)))
            return {};
    }
    QByteArray digest(EVP_MD_get_size(md), Qt::Uninitialized);
    unsigned int length = 0;
    if (!EVP_DigestFinal_ex(ctx.get(), reinterpret_cast<unsigned char *>(digest.data()), &length))
        return {};
    return digest;
}

QDateTime toDateTime(const ASN1_TIME *time)
{
    std::tm tm{};
    if (!time || !ASN1_TIME_to_tm(time, &tm))
        return {};
    return QDateTime(QDate(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday),
                     QTime(tm.tm_hour, tm.tm_min, tm.tm_sec), QTimeZone::UTC);
}

QString organisation(X509 *cert)
{
    const X509_NAME *name = X509_get_subject_name(cert);
    const int index = X509_NAME_get_index_by_NID(name, NID_organizationName, -1);
    if (index < 0)
        return {};
    unsigned char *utf8 = nullptr;
    const int length = ASN1_STRING_to_UTF8(&utf8, X509_NAME_ENTRY_get_data(X509_NAME_get_entry(name, index)));
    if (length < 0)
        return {};
    QString result = QString::fromUtf8(reinterpret_cast<const char *>(utf8), length);
    OPENSSL_free(utf8);
    return result;
}

QString opensslError()
{
    const unsigned long code = ERR_get_error();
    ERR_clear_error();
    if (code == 0)
        return {};
    char text[256];
    ERR_error_string_n(code, text, sizeof text);
    return QString::fromLatin1(text);
}

} // namespace

AuthenticodeVerifier::AuthenticodeVerifier(const QByteArray &rootsPem)
    : m_store(X509_STORE_new())
{
    Bio bio(BIO_new_mem_buf(rootsPem.constData(), int(rootsPem.size())));
    while (X509 *cert = PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr)) {
        X509_STORE_add_cert(m_store, cert);
        X509_free(cert);
    }
    ERR_clear_error(); // the end of the PEM data reads as an error
}

AuthenticodeVerifier::~AuthenticodeVerifier()
{
    X509_STORE_free(m_store);
}

QByteArray AuthenticodeVerifier::bundledRoots()
{
    QFile file(u":/ssu/authenticode-roots.pem"_s);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString AuthenticodeVerifier::verifyChain(X509 *cert, STACK_OF(X509) *untrusted, int purpose, const QDateTime &at) const
{
    StoreCtx ctx(X509_STORE_CTX_new());
    if (!ctx || !X509_STORE_CTX_init(ctx.get(), m_store, cert, untrusted))
        return u"can't check the certificate chain"_s;
    X509_STORE_CTX_set_purpose(ctx.get(), purpose);
    X509_VERIFY_PARAM_set_time(X509_STORE_CTX_get0_param(ctx.get()), at.toSecsSinceEpoch());
    const bool ok = X509_verify_cert(ctx.get()) == 1;
    ERR_clear_error();
    return ok ? QString() : QString::fromLatin1(X509_verify_cert_error_string(X509_STORE_CTX_get_error(ctx.get())));
}

SignatureCheck AuthenticodeVerifier::check(QByteArrayView image, const QDateTime &now) const
{
    QString error;
    const auto layout = readPeSignatureLayout(image, &error);
    if (!layout)
        return failure(error);
    // Nothing may follow the certificate table: it would be unsigned.
    if (qint64(layout->certificateTableOffset) + layout->certificateTableSize != image.size())
        return failure(u"data after the signature"_s);

    // WIN_CERTIFICATE: length, revision 2.0, type PKCS #7 SignedData. Only the
    // first signature is checked.
    const char *table = image.data() + layout->certificateTableOffset;
    if (layout->certificateTableSize < 8)
        return failure(u"damaged signature"_s);
    const quint32 length = qFromLittleEndian<quint32>(table);
    const quint16 revision = qFromLittleEndian<quint16>(table + 4);
    const quint16 type = qFromLittleEndian<quint16>(table + 6);
    if (length < 8 || length > layout->certificateTableSize || revision != 0x0200 || type != 0x0002)
        return failure(u"damaged signature"_s);
    const auto *der = reinterpret_cast<const unsigned char *>(table + 8);
    Pkcs7 p7(d2i_PKCS7(nullptr, &der, long(length - 8)));
    if (!p7 || !PKCS7_type_is_signed(p7.get()))
        return failure(u"damaged signature"_s);

    // The signed content: SpcIndirectDataContent, holding the file's hash.
    PKCS7 *content = p7->d.sign->contents;
    if (!content || !hasOid(content->type, SpcIndirectDataOid) || !content->d.other
        || content->d.other->type != V_ASN1_SEQUENCE)
        return failure(u"not a code signature"_s);
    const ASN1_STRING *sequence = content->d.other->value.sequence;
    const unsigned char *p = ASN1_STRING_get0_data(sequence);
    const long total = ASN1_STRING_length(sequence);
    long bodyLength = 0;
    int tag = 0;
    int xclass = 0;
    const unsigned char *body = p;
    if (ASN1_get_object(&body, &bodyLength, &tag, &xclass, total) & 0x80 || tag != V_ASN1_SEQUENCE)
        return failure(u"damaged signature"_s);
    // Skip SpcAttributeTypeAndOptionalValue, then read the DigestInfo.
    const unsigned char *next = body;
    long itemLength = 0;
    if (ASN1_get_object(&next, &itemLength, &tag, &xclass, bodyLength) & 0x80)
        return failure(u"damaged signature"_s);
    next += itemLength;
    if (next > body + bodyLength)
        return failure(u"damaged signature"_s);
    X509Sig digestInfo(d2i_X509_SIG(nullptr, &next, long(body + bodyLength - next)));
    if (!digestInfo)
        return failure(u"damaged signature"_s);
    const X509_ALGOR *algorithm = nullptr;
    const ASN1_OCTET_STRING *signedHash = nullptr;
    X509_SIG_get0(digestInfo.get(), &algorithm, &signedHash);
    const EVP_MD *md = acceptedDigest(algorithm);
    if (!md)
        return failure(u"signed with an outdated hash algorithm"_s);

    // 1. The file is the one that was signed.
    const QByteArray hash = imageHash(image, *layout, md);
    if (hash.isEmpty()
        || QByteArrayView(ASN1_STRING_get0_data(signedHash), ASN1_STRING_length(signedHash)) != hash)
        return failure(u"the file was changed after it was signed"_s);

    // 2. The signature over that content verifies. Authenticode signs the
    // content's body, without its SEQUENCE header.
    Bio signedBody(BIO_new_mem_buf(body, int(bodyLength)));
    if (PKCS7_verify(p7.get(), nullptr, nullptr, signedBody.get(), nullptr, PKCS7_NOVERIFY | PKCS7_BINARY) != 1)
        return failure(u"the signature doesn't verify: %1"_s.arg(opensslError()));
    Signers signers(PKCS7_get0_signers(p7.get(), nullptr, 0));
    if (!signers || sk_X509_num(signers.get()) != 1)
        return failure(u"damaged signature"_s);
    X509 *signer = sk_X509_value(signers.get(), 0);
    PKCS7_SIGNER_INFO *signerInfo = sk_PKCS7_SIGNER_INFO_value(PKCS7_get_signer_info(p7.get()), 0);

    SignatureCheck result;
    result.signer = organisation(signer);

    // 3. The timestamp, if any: a token signed by a trusted timestamp
    // authority over the hash of this signature.
    QDateTime verifyAt = now;
    for (int i = 0; i < X509at_get_attr_count(signerInfo->unauth_attr); ++i) {
        X509_ATTRIBUTE *attribute = X509at_get_attr(signerInfo->unauth_attr, i);
        if (!hasOid(X509_ATTRIBUTE_get0_object(attribute), TimestampTokenOid))
            continue;
        const ASN1_TYPE *value = X509_ATTRIBUTE_get0_type(attribute, 0);
        if (!value || value->type != V_ASN1_SEQUENCE)
            return failure(u"damaged timestamp"_s);
        const unsigned char *tokenDer = ASN1_STRING_get0_data(value->value.sequence);
        Pkcs7 token(d2i_PKCS7(nullptr, &tokenDer, ASN1_STRING_length(value->value.sequence)));
        TstInfo info(token ? PKCS7_to_TS_TST_INFO(token.get()) : nullptr);
        if (!info)
            return failure(u"damaged timestamp"_s);
        const TS_MSG_IMPRINT *imprint = TS_TST_INFO_get_msg_imprint(info.get());
        const EVP_MD *imprintMd = EVP_get_digestbyobj(TS_MSG_IMPRINT_get_algo(const_cast<TS_MSG_IMPRINT *>(imprint))->algorithm);
        unsigned char expected[EVP_MAX_MD_SIZE];
        unsigned int expectedLength = 0;
        const ASN1_OCTET_STRING *imprinted = TS_MSG_IMPRINT_get_msg(const_cast<TS_MSG_IMPRINT *>(imprint));
        if (!imprintMd
            || !EVP_Digest(ASN1_STRING_get0_data(signerInfo->enc_digest), size_t(ASN1_STRING_length(signerInfo->enc_digest)),
                           expected, &expectedLength, imprintMd, nullptr)
            || QByteArrayView(ASN1_STRING_get0_data(imprinted), ASN1_STRING_length(imprinted))
                   != QByteArrayView(expected, expectedLength))
            return failure(u"the timestamp is for another signature"_s);
        result.signedAt = toDateTime(TS_TST_INFO_get_time(info.get()));
        if (!result.signedAt.isValid())
            return failure(u"damaged timestamp"_s);
        // The token's own signature, and its signer's chain to a trusted root
        // for timestamping, at the time it signed.
        if (PKCS7_verify(token.get(), nullptr, nullptr, nullptr, nullptr, PKCS7_NOVERIFY | PKCS7_BINARY) != 1)
            return failure(u"the timestamp doesn't verify: %1"_s.arg(opensslError()));
        Signers tokenSigners(PKCS7_get0_signers(token.get(), nullptr, 0));
        if (!tokenSigners || sk_X509_num(tokenSigners.get()) != 1)
            return failure(u"damaged timestamp"_s);
        const QString chainError = verifyChain(sk_X509_value(tokenSigners.get(), 0), token->d.sign->cert,
                                               X509_PURPOSE_TIMESTAMP_SIGN, result.signedAt);
        if (!chainError.isEmpty())
            return failure(u"the timestamp isn't trusted: %1"_s.arg(chainError));
        if (result.signedAt < verifyAt)
            verifyAt = result.signedAt;
        break;
    }

    // 4. The signing certificate chains to a trusted root, for code signing,
    // at the time of signing if timestamped, else now.
    const QString chainError = verifyChain(signer, p7->d.sign->cert, X509_PURPOSE_CODE_SIGN, verifyAt);
    if (!chainError.isEmpty())
        return failure(u"the signing certificate isn't trusted: %1"_s.arg(chainError));

    result.valid = true;
    return result;
}

} // namespace ssu
