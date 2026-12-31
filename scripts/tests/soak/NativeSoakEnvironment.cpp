#include "NativeSoakEnvironment.h"

#include "workspace/IdentityResolver.h"
#include "workspace/NativeDesktopPort.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace motiva::workspace::soak {

namespace {

QString desktopFolder()
{
    PWSTR p = nullptr;
    QString out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &p)) && p) {
        out = QDir::fromNativeSeparators(QString::fromWCharArray(p));
    }
    CoTaskMemFree(p);
    return out;
}

DWORD shellPid()
{
    HWND shell = GetShellWindow();
    DWORD pid = 0;
    if (shell) GetWindowThreadProcessId(shell, &pid);
    return pid;
}

} // namespace

NativeSoakEnvironment::NativeSoakEnvironment(NativeDesktopPort& port, QString runDir, QString runId)
    : m_port(port), m_runDir(std::move(runDir)), m_runId(std::move(runId)), m_desktop(desktopFolder())
{
}

QString NativeSoakEnvironment::stopFilePath() const { return m_runDir + QStringLiteral("/STOP"); }

void NativeSoakEnvironment::writeManifest() const
{
    QJsonObject o;
    o.insert(QStringLiteral("runId"), m_runId);
    o.insert(QStringLiteral("desktop"), m_desktop);
    o.insert(QStringLiteral("created"), QJsonArray::fromStringList(m_created));
    QFile f(m_runDir + QStringLiteral("/test-items-manifest.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(o).toJson());
    }
}

bool NativeSoakEnvironment::createTestItems(int count, std::vector<std::string>& keys)
{
    if (m_desktop.isEmpty()) return false;
    for (int i = 0; i < count; ++i) {
        const QString path = m_desktop + QStringLiteral("/MotivaSoak-%1-%2.txt")
                                             .arg(m_runId).arg(i, 2, 10, QLatin1Char('0'));
        if (QFileInfo::exists(path)) { writeManifest(); return false; }  // never reuse a foreign file
        QFile f(path);
        if (!f.open(QIODevice::NewOnly | QIODevice::WriteOnly)) { writeManifest(); return false; }
        f.close();
        m_created << path;
        writeManifest();  // after every file: a crash still leaves a complete list
        const ShellItemIdentity id{QDir::toNativeSeparators(path), QString(), ItemType::File};
        keys.push_back(identityKey(id).toStdString());
    }
    return true;
}

int NativeSoakEnvironment::removeTestItems(std::vector<std::string>& failures)
{
    const QString prefix = QStringLiteral("MotivaSoak-%1-").arg(m_runId);
    int removed = 0;
    QStringList kept;
    for (const QString& path : std::as_const(m_created)) {
        const QFileInfo fi(path);
        if (!fi.exists()) { failures.push_back(path.toStdString() + ": already gone"); continue; }
        if (!fi.fileName().startsWith(prefix) || fi.size() != 0 ||
            QDir::fromNativeSeparators(fi.absolutePath()) != m_desktop) {
            failures.push_back(path.toStdString() + ": changed, left in place");
            kept << path;
            continue;
        }
        if (QFile::remove(path)) ++removed;
        else { failures.push_back(path.toStdString() + ": delete failed"); kept << path; }
    }
    m_created = kept;
    writeManifest();
    return removed;
}

bool NativeSoakEnvironment::restartExplorer()
{
    m_port.invalidate();
    const DWORD pid = shellPid();
    // With no shell at all, skip straight to starting one: never leave the user without a desktop.
    if (pid != 0) {
        HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
        if (!h) return false;
        const bool ended = TerminateProcess(h, 1) && WaitForSingleObject(h, 10000) == WAIT_OBJECT_0;
        CloseHandle(h);
        if (!ended) return false;

        // Windows normally restarts the shell itself (AutoRestartShell). Start it if it does not.
        for (int i = 0; i < 40; ++i) {
            Sleep(250);
            const DWORD now = shellPid();
            if (now != 0 && now != pid) return true;
        }
    }
    wchar_t exe[MAX_PATH];
    GetWindowsDirectoryW(exe, MAX_PATH);
    wcscat_s(exe, L"\\explorer.exe");
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

bool NativeSoakEnvironment::loadManifest(const QString& manifestPath)
{
    QFile f(manifestPath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (o.value(QStringLiteral("desktop")).toString() != m_desktop) return false;
    m_runId = o.value(QStringLiteral("runId")).toString();
    if (m_runId.isEmpty()) return false;
    m_created.clear();
    for (const QJsonValue& v : o.value(QStringLiteral("created")).toArray()) m_created << v.toString();
    return true;
}

void NativeSoakEnvironment::invalidateShell() { m_port.invalidate(); }

std::int64_t NativeSoakEnvironment::nowMs() { return static_cast<std::int64_t>(GetTickCount64()); }

void NativeSoakEnvironment::sleepMs(int ms) { Sleep(static_cast<DWORD>(ms)); }

bool NativeSoakEnvironment::stopRequested() { return QFileInfo::exists(stopFilePath()); }

} // namespace motiva::workspace::soak
