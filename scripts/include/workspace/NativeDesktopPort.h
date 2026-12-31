#pragma once

// Native implementation of IShellPort for the Windows desktop (M02-T07).
// Win32/COM lives here only. Pure workspace code must not include this header.
//
// Threading: every call must come from the thread that created the port (an STA thread
// initialised with CoInitializeEx(COINIT_APARTMENTTHREADED) by the owner). The owner is
// responsible for that; this class does not create its own thread yet.
//
// Acquisition chain (WINDOWS_SHELL_INTEGRATION §3):
//   CoCreateInstance(CLSID_ShellWindows) -> FindWindowSW(CSIDL_DESKTOP) -> IServiceProvider
//   -> SID_STopLevelBrowser -> IShellBrowser -> QueryActiveShellView -> IFolderView
// Cached COM objects are dropped on any failure so the next call re-acquires (Explorer restart).

#include "workspace/ShellPort.h"

#include <string>
#include <vector>

#include <shtypes.h>

struct IFolderView;
struct IFolderView2;

namespace motiva::workspace {

class NativeDesktopPort final : public IShellPort {
public:
    // includeVirtualItems: also track items without a file path. Only the soak tool sets it.
    explicit NativeDesktopPort(bool includeVirtualItems = false);
    ~NativeDesktopPort() override;

    NativeDesktopPort(const NativeDesktopPort&) = delete;
    NativeDesktopPort& operator=(const NativeDesktopPort&) = delete;

    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) override;
    ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) override;
    ShellCallResult writePosition(const std::string& key, ShellPoint target) override;

    bool autoArrangeEnabled() override;
    bool alignToGridEnabled() override;
    DesktopMetrics desktopMetrics() override;

    // Desktop items the last snapshot left out. 0 means everything on the desktop is tracked.
    int skippedItems() const { return m_skipped; }
    // Explorer's icon cell size in shell px. False if the view cannot tell.
    bool itemSpacing(ShellPoint& out);

    // Drops every cached COM object and PIDL. Call on TaskbarCreated.
    void invalidate();

private:
    struct CachedItem {
        std::string key;
        PITEMID_CHILD childPidl = nullptr;  // owned, freed with CoTaskMemFree
    };

    bool m_includeVirtual = false;
    int m_skipped = 0;

    bool ensureView();
    ShellCallResult rebuildCache();
    const CachedItem* findCached(const std::string& key) const;
    void clearCache();

    IFolderView* m_view = nullptr;
    IFolderView2* m_view2 = nullptr;
    std::vector<CachedItem> m_items;
};

} // namespace motiva::workspace
