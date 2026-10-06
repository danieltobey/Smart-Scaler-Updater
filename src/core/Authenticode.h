#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QDateTime>
#include <QString>

typedef struct x509_store_st X509_STORE;
typedef struct x509_st X509;
struct stack_st_X509;

namespace ssu {

// The result of checking a file's Authenticode signature (spec 05 S4.2).
struct SignatureCheck {
    bool valid = false;
    QString signer;     // the signing certificate's organisation: "NVIDIA Corporation"
    QDateTime signedAt; // the timestamp's time, if the signature carries one
    QString error;      // why it isn't valid
};

// Checks the code signature embedded in a Windows DLL or EXE, with OpenSSL,
// without running the file: the signed hash matches the file's contents, the
// signature verifies, and the signing certificate chains to one of the trusted
// roots for code signing. An expired signing certificate is accepted when a
// timestamp, itself chaining to a trusted root, shows it was valid when signed.
// Thread-safe: one verifier can check files on several threads.
class AuthenticodeVerifier {
public:
    // Trusts only the certificates in `rootsPem`, never the system's store.
    explicit AuthenticodeVerifier(const QByteArray &rootsPem = bundledRoots());
    ~AuthenticodeVerifier();
    AuthenticodeVerifier(const AuthenticodeVerifier &) = delete;
    AuthenticodeVerifier &operator=(const AuthenticodeVerifier &) = delete;

    // SSU's roots: those the three vendors' signatures and timestamps chain to.
    static QByteArray bundledRoots();

    SignatureCheck check(QByteArrayView image, const QDateTime &now = QDateTime::currentDateTimeUtc()) const;

private:
    // Empty if `cert` chains to a trusted root for `purpose` at `at`, else why not.
    QString verifyChain(X509 *cert, stack_st_X509 *untrusted, int purpose, const QDateTime &at) const;

    X509_STORE *m_store = nullptr;
};

} // namespace ssu
