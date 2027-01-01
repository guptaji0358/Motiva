#include "workspace/NativeDesktopPort.h"

#include "workspace/IdentityResolver.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <exdisp.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <shlwapi.h>

#include <QString>

namespace motiva::workspace {

namespace {

// HRESULT values the caller must treat as "view not ready" or "access denied".
ShellStatus classify(HRESULT hr)
{
    if (SUCCEEDED(hr)) return ShellStatus::Ok;
    if (hr == E_ACCESSDENIED) return ShellStatus::AccessDenied;
    if (hr == E_POINTER || hr == E_NOINTERFACE || hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) {
        return ShellStatus::NotReady;
    }
    return ShellStatus::CallFailed;
}

ShellCallResult fromHr(HRESULT hr)
{
    ShellCallResult r;
    r.status = classify(hr);
    r.hr = static_cast<std::int32_t>(hr);
    return r;
}

ShellCallResult notReady()
{
    ShellCallResult r;
    r.status = ShellStatus::NotReady;
    return r;
}

// A shell item's name in the given form, or empty. SIGDN_FILESYSPATH is empty for virtual items.
QString nameOf(IShellItem* item, SIGDN form)
{
    LPWSTR psz = nullptr;
    if (FAILED(item->GetDisplayName(form, &psz)) || !psz) {
        return QString();
    }
    QString path = QString::fromWCharArray(psz);
    CoTaskMemFree(psz);
    return path;
}

ItemType typeOf(IShellItem* item, const QString& path)
{
    SFGAOF attrs = 0;
    if (SUCCEEDED(item->GetAttributes(SFGAO_FOLDER, &attrs)) && (attrs & SFGAO_FOLDER)) {
        return ItemType::Folder;
    }
    if (path.endsWith(QStringLiteral(".lnk"), Qt::CaseInsensitive)) {
        return ItemType::Shortcut;
    }
    return ItemType::File;
}

} // namespace

NativeDesktopPort::NativeDesktopPort(bool includeVirtualItems)
    : m_includeVirtual(includeVirtualItems)
{
}

NativeDesktopPort::~NativeDesktopPort()
{
    invalidate();
}

void NativeDesktopPort::invalidate()
{
    clearCache();
    if (m_view2) { m_view2->Release(); m_view2 = nullptr; }
    if (m_view) { m_view->Release(); m_view = nullptr; }
}

void NativeDesktopPort::clearCache()
{
    for (CachedItem& c : m_items) {
        if (c.childPidl) CoTaskMemFree(c.childPidl);
    }
    m_items.clear();
}

bool NativeDesktopPort::ensureView()
{
    if (m_view) return true;

    IShellWindows* windows = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER,
                                IID_PPV_ARGS(&windows))) || !windows) {
        return false;
    }

    VARIANT loc;
    VariantInit(&loc);
    loc.vt = VT_I4;
    loc.lVal = CSIDL_DESKTOP;
    VARIANT empty;
    VariantInit(&empty);

    long hwnd = 0;
    IDispatch* disp = nullptr;
    HRESULT hr = windows->FindWindowSW(&loc, &empty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &disp);
    windows->Release();
    if (FAILED(hr) || !disp) {
        return false;
    }

    IServiceProvider* provider = nullptr;
    IShellBrowser* browser = nullptr;
    IShellView* shellView = nullptr;
    IFolderView* folderView = nullptr;

    hr = disp->QueryInterface(IID_PPV_ARGS(&provider));
    disp->Release();
    if (SUCCEEDED(hr) && provider) {
        hr = provider->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser));
        provider->Release();
    }
    if (SUCCEEDED(hr) && browser) {
        hr = browser->QueryActiveShellView(&shellView);
        browser->Release();
    }
    if (SUCCEEDED(hr) && shellView) {
        hr = shellView->QueryInterface(IID_PPV_ARGS(&folderView));
        shellView->Release();
    }
    if (FAILED(hr) || !folderView) {
        return false;
    }

    m_view = folderView;
    IFolderView2* v2 = nullptr;
    if (SUCCEEDED(m_view->QueryInterface(IID_PPV_ARGS(&v2)))) {
        m_view2 = v2;
    }
    return true;
}

