#include "NativeBridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>

QString NativeBridge::defaultLibraryPath() {
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("motiva_native.dll"));
}

bool NativeBridge::fail(const QString& why) {
    m_sumBytes = nullptr;
    m_version.clear();
    m_error = why;
    return false;
}

bool NativeBridge::load(const QString& path) {
    fail(QString());
    // Only an exact, existing file: never a search of the DLL path.
    const QFileInfo file(path);
    if (!file.isAbsolute() || !file.isFile()) {
        return fail(QStringLiteral("library not found: %1").arg(path));
    }
    QLibrary library(file.absoluteFilePath());
    if (!library.load()) {
        return fail(library.errorString());
    }

    const auto abiVersion = reinterpret_cast<decltype(&mn_abi_version)>(library.resolve("mn_abi_version"));
    if (!abiVersion) {
        return fail(QStringLiteral("mn_abi_version is missing"));
    }
    if (const quint32 abi = abiVersion(); abi != MN_ABI_VERSION) {
        return fail(QStringLiteral("ABI version %1, expected %2").arg(abi).arg(MN_ABI_VERSION));
    }
    const auto versionFn = reinterpret_cast<decltype(&mn_version)>(library.resolve("mn_version"));
    const auto sumFn = reinterpret_cast<decltype(&mn_sum_bytes)>(library.resolve("mn_sum_bytes"));
    if (!versionFn || !sumFn) {
        return fail(QStringLiteral("a required function is missing"));
    }

    uint8_t text[64] = {};
    if (const int32_t status = versionFn(text, sizeof text, nullptr); status != MN_OK) {
        return fail(QStringLiteral("mn_version failed with status %1").arg(status));
    }
    const uint8_t probe[] = {1, 2, 3, 250};
    uint64_t sum = 0;
    if (sumFn(probe, sizeof probe, &sum) != MN_OK || sum != 256) {
        return fail(QStringLiteral("self-check failed"));
    }

    text[sizeof text - 1] = 0;
    m_version = QString::fromUtf8(reinterpret_cast<const char*>(text));
    m_sumBytes = sumFn;
    return true;
}

bool NativeBridge::sumBytes(QByteArrayView data, quint64* sum) const {
    if (!m_sumBytes || !sum) {
        return false;
    }
    uint64_t result = 0;
    if (m_sumBytes(reinterpret_cast<const uint8_t*>(data.data()), static_cast<size_t>(data.size()), &result) != MN_OK) {
        return false;
    }
    *sum = result;
    return true;
}
