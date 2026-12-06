#pragma once

#include <QByteArray>
#include <QByteArrayView>

// Incremental SHA-256 through Windows CNG (bcrypt), for hashing media files:
// measured several times faster than QCryptographicHash on large inputs, with
// identical digests. Use one object per stream and per thread.
class Sha256 {
public:
    Sha256();
    ~Sha256();
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;

    // False if Windows reported an error, now or earlier, or result() was
    // already taken.
    bool addData(QByteArrayView data);

    // The 32-byte digest, or empty if anything failed - never a partial one.
    // Finishes the hash; later calls return the same value.
    QByteArray result();

private:
    // BCRYPT_ALG_HANDLE / BCRYPT_HASH_HANDLE (kept as void* so that callers
    // don't pull in <windows.h>).
    void* m_algorithm = nullptr;
    void* m_hash = nullptr;
    bool m_open = false; // accepting data
    QByteArray m_result;
};
