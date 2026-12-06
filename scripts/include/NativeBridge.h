#pragma once

#include <QByteArrayView>
#include <QString>
#include "motiva_native.h"

// C++ side of the optional Rust library; compiled only with MOTIVA_ENABLE_RUST.
// The DLL is loaded at run time by full path, so a missing or mismatched file
// leaves Motiva running without it instead of failing to start.
class NativeBridge {
public:
    // <application dir>/motiva_native.dll
    static QString defaultLibraryPath();

    // Loads the library, checks the ABI version and runs one round trip.
    // On failure nothing is usable and errorString() says why.
    bool load(const QString& path = defaultLibraryPath());

    bool isLoaded() const { return m_sumBytes != nullptr; }
    QString version() const { return m_version; }
    QString errorString() const { return m_error; }

    // False when not loaded or the library reports an error.
    bool sumBytes(QByteArrayView data, quint64* sum) const;

private:
    bool fail(const QString& why);

    // The library stays mapped until the process exits (never unloaded).
    decltype(&mn_sum_bytes) m_sumBytes = nullptr;
    QString m_version;
    QString m_error;
};
