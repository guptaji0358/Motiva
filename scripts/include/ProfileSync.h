#pragma once
// Background, best-effort sync with the performance-intelligence service:
//   POST <endpoint>/v1/records   uploads the opted-in anonymous batch
//   GET  <endpoint>/v1/profile   conditional fetch of a signed profile. If-None-Match is derived from the
//        profile bytes we hold ("<first 16 hex of SHA-256>"); a server-chosen ETag is never stored or echoed.
// No cookies are stored or sent, redirects are never followed, responses over 64 KB are aborted, and
// opting out aborts the request in flight.
// Fully asynchronous (QNetworkAccessManager), short timeouts, rate-limited, and
// every failure is silent: the wallpaper engine never waits for or depends on it.
// Disabled unless the user opted in AND an endpoint is configured. Until a real
// signing key and URL are configured (perf::kProductionKeyConfigured) only loopback
// endpoints are accepted; afterwards only the compiled-in https endpoint is.

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <functional>

class ProfileStore;
class PerfProbe;
class QNetworkReply;
class QNetworkRequest;

class ProfileSync : public QObject {
    Q_OBJECT
public:
    // Schedule (MainWindow arms one QTimer with kUploadPeriodSecs and a one-shot first sync after
    // kFirstSyncDelayMs); the gating below is what keeps that cadence honest.
    static constexpr int kUploadPeriodSecs = 6 * 3600;
    static constexpr int kPollPeriodSecs = 24 * 3600;
    static constexpr int kFirstSyncDelayMs = 60000;

    // True when a step last done at `last` (0 = never) is due again at `now`. The periodic timer is armed
    // before the first sync stamps `last`, so a tick lands up to kFirstSyncDelayMs short of one period;
    // the slack (min(300 s, period/20)) keeps that tick from being skipped (which doubled the cadence).
    static bool due(qint64 now, qint64 last, qint64 periodSecs);

    explicit ProfileSync(ProfileStore* store, PerfProbe* probe, QObject* parent = nullptr);
    void setClock(std::function<qint64()> nowSecs) { m_clock = std::move(nowSecs); } // tests

    void configure(const QUrl& endpoint, const QString& stateDir);
    void setTimeoutMs(int ms) { m_timeoutMs = ms; }
    void useLoopbackForTest() { m_production = false; } // accept only loopback, as an unconfigured build does
    bool endpointAllowed(const QUrl& u) const;
    // The policy behind endpointAllowed, with the build's production settings as parameters.
    static bool endpointAllowedFor(const QUrl& u, bool production, const QString& productionUrl);
    // The URL to configure: the compiled-in one in production (the developer override is ignored), else the override.
    static QUrl resolveEndpoint(const QString& devOverride, bool production, const QString& productionUrl);

    // Starts a sync pass if allowed; returns immediately.
    void syncNow(bool force = false);
    bool busy() const { return m_busy; }

signals:
    void finished(const QString& summary);

private:
    void uploadStep(bool force);
    void fetchStep(bool force);
    void done(const QString& summary);
    QUrl serviceUrl(const QString& route) const;
    void prepare(QNetworkRequest& req) const;
    void track(QNetworkReply* reply);
    qint64 stateValue(const QString& key) const;
    void setState(const QString& key, const QVariant& v);

    ProfileStore* m_store;
    PerfProbe* m_probe;
    QNetworkAccessManager m_net;
    QPointer<QNetworkReply> m_reply;
    QUrl m_endpoint;
    QString m_stateDir;
    qint64 nowSecs() const;
    std::function<qint64()> m_clock;
    int m_uploadSecs = kUploadPeriodSecs;
    int m_pollSecs = kPollPeriodSecs;
    int m_timeoutMs = 15000;
    bool m_busy = false;
    bool m_production; // from perf::kProductionKeyConfigured
    QString m_summary;
};
