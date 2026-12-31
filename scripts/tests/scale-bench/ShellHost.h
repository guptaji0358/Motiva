#pragma once
// Child-process side of the scale benchmark: hosts a real Explorer folder view (IExplorerBrowser)
// on a temp folder, off-screen, and hands its IFolderView to the parent as a marshalled
// cross-process COM reference. It never looks up or touches the desktop view.

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objidl.h>
#include <shlwapi.h>

#include <cstdio>
#include <string>
#include <vector>

namespace scalehost {

inline void pumpFor(DWORD ms)
{
    const ULONGLONG end = GetTickCount64() + ms;
    do {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 15, QS_ALLINPUT);
    } while (GetTickCount64() < end);
}

// Handoff file: 8 bytes HWND, then the CoMarshalInterface stream.
inline int runHost(const wchar_t* dir, int expected, const wchar_t* handoff, DWORD parentPid)
{
    if (FAILED(OleInitialize(nullptr))) return 10;
    HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
    if (!parent) return 11;

    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"MotivaScaleBenchHost",
                                WS_POPUP, -30000, -30000, 1600, 1000, nullptr, nullptr, nullptr, nullptr);
    if (!hwnd) return 12;
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);

    IExplorerBrowser* eb = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ExplorerBrowser, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&eb)))) return 13;
    eb->SetOptions(EBO_NOPERSISTVIEWSTATE);
    RECT rc{0, 0, 1600, 1000};
    // FWF_DESKTOP selects the classic SysListView32 the real desktop uses; the default DirectUI
    // view returns E_NOTIMPL from GetItemPosition. It is a view style only: the folder is `dir`.
    FOLDERSETTINGS fs{FVM_ICON, FWF_DESKTOP};
    if (FAILED(eb->Initialize(hwnd, &rc, &fs))) return 14;

    PIDLIST_ABSOLUTE pidl = nullptr;
    if (FAILED(SHParseDisplayName(dir, nullptr, &pidl, 0, nullptr))) return 15;
    const ULONGLONG t0 = GetTickCount64();
    if (FAILED(eb->BrowseToIDList(pidl, SBSP_ABSOLUTE))) return 16;

    IFolderView2* view2 = nullptr;
    int count = -1;
    while (GetTickCount64() - t0 < 180000) {
        pumpFor(100);
        if (!view2) eb->GetCurrentView(IID_PPV_ARGS(&view2));
        if (view2 && SUCCEEDED(view2->ItemCount(SVGIO_ALLVIEW, &count)) && count == expected) break;
        if (WaitForSingleObject(parent, 0) == WAIT_OBJECT_0) return 17;
    }
    if (!view2 || count != expected) return 18;
    view2->SetCurrentFolderFlags(FWF_AUTOARRANGE | FWF_SNAPTOGRID, 0);
    pumpFor(3000);  // let the view finish its initial layout

    IFolderView* view = nullptr;
    if (FAILED(view2->QueryInterface(IID_PPV_ARGS(&view)))) return 19;
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) return 20;
    if (FAILED(CoMarshalInterface(stream, IID_IFolderView, view, MSHCTX_LOCAL, nullptr, MSHLFLAGS_NORMAL))) return 21;
    STATSTG st{};
    stream->Stat(&st, STATFLAG_NONAME);
    std::vector<char> bytes(static_cast<size_t>(st.cbSize.QuadPart));
    LARGE_INTEGER zero{};
    stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    ULONG got = 0;
    stream->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &got);

    const std::wstring tmp = std::wstring(handoff) + L".part";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f) return 22;
    const long long h = reinterpret_cast<long long>(hwnd);
    fwrite(&h, sizeof h, 1, f);
    fwrite(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    if (!MoveFileW(tmp.c_str(), handoff)) return 23;

    // Serve COM calls until the parent closes the window or exits.
    while (IsWindow(hwnd) && WaitForSingleObject(parent, 0) != WAIT_OBJECT_0) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_APP + 77) { DestroyWindow(hwnd); break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        MsgWaitForMultipleObjects(1, &parent, FALSE, INFINITE, QS_ALLINPUT);
    }
    return 0;
}

} // namespace scalehost
