#pragma once
// Cloud performance profile: pure parsing / validation / signature check.
// No UI, no network, no wallpaper code. A profile can only set the allowlisted
// numeric parameters below, each inside a hard range; it carries no code.

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

namespace perf {

// Existing, verified configuration points a profile may tune (defaults are the
// hard-coded values Motiva shipped with, so "no profile" == previous behaviour).
enum class Param {
    VerifyWaitMs,      // WallpaperManager post-attach frame check (default 700)
    AttachRetryMs,     // WallpaperManager attach retry poll (default 300)
    DownloadTimeoutMs, // WebMediaCache transfer timeout (default 60000)
    Count
};

struct ParamSpec {
    const char* name;
    int def;
    int min;
    int max;
};
const ParamSpec& spec(Param p);
int paramCount();

struct HardwareClass {
    QString gpuVendor = QStringLiteral("unknown"); // nvidia | amd | intel | other | unknown
    int ramGb = 0;
};

struct Rule {
    QString gpuVendor; // empty = any
    int minRamGb = 0;
    QHash<int, int> params; // Param -> value
};

struct Profile {
    int version = 0;
    qint64 issuedAt = 0;
    qint64 expiresAt = 0;
    QVector<Rule> rules;
};

struct ParseResult {
    bool ok = false;
    QString error;
    Profile profile;
};

constexpr int kSchemaVersion = 1;
constexpr int kMaxEnvelopeBytes = 64 * 1024;
constexpr qint64 kMaxLifetimeSecs = 90LL * 86400; // expiresAt - issuedAt; bounds how long an old profile can be replayed

// Envelope: {"payload": base64(JSON), "signature": base64(64-byte r||s)}.
// Rejects: oversize, malformed, unsigned, bad signature (ECDSA P-256/SHA-256
// over the exact payload bytes), wrong schema, not yet valid, expired, unknown
// parameter names, out-of-range values, too many rules, validity window over 90 days.
ParseResult verifyAndParse(const QByteArray& envelope, const QByteArray& publicKeyXY64, qint64 nowSecs);

// Flattens the rules matching this hardware (later rules win) -> Param -> value.
QHash<int, int> resolve(const Profile& profile, const HardwareClass& hw);

// Raw signature primitive (exposed for tests).
bool verifyEcdsaP256(const QByteArray& message, const QByteArray& signature64, const QByteArray& publicKeyXY64);

// Development placeholder key (matches scripts/tools/mock-perf/dev_private_key.pem), x||y as hex.
inline constexpr char kPlaceholderPublicKeyHex[] =
    "536b9a0c9896f7a24a4cf2da63d5e23883226b9e35f8f68418438090004094ca"
    "72b25e731f1867531719de13fd988e41e0b4902f06df5140dba90d649c20c7ee";

// PRODUCTION CONFIGURATION (owner supplies both, or neither). Public key: 128 hex characters (x||y) of the
// production P-256 key; the private key never goes into the repository. Endpoint: https base URL of the service.
inline constexpr char kProductionPublicKeyHex[] =
    "04beb8e9dd517dd17e4255c375f57382da8a031749e0a4c5eaf0b0bdc4b0514e"
    "c9510861c74371a509c8afc28794d486b2a09d172a6473a5a56fbf35f72fa6cb";
inline constexpr char kProductionEndpoint[] = "https://perf.roveuth.com";

constexpr bool validProductionConfig(const char* keyHex, const char* endpoint) {
    int n = 0;
    bool isPlaceholder = true;
    for (; keyHex[n] != '\0'; ++n) {
        const char c = keyHex[n];
        const char lower = (c >= 'A' && c <= 'F') ? static_cast<char>(c - 'A' + 'a') : c;
        if (!((lower >= '0' && lower <= '9') || (lower >= 'a' && lower <= 'f')) || n >= 128) {
            return false;
        }
        isPlaceholder = isPlaceholder && lower == kPlaceholderPublicKeyHex[n];
    }
    if (n != 128 || isPlaceholder) {
        return false;
    }
    const char scheme[] = "https://";
    for (int i = 0; i < 8; ++i) {
        if (endpoint[i] != scheme[i]) {
            return false;
        }
    }
    return endpoint[8] != '\0' && endpoint[8] != '/';
}

// Derived, never hand-set: live sync exists only with a real key AND an https endpoint.
inline constexpr bool kProductionKeyConfigured = validProductionConfig(kProductionPublicKeyHex, kProductionEndpoint);
static_assert(kProductionKeyConfigured || (kProductionPublicKeyHex[0] == '\0' && kProductionEndpoint[0] == '\0'),
              "production telemetry config is incomplete or invalid: set a non-placeholder 128-hex key and an https URL");

QByteArray placeholderPublicKey();
QByteArray activePublicKey(); // the production key when configured, else the placeholder

} // namespace perf
