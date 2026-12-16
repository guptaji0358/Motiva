#pragma once

// Real-desktop environment for the M06-T01 soak (Phase 2 only; needs user approval, D-018).
// Test items are empty files "MotivaSoak-<runId>-NN.txt" in the user's Desktop folder.
// A manifest (run folder) lists every file this run created; removal deletes only files that are
// in the manifest, match the run prefix, and are still 0 bytes. Anything else is left and reported.

#include "ExplorerRestartSoak.h"

#include <QString>
#include <QStringList>

namespace motiva::workspace { class NativeDesktopPort; }

namespace motiva::workspace::soak {

class NativeSoakEnvironment final : public ISoakEnvironment {
public:
    NativeSoakEnvironment(NativeDesktopPort& port, QString runDir, QString runId);

    bool createTestItems(int count, std::vector<std::string>& keys) override;
    int removeTestItems(std::vector<std::string>& failures) override;
    bool restartExplorer() override;
    void invalidateShell() override;
    std::int64_t nowMs() override;
    void sleepMs(int ms) override;
    bool stopRequested() override;

    QString stopFilePath() const;
    // Crash recovery: adopt the file list of an earlier run's manifest so removeTestItems() can
    // delete those files (same rules). Returns false if the manifest is unreadable.
    bool loadManifest(const QString& manifestPath);

private:
    void writeManifest() const;

    NativeDesktopPort& m_port;
    QString m_runDir;
    QString m_runId;
    QString m_desktop;
    QStringList m_created;   // absolute paths
};

} // namespace motiva::workspace::soak
