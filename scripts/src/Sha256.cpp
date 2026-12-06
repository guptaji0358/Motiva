#include "Sha256.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>

Sha256::Sha256() {
    m_open = BCryptOpenAlgorithmProvider(&m_algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
             BCryptCreateHash(m_algorithm, &m_hash, nullptr, 0, nullptr, 0, 0) >= 0;
}

Sha256::~Sha256() {
    if (m_hash) {
        BCryptDestroyHash(m_hash);
    }
    if (m_algorithm) {
        BCryptCloseAlgorithmProvider(m_algorithm, 0);
    }
}

bool Sha256::addData(QByteArrayView data) {
    const char* next = data.data();
    qsizetype left = data.size();
    while (m_open && left > 0) {
        // BCryptHashData takes a 32-bit length.
        const ULONG n = static_cast<ULONG>(std::min<qsizetype>(left, 1 << 30));
        // The input is not modified; the API just isn't const-correct.
        m_open = BCryptHashData(m_hash, reinterpret_cast<PUCHAR>(const_cast<char*>(next)), n, 0) >= 0;
        next += n;
        left -= n;
    }
    return m_open;
}

QByteArray Sha256::result() {
    if (m_open) {
        m_open = false;
        QByteArray digest(32, Qt::Uninitialized);
        if (BCryptFinishHash(m_hash, reinterpret_cast<PUCHAR>(digest.data()), static_cast<ULONG>(digest.size()), 0) >= 0) {
            m_result = digest;
        }
    }
    return m_result;
}