ShellCallResult NativeDesktopPort::rebuildCache()
{
    clearCache();
    if (!ensureView()) {
        return notReady();
    }

    IShellItemArray* items = nullptr;
    HRESULT hr = m_view->Items(SVGIO_ALLVIEW, IID_PPV_ARGS(&items));
    if (FAILED(hr) || !items) {
        invalidate();  // drop handles so the next call re-acquires
        return fromHr(FAILED(hr) ? hr : E_POINTER);
    }

    DWORD count = 0;
    items->GetCount(&count);
    m_skipped = 0;
    for (DWORD i = 0; i < count; ++i) {
        IShellItem* item = nullptr;
        if (FAILED(items->GetItemAt(i, &item)) || !item) {
            ++m_skipped;
            continue;
        }

        const QString fsPath = nameOf(item, SIGDN_FILESYSPATH);
        const QString path = identityNameFor(
            fsPath, fsPath.isEmpty() ? nameOf(item, SIGDN_DESKTOPABSOLUTEPARSING) : QString(), m_includeVirtual);
        const std::size_t before = m_items.size();
        PIDLIST_ABSOLUTE full = nullptr;
        if (!path.isEmpty() && SUCCEEDED(SHGetIDListFromObject(item, &full)) && full) {
            PITEMID_CHILD child = ILCloneChild(ILFindLastID(full));
            CoTaskMemFree(full);
            if (child) {
                ShellItemIdentity identity{path, QString(), typeOf(item, path)};
                CachedItem c;
                c.key = identityKey(identity).toStdString();
                c.childPidl = child;
                m_items.push_back(c);
            }
        }
        if (m_items.size() == before) ++m_skipped;
        item->Release();
    }
    items->Release();
    return ShellCallResult{};
}

ShellCallResult NativeDesktopPort::snapshot(std::vector<ShellItemSnapshot>& out)
{
    out.clear();
    ShellCallResult r = rebuildCache();
    if (r.status != ShellStatus::Ok) return r;

    for (const CachedItem& c : m_items) {
        ShellItemSnapshot s;
        s.key = c.key;
        POINT pt{};
        if (SUCCEEDED(m_view->GetItemPosition(c.childPidl, &pt))) {
            s.position = ShellPoint{static_cast<int>(pt.x), static_cast<int>(pt.y)};
            s.positionKnown = true;
        }
        out.push_back(s);
    }
    return ShellCallResult{};
}

ShellCallResult NativeDesktopPort::readPosition(const std::string& key, ShellPoint& out, bool& known)
{
    known = false;
    if (!ensureView()) return notReady();
    const CachedItem* c = findCached(key);
    if (!c) return ShellCallResult{};  // unknown item: not an error, just not known

    POINT pt{};
    const HRESULT hr = m_view->GetItemPosition(c->childPidl, &pt);
    if (FAILED(hr)) return fromHr(hr);
    out = ShellPoint{static_cast<int>(pt.x), static_cast<int>(pt.y)};
    known = true;
    return ShellCallResult{};
}

ShellCallResult NativeDesktopPort::writePosition(const std::string& key, ShellPoint target)
{
    if (!ensureView()) return notReady();
    const CachedItem* c = findCached(key);
    if (!c) {
        // Positions are written only for items seen in the current snapshot.
        return ShellCallResult{};
    }

    POINT pt{static_cast<LONG>(target.x), static_cast<LONG>(target.y)};
    PCUITEMID_CHILD arr[1] = {c->childPidl};
    const HRESULT hr = m_view->SelectAndPositionItems(1, arr, &pt, SVSI_POSITIONITEM);
    return fromHr(hr);
}

const NativeDesktopPort::CachedItem* NativeDesktopPort::findCached(const std::string& key) const
{
    for (const CachedItem& c : m_items) {
        if (c.key == key) return &c;
    }
    return nullptr;
}

bool NativeDesktopPort::itemSpacing(ShellPoint& out)
{
    POINT pt{};
    if (!ensureView() || FAILED(m_view->GetSpacing(&pt)) || pt.x <= 0 || pt.y <= 0) return false;
    out = ShellPoint{static_cast<int>(pt.x), static_cast<int>(pt.y)};
    return true;
}

bool NativeDesktopPort::autoArrangeEnabled()
{
    if (!ensureView() || !m_view2) return true;  // unknown: assume on, so no write happens
    DWORD flags = 0;
    if (FAILED(m_view2->GetCurrentFolderFlags(&flags))) return true;
    return (flags & FWF_AUTOARRANGE) != 0;
}

bool NativeDesktopPort::alignToGridEnabled()
{
    if (!ensureView() || !m_view2) return true;
    DWORD flags = 0;
    if (FAILED(m_view2->GetCurrentFolderFlags(&flags))) return true;
    return (flags & FWF_SNAPTOGRID) != 0;
}

DesktopMetrics NativeDesktopPort::desktopMetrics()
{
    DesktopMetrics d;
    d.origin = ShellPoint{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN)};
    d.width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    d.height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return d;
}

} // namespace motiva::workspace
