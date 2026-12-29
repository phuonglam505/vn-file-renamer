#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <process.h>

#include <sstream>
#include <string>
#include <vector>

#include "version.h"
#include "renamer.h"
#include "updater.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

namespace {

static const int IDI_APPICON = 101;

// Control IDs
enum ControlId {
    IDC_LBL_FOLDER = 101,
    IDC_EDIT_FOLDER = 102,
    IDC_BTN_BROWSE = 103,
    IDC_BTN_RESCAN = 104,

    IDC_GRP_OPTIONS = 110,
    IDC_CHK_VIETNAMESE = 111,
    IDC_CHK_SPECIAL = 112,
    IDC_LBL_SEP = 113,
    IDC_CMB_SEP = 114,
    IDC_CHK_LOWER_EXT = 115,

    IDC_LBL_CASE = 120,
    IDC_CMB_CASE = 121,
    IDC_CHK_SHORTEN = 122,
    IDC_EDIT_MAXLEN = 123,
    IDC_SPIN_MAXLEN = 124,
    IDC_LBL_CHARS = 125,
    IDC_CMB_SHORTEN = 126,

    IDC_LBL_SCOPE = 130,
    IDC_CMB_SCOPE = 131,
    IDC_CHK_SUBFOLDERS = 132,
    IDC_CHK_ONLY_CHANGED = 133,

    IDC_BTN_SELECT_ALL = 140,
    IDC_BTN_DESELECT_ALL = 141,
    IDC_LBL_HINT = 142,
    IDC_BTN_UPDATE = 143,

    IDC_LIST_PREVIEW = 150,

    IDC_LBL_SUMMARY = 160,
    IDC_BTN_UNDO = 161,
    IDC_BTN_RENAME = 162,
    IDC_STATUSBAR = 163
};

enum AppMessages {
    WM_APP_UPDATE_CHECK_DONE  = WM_APP + 10,
    WM_APP_UPDATE_DL_PROGRESS = WM_APP + 11,
    WM_APP_UPDATE_DL_DONE     = WM_APP + 12
};

struct AppState {
    HINSTANCE hInst;
    HWND hwndMain;
    HFONT hFont;
    HFONT hFontBold;
    int dpi;

    // Controls
    HWND lblFolder, editFolder, btnBrowse, btnRescan;
    HWND grpOptions;
    HWND chkVietnamese, chkSpecial, lblSep, cmbSep, chkLowerExt;
    HWND lblCase, cmbCase, chkShorten, editMaxLen, spinMaxLen, lblChars, cmbShorten;
    HWND lblScope, cmbScope, chkSubfolders, chkOnlyChanged;
    HWND btnSelectAll, btnDeselectAll, lblHint, btnUpdate;
    HWND listPreview;
    HWND lblSummary, btnUndo, btnRename, statusBar;

    // Data
    std::wstring currentRootDir;
    std::vector<std::wstring> droppedPaths;
    bool usingDroppedFiles;
    std::vector<renamer::RenameItem> items;
    std::vector<size_t> visibleIndices; // Maps ListView row -> index in items
    std::vector<renamer::UndoEntry> lastUndo;
    bool populatingList;
    bool updatingControls;
    bool updateBusy;
    std::wstring pendingUpdateTag;

    AppState()
        : hInst(NULL), hwndMain(NULL), hFont(NULL), hFontBold(NULL), dpi(96)
        , lblFolder(NULL), editFolder(NULL), btnBrowse(NULL), btnRescan(NULL)
        , grpOptions(NULL)
        , chkVietnamese(NULL), chkSpecial(NULL), lblSep(NULL), cmbSep(NULL), chkLowerExt(NULL)
        , lblCase(NULL), cmbCase(NULL), chkShorten(NULL), editMaxLen(NULL), spinMaxLen(NULL), lblChars(NULL), cmbShorten(NULL)
        , lblScope(NULL), cmbScope(NULL), chkSubfolders(NULL), chkOnlyChanged(NULL)
        , btnSelectAll(NULL), btnDeselectAll(NULL), lblHint(NULL), btnUpdate(NULL)
        , listPreview(NULL)
        , lblSummary(NULL), btnUndo(NULL), btnRename(NULL), statusBar(NULL)
        , usingDroppedFiles(false), populatingList(false), updatingControls(false)
        , updateBusy(false)
    {}
};

AppState g_app;

int S(int px) {
    return MulDiv(px, g_app.dpi, 96);
}

void SetCtrlFont(HWND h, bool bold = false) {
    if (h) {
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? g_app.hFontBold : g_app.hFont), TRUE);
    }
}

std::wstring GetWindowTextStr(HWND h) {
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return L"";
    std::wstring s(static_cast<size_t>(len) + 1, L'\0');
    GetWindowTextW(h, &s[0], len + 1);
    s.resize(static_cast<size_t>(len));
    return s;
}

void SetStatusText(const std::wstring& msg) {
    if (g_app.statusBar) {
        SendMessageW(g_app.statusBar, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(msg.c_str()));
    }
}

renamer::RenameOptions ReadOptionsFromUI() {
    renamer::RenameOptions opts;
    opts.removeVietnamese = (SendMessageW(g_app.chkVietnamese, BM_GETCHECK, 0, 0) == BST_CHECKED);
    opts.removeSpecialChars = (SendMessageW(g_app.chkSpecial, BM_GETCHECK, 0, 0) == BST_CHECKED);

    int sepIdx = static_cast<int>(SendMessageW(g_app.cmbSep, CB_GETCURSEL, 0, 0));
    switch (sepIdx) {
        case 0: opts.separatorMode = renamer::SEP_UNDERSCORE; break;
        case 1: opts.separatorMode = renamer::SEP_HYPHEN; break;
        case 2: opts.separatorMode = renamer::SEP_KEEP_SPACE; break;
        case 3: opts.separatorMode = renamer::SEP_NONE; break;
        default: opts.separatorMode = renamer::SEP_UNDERSCORE; break;
    }

    opts.lowercaseExtension = (SendMessageW(g_app.chkLowerExt, BM_GETCHECK, 0, 0) == BST_CHECKED);

    int caseIdx = static_cast<int>(SendMessageW(g_app.cmbCase, CB_GETCURSEL, 0, 0));
    if (caseIdx >= 0 && caseIdx <= 4) {
        opts.caseMode = static_cast<renamer::CaseMode>(caseIdx);
    }

    opts.shortenName = (SendMessageW(g_app.chkShorten, BM_GETCHECK, 0, 0) == BST_CHECKED);
    std::wstring maxStr = GetWindowTextStr(g_app.editMaxLen);
    int maxVal = _wtoi(maxStr.c_str());
    if (maxVal < 3) maxVal = 3;
    if (maxVal > 240) maxVal = 240;
    opts.maxLength = maxVal;

    int shortIdx = static_cast<int>(SendMessageW(g_app.cmbShorten, CB_GETCURSEL, 0, 0));
    if (shortIdx >= 0 && shortIdx <= 2) {
        opts.shortenMode = static_cast<renamer::ShortenMode>(shortIdx);
    }

    int scopeIdx = static_cast<int>(SendMessageW(g_app.cmbScope, CB_GETCURSEL, 0, 0));
    if (scopeIdx >= 0 && scopeIdx <= 2) {
        opts.scope = static_cast<renamer::TargetScope>(scopeIdx);
    }

    opts.includeSubfolders = (SendMessageW(g_app.chkSubfolders, BM_GETCHECK, 0, 0) == BST_CHECKED);
    return opts;
}

void UpdateShortenControlsEnabled() {
    bool on = (SendMessageW(g_app.chkShorten, BM_GETCHECK, 0, 0) == BST_CHECKED);
    EnableWindow(g_app.editMaxLen, on ? TRUE : FALSE);
    EnableWindow(g_app.spinMaxLen, on ? TRUE : FALSE);
    EnableWindow(g_app.cmbShorten, on ? TRUE : FALSE);
}

void UpdateSummaryAndButtons() {
    int total = static_cast<int>(g_app.items.size());
    int willChange = 0;
    int selectedChange = 0;
    int collisions = 0;

    for (size_t i = 0; i < g_app.items.size(); ++i) {
        const renamer::RenameItem& it = g_app.items[i];
        if (it.newName != it.oldName) {
            ++willChange;
            if (it.selected) {
                ++selectedChange;
                if (it.status == renamer::STATUS_COLLISION_RESOLVED) {
                    ++collisions;
                }
            }
        }
    }

    std::wostringstream oss;
    oss << L"Tổng: " << total << L" mục  |  Có thay đổi: " << willChange
        << L"  |  Sẽ đổi tên: " << selectedChange;
    if (collisions > 0) {
        oss << L"  (Trùng tên tự xử lý: " << collisions << L")";
    }
    SetWindowTextW(g_app.lblSummary, oss.str().c_str());

    EnableWindow(g_app.btnRename, selectedChange > 0 ? TRUE : FALSE);
    EnableWindow(g_app.btnUndo, !g_app.lastUndo.empty() ? TRUE : FALSE);
}

void PopulateListView() {
    g_app.populatingList = true;
    SendMessageW(g_app.listPreview, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_app.listPreview);
    g_app.visibleIndices.clear();

    bool onlyChanged = (SendMessageW(g_app.chkOnlyChanged, BM_GETCHECK, 0, 0) == BST_CHECKED);

    int row = 0;
    for (size_t i = 0; i < g_app.items.size(); ++i) {
        const renamer::RenameItem& it = g_app.items[i];
        if (onlyChanged && it.status == renamer::STATUS_UNCHANGED) {
            continue;
        }

        g_app.visibleIndices.push_back(i);

        LVITEMW lvi;
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = row;
        lvi.iSubItem = 0;
        lvi.lParam = static_cast<LPARAM>(i);
        std::wstring typeStr = it.isDirectory ? L"[Thư mục]" : L"File";
        lvi.pszText = const_cast<LPWSTR>(typeStr.c_str());

        int inserted = ListView_InsertItem(g_app.listPreview, &lvi);
        if (inserted >= 0) {
            ListView_SetItemText(g_app.listPreview, inserted, 1, const_cast<LPWSTR>(it.oldName.c_str()));
            ListView_SetItemText(g_app.listPreview, inserted, 2, const_cast<LPWSTR>(it.newName.c_str()));
            ListView_SetItemText(g_app.listPreview, inserted, 3, const_cast<LPWSTR>(it.statusText.c_str()));
            std::wstring rel = it.relativeDir.empty() ? L"." : it.relativeDir;
            ListView_SetItemText(g_app.listPreview, inserted, 4, const_cast<LPWSTR>(rel.c_str()));
            ListView_SetCheckState(g_app.listPreview, inserted, it.selected ? TRUE : FALSE);
        }
        ++row;
    }

    SendMessageW(g_app.listPreview, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_app.listPreview, NULL, TRUE);
    g_app.populatingList = false;

    UpdateSummaryAndButtons();
}

void RefreshPreviewOnly() {
    if (g_app.items.empty()) {
        PopulateListView();
        return;
    }
    renamer::RenameOptions opts = ReadOptionsFromUI();
    renamer::RecomputePreview(g_app.items, opts);
    PopulateListView();
}

void RescanSource() {
    renamer::RenameOptions opts = ReadOptionsFromUI();
    std::wstring err;
    bool ok = false;

    if (g_app.usingDroppedFiles && !g_app.droppedPaths.empty()) {
        ok = renamer::ScanDroppedPaths(g_app.droppedPaths, opts, g_app.items, err);
    } else {
        std::wstring path = renamer::NormalizeDirPath(GetWindowTextStr(g_app.editFolder));
        if (path.empty()) {
            g_app.items.clear();
            PopulateListView();
            SetStatusText(L"Hãy chọn thư mục hoặc kéo thả file/thư mục vào cửa sổ.");
            return;
        }
        g_app.currentRootDir = path;
        SetWindowTextW(g_app.editFolder, path.c_str());
        ok = renamer::ScanDirectory(path, opts, g_app.items, err);
    }

    if (!ok) {
        g_app.items.clear();
        PopulateListView();
        SetStatusText(L"Lỗi: " + err);
        MessageBoxW(g_app.hwndMain, err.c_str(), L"VN File Renamer", MB_OK | MB_ICONWARNING);
        return;
    }

    PopulateListView();
    std::wostringstream oss;
    oss << L"Đã quét xong " << g_app.items.size() << L" mục.";
    SetStatusText(oss.str());
}

// Modern Vista/Server 2008/Win7/Win11 folder picker via IFileOpenDialog,
// with automatic fallback to SHBrowseForFolderW if COM dialog is unavailable.
bool BrowseForFolderDialog(HWND hwndOwner, std::wstring& outPath) {
    IFileOpenDialog* pfd = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
    if (SUCCEEDED(hr) && pfd != NULL) {
        DWORD dwOptions = 0;
        if (SUCCEEDED(pfd->GetOptions(&dwOptions))) {
            pfd->SetOptions(dwOptions | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        }
        pfd->SetTitle(L"Chọn thư mục chứa file / thư mục cần đổi tên");

        hr = pfd->Show(hwndOwner);
        if (SUCCEEDED(hr)) {
            IShellItem* psi = NULL;
            if (SUCCEEDED(pfd->GetResult(&psi)) && psi != NULL) {
                PWSTR pszPath = NULL;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath != NULL) {
                    outPath = pszPath;
                    CoTaskMemFree(pszPath);
                    psi->Release();
                    pfd->Release();
                    return true;
                }
                psi->Release();
            }
        }
        pfd->Release();
        return false;
    }

    // Fallback: SHBrowseForFolderW (works on every Windows version)
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = hwndOwner;
    bi.lpszTitle = L"Chọn thư mục cần đổi tên:";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl != NULL) {
        wchar_t pathBuf[MAX_PATH] = { 0 };
        bool ok = (SHGetPathFromIDListW(pidl, pathBuf) != FALSE);
        CoTaskMemFree(pidl);
        if (ok) {
            outPath = pathBuf;
            return true;
        }
    }
    return false;
}

void OnBrowseFolder() {
    std::wstring chosen;
    if (BrowseForFolderDialog(g_app.hwndMain, chosen)) {
        g_app.usingDroppedFiles = false;
        g_app.droppedPaths.clear();
        g_app.currentRootDir = renamer::NormalizeDirPath(chosen);
        SetWindowTextW(g_app.editFolder, g_app.currentRootDir.c_str());
        RescanSource();
    }
}

void OnSelectAll(bool select) {
    for (size_t i = 0; i < g_app.items.size(); ++i) {
        g_app.items[i].selected = select;
    }
    RefreshPreviewOnly();
}

void OnExecuteRename() {
    int count = 0;
    for (size_t i = 0; i < g_app.items.size(); ++i) {
        if (g_app.items[i].selected && g_app.items[i].newName != g_app.items[i].oldName) {
            ++count;
        }
    }
    if (count == 0) {
        MessageBoxW(g_app.hwndMain, L"Không có mục nào cần đổi tên.", L"VN File Renamer", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wostringstream confirmMsg;
    confirmMsg << L"Bạn có chắc chắn muốn đổi tên " << count << L" mục đã chọn không?\n\n"
               << L"(Bạn có thể bấm 'Hoàn tác (Undo)' ngay sau đó nếu cần khôi phục.)";
    if (MessageBoxW(g_app.hwndMain, confirmMsg.str().c_str(), L"Xác nhận đổi tên", MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }

    SetCursor(LoadCursor(NULL, IDC_WAIT));
    renamer::BatchResult res = renamer::ExecuteRenames(g_app.items);
    SetCursor(LoadCursor(NULL, IDC_ARROW));

    if (!res.undoEntries.empty()) {
        g_app.lastUndo = res.undoEntries;
    }

    // Update dropped paths if user dropped individual files so Rescan stays consistent
    if (g_app.usingDroppedFiles && !res.undoEntries.empty()) {
        g_app.droppedPaths.clear();
        for (size_t i = 0; i < g_app.items.size(); ++i) {
            g_app.droppedPaths.push_back(renamer::JoinPath(g_app.items[i].parentDir, g_app.items[i].oldName));
        }
    }

    PopulateListView();

    std::wostringstream summary;
    summary << L"Hoàn tất! Thành công: " << res.succeeded << L" | Lỗi: " << res.failed;
    SetStatusText(summary.str());

    if (res.failed > 0) {
        summary << L"\n\nMột số mục gặp lỗi (có thể đang được mở bởi chương trình khác hoặc thiếu quyền truy cập). Hãy xem cột 'Trạng thái'.";
        MessageBoxW(g_app.hwndMain, summary.str().c_str(), L"Kết quả đổi tên", MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_app.hwndMain, summary.str().c_str(), L"Kết quả đổi tên", MB_OK | MB_ICONINFORMATION);
    }
}

void OnUndo() {
    if (g_app.lastUndo.empty()) return;

    std::wostringstream msg;
    msg << L"Khôi phục lại tên cũ cho " << g_app.lastUndo.size() << L" mục vừa đổi tên?";
    if (MessageBoxW(g_app.hwndMain, msg.str().c_str(), L"Xác nhận hoàn tác", MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }

    std::vector<std::wstring> errors;
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    renamer::BatchResult res = renamer::ExecuteUndo(g_app.lastUndo, errors);
    SetCursor(LoadCursor(NULL, IDC_ARROW));

    if (g_app.usingDroppedFiles) {
        g_app.droppedPaths.clear();
        for (size_t i = 0; i < g_app.lastUndo.size(); ++i) {
            g_app.droppedPaths.push_back(renamer::JoinPath(g_app.lastUndo[i].parentDir, g_app.lastUndo[i].beforeName));
        }
    }

    g_app.lastUndo.clear();
    RescanSource();

    std::wostringstream done;
    done << L"Đã hoàn tác! Thành công: " << res.succeeded << L" | Lỗi: " << res.failed;
    SetStatusText(done.str());

    if (!errors.empty()) {
        done << L"\n\nChi tiết lỗi:\n";
        for (size_t i = 0; i < errors.size() && i < 10; ++i) {
            done << L"- " << errors[i] << L"\n";
        }
        MessageBoxW(g_app.hwndMain, done.str().c_str(), L"Kết quả hoàn tác", MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_app.hwndMain, done.str().c_str(), L"Kết quả hoàn tác", MB_OK | MB_ICONINFORMATION);
    }
}

void OnDropFiles(HDROP hDrop) {
    UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0);
    std::vector<std::wstring> paths;
    paths.reserve(count);

    for (UINT i = 0; i < count; ++i) {
        UINT len = DragQueryFileW(hDrop, i, NULL, 0);
        if (len > 0) {
            std::wstring p(len + 1, L'\0');
            DragQueryFileW(hDrop, i, &p[0], len + 1);
            p.resize(len);
            paths.push_back(renamer::NormalizeDirPath(p));
        }
    }
    DragFinish(hDrop);

    if (paths.empty()) return;

    if (paths.size() == 1) {
        DWORD attrs = GetFileAttributesW(renamer::ToLongPath(paths[0]).c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            g_app.usingDroppedFiles = false;
            g_app.droppedPaths.clear();
            g_app.currentRootDir = paths[0];
            SetWindowTextW(g_app.editFolder, paths[0].c_str());
            RescanSource();
            return;
        }
    }

    g_app.usingDroppedFiles = true;
    g_app.droppedPaths = paths;
    std::wostringstream lbl;
    lbl << L"[Đã kéo thả " << paths.size() << L" mục]";
    SetWindowTextW(g_app.editFolder, lbl.str().c_str());
    RescanSource();
}

// --- GitHub Auto-Update Async Workers & UI Handlers ---

bool IsCurrentBuild64Bit() {
#ifdef _WIN64
    return true;
#else
    return false;
#endif
}

struct CheckUpdateTaskArgs {
    HWND hwnd;
    bool manual;
    bool cleanupOnly;
};

struct DownloadUpdateTaskArgs {
    HWND hwnd;
    std::wstring downloadUrl;
    std::wstring tempFilePath;
    std::wstring latestVersion;
    std::wstring tagName;
    std::wstring htmlUrl;
    DWORD lastTick;
};

struct DownloadUpdateDonePayload {
    bool succeeded;
    std::wstring tempFilePath;
    std::wstring latestVersion;
    std::wstring tagName;
    std::wstring htmlUrl;
    std::wstring errorMessage;
};

unsigned __stdcall CheckUpdateThreadProc(void* param) {
    CheckUpdateTaskArgs* args = static_cast<CheckUpdateTaskArgs*>(param);
    HWND hwnd = args->hwnd;
    bool manual = args->manual;
    bool cleanupOnly = args->cleanupOnly;
    delete args;

    // Always clean up any "<exe>.old" left over from a previous self-update
    updater::CleanupOldExecutable();
    if (cleanupOnly) {
        return 0;
    }

    if (!manual) {
        // Brief startup delay so main window opens and renders instantaneously
        for (int i = 0; i < 12; ++i) {
            if (!IsWindow(hwnd)) return 0;
            Sleep(100);
        }
    }

    if (!IsWindow(hwnd)) return 0;

    updater::ReleaseInfo* info = new updater::ReleaseInfo(
        updater::CheckForUpdates(APP_VERSION_STR_W, IsCurrentBuild64Bit()));

    if (!IsWindow(hwnd) || !PostMessageW(hwnd, WM_APP_UPDATE_CHECK_DONE, manual ? 1 : 0, reinterpret_cast<LPARAM>(info))) {
        delete info;
    }
    return 0;
}

bool OnDownloadProgressThunk(DWORD bytesRead, DWORD totalBytes, void* userData) {
    DownloadUpdateTaskArgs* args = static_cast<DownloadUpdateTaskArgs*>(userData);
    if (!IsWindow(args->hwnd)) return false;

    DWORD now = GetTickCount();
    if (now - args->lastTick >= 80 || (totalBytes > 0 && bytesRead >= totalBytes)) {
        args->lastTick = now;
        PostMessageW(args->hwnd, WM_APP_UPDATE_DL_PROGRESS, static_cast<WPARAM>(bytesRead), static_cast<LPARAM>(totalBytes));
    }
    return true;
}

unsigned __stdcall DownloadUpdateThreadProc(void* param) {
    DownloadUpdateTaskArgs* args = static_cast<DownloadUpdateTaskArgs*>(param);
    HWND hwnd = args->hwnd;

    DownloadUpdateDonePayload* done = new DownloadUpdateDonePayload();
    done->tempFilePath = args->tempFilePath;
    done->latestVersion = args->latestVersion;
    done->tagName = args->tagName;
    done->htmlUrl = args->htmlUrl;

    std::wstring err;
    done->succeeded = updater::DownloadUpdateFile(
        args->downloadUrl,
        args->tempFilePath,
        &OnDownloadProgressThunk,
        args,
        err);
    done->errorMessage = err;

    delete args;

    if (!IsWindow(hwnd) || !PostMessageW(hwnd, WM_APP_UPDATE_DL_DONE, done->succeeded ? 1 : 0, reinterpret_cast<LPARAM>(done))) {
        if (!done->tempFilePath.empty()) {
            DeleteFileW(renamer::ToLongPath(done->tempFilePath).c_str());
        }
        delete done;
    }
    return 0;
}

void RestoreUpdateButtonLabel() {
    if (!g_app.btnUpdate) return;
    EnableWindow(g_app.btnUpdate, TRUE);
    if (!g_app.pendingUpdateTag.empty()) {
        std::wstring lbl = L"Cập nhật " + g_app.pendingUpdateTag + L"!";
        SetWindowTextW(g_app.btnUpdate, lbl.c_str());
        SetCtrlFont(g_app.btnUpdate, true);
    } else {
        SetWindowTextW(g_app.btnUpdate, L"Kiểm tra cập nhật");
        SetCtrlFont(g_app.btnUpdate, false);
    }
}

void StartUpdateCheck(bool manual, bool cleanupOnly = false) {
    if (!cleanupOnly && g_app.updateBusy) return;

    CheckUpdateTaskArgs* args = new CheckUpdateTaskArgs();
    args->hwnd = g_app.hwndMain;
    args->manual = manual;
    args->cleanupOnly = cleanupOnly;

    if (!cleanupOnly && manual) {
        g_app.updateBusy = true;
        EnableWindow(g_app.btnUpdate, FALSE);
        SetWindowTextW(g_app.btnUpdate, L"Đang kiểm tra...");
        SetStatusText(L"Đang kiểm tra phiên bản mới trên GitHub...");
    }

    uintptr_t hThread = _beginthreadex(NULL, 0, &CheckUpdateThreadProc, args, 0, NULL);
    if (hThread != 0) {
        CloseHandle(reinterpret_cast<HANDLE>(hThread));
    } else {
        delete args;
        if (!cleanupOnly && manual) {
            g_app.updateBusy = false;
            RestoreUpdateButtonLabel();
            SetStatusText(L"Không thể tạo luồng kiểm tra cập nhật.");
        }
    }
}

void StartUpdateDownload(const updater::ReleaseInfo& info) {
    if (g_app.updateBusy) return;

    wchar_t tempDir[MAX_PATH] = { 0 };
    DWORD tLen = GetTempPathW(MAX_PATH, tempDir);
    std::wstring baseDir = (tLen > 0 && tLen < MAX_PATH) ? std::wstring(tempDir) : L".\\";
    std::wostringstream tmpName;
    tmpName << renamer::NormalizeDirPath(baseDir) << L"\\VNFileRenamer_Update_"
            << GetCurrentProcessId() << L"_" << GetTickCount() << L".exe";

    DownloadUpdateTaskArgs* args = new DownloadUpdateTaskArgs();
    args->hwnd = g_app.hwndMain;
    args->downloadUrl = info.downloadUrl;
    args->tempFilePath = tmpName.str();
    args->latestVersion = info.latestVersion;
    args->tagName = info.tagName;
    args->htmlUrl = info.htmlUrl;
    args->lastTick = 0;

    g_app.updateBusy = true;
    EnableWindow(g_app.btnUpdate, FALSE);
    SetWindowTextW(g_app.btnUpdate, L"Đang tải về...");
    SetStatusText(L"Đang tải bản cập nhật " + info.tagName + L" từ GitHub...");

    uintptr_t hThread = _beginthreadex(NULL, 0, &DownloadUpdateThreadProc, args, 0, NULL);
    if (hThread != 0) {
        CloseHandle(reinterpret_cast<HANDLE>(hThread));
    } else {
        delete args;
        g_app.updateBusy = false;
        RestoreUpdateButtonLabel();
        MessageBoxW(g_app.hwndMain, L"Không thể khởi tạo tiến trình tải bản cập nhật.", L"Cập nhật", MB_OK | MB_ICONERROR);
    }
}

std::wstring FormatReleaseNotesPreview(const std::wstring& rawNotes) {
    if (rawNotes.empty()) return L"";
    std::wstring cleaned;
    cleaned.reserve(rawNotes.size());
    for (size_t i = 0; i < rawNotes.size(); ++i) {
        wchar_t c = rawNotes[i];
        if (c == L'\r') continue;
        if (c == L'*' || c == L'`') continue;
        // Strip leading markdown '#' headers cleanly
        if (c == L'#' && (i == 0 || rawNotes[i - 1] == L'\n')) {
            while (i < rawNotes.size() && (rawNotes[i] == L'#' || rawNotes[i] == L' ')) ++i;
            if (i < rawNotes.size() && rawNotes[i] != L'\r') {
                cleaned.push_back(rawNotes[i]);
            }
            continue;
        }
        cleaned.push_back(c);
    }
    const size_t kMaxChars = 520;
    if (cleaned.size() > kMaxChars) {
        cleaned = cleaned.substr(0, kMaxChars) + L"...";
    }
    return cleaned;
}

void OnUpdateCheckDone(bool manual, updater::ReleaseInfo* infoPtr) {
    updater::ReleaseInfo info = *infoPtr;
    delete infoPtr;

    g_app.updateBusy = false;

    if (!info.checkSucceeded) {
        RestoreUpdateButtonLabel();
        if (manual) {
            SetStatusText(info.errorMessage);
            std::wostringstream msg;
            msg << info.errorMessage << L"\n\n"
                << L"Bạn có muốn mở trang phát hành trên GitHub bằng trình duyệt để kiểm tra và tải thủ công không?";
            if (MessageBoxW(g_app.hwndMain, msg.str().c_str(), L"Kiểm tra cập nhật", MB_YESNO | MB_ICONWARNING) == IDYES) {
                ShellExecuteW(g_app.hwndMain, L"open", GITHUB_RELEASES_URL_W, NULL, NULL, SW_SHOWNORMAL);
            }
        }
        return;
    }

    if (!info.hasUpdate) {
        g_app.pendingUpdateTag.clear();
        RestoreUpdateButtonLabel();
        if (manual) {
            std::wostringstream msg;
            msg << L"Bạn đang sử dụng phiên bản mới nhất (v" << APP_VERSION_STR_W << L").";
            SetStatusText(msg.str());
            MessageBoxW(g_app.hwndMain, msg.str().c_str(), L"Kiểm tra cập nhật", MB_OK | MB_ICONINFORMATION);
        }
        return;
    }

    // Newer version available!
    g_app.pendingUpdateTag = info.tagName.empty() ? (L"v" + info.latestVersion) : info.tagName;
    RestoreUpdateButtonLabel();
    SetStatusText(L"Đã có phiên bản mới " + g_app.pendingUpdateTag + L" trên GitHub!");

    std::wostringstream prompt;
    prompt << L"Phát hiện phiên bản mới của VN File Renamer trên GitHub!\n\n"
           << L"• Phiên bản hiện tại: v" << APP_VERSION_STR_W << L"\n"
           << L"• Phiên bản mới nhất: " << g_app.pendingUpdateTag << L"\n";

    std::wstring notes = FormatReleaseNotesPreview(info.releaseNotes);
    if (!notes.empty()) {
        prompt << L"\nNội dung cập nhật:\n" << notes << L"\n";
    }

    prompt << L"\nBạn có muốn tự động tải về, cập nhật và khởi động lại ứng dụng ngay bây giờ không?";

    if (MessageBoxW(g_app.hwndMain, prompt.str().c_str(), L"Có bản cập nhật mới", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        StartUpdateDownload(info);
    }
}

void OnUpdateDownloadProgress(DWORD bytesRead, DWORD totalBytes) {
    std::wostringstream oss;
    oss << L"Đang tải bản cập nhật " << g_app.pendingUpdateTag << L"... ";
    if (totalBytes > 0) {
        DWORD pct = static_cast<DWORD>((static_cast<unsigned long long>(bytesRead) * 100ULL) / totalBytes);
        if (pct > 100) pct = 100;
        oss << pct << L"% (" << (bytesRead / 1024) << L" / " << (totalBytes / 1024) << L" KB)";
    } else {
        oss << (bytesRead / 1024) << L" KB";
    }
    SetStatusText(oss.str());
}

void OnUpdateDownloadDone(DownloadUpdateDonePayload* payload) {
    DownloadUpdateDonePayload res = *payload;
    delete payload;

    g_app.updateBusy = false;

    if (!res.succeeded) {
        RestoreUpdateButtonLabel();
        SetStatusText(L"Tải bản cập nhật thất bại: " + res.errorMessage);
        std::wostringstream msg;
        msg << L"Không thể tải tự động bản cập nhật:\n" << res.errorMessage
            << L"\n\nBạn có muốn mở trang GitHub Releases trên trình duyệt để tải trực tiếp không?";
        if (MessageBoxW(g_app.hwndMain, msg.str().c_str(), L"Lỗi cập nhật", MB_YESNO | MB_ICONWARNING) == IDYES) {
            std::wstring url = res.htmlUrl.empty() ? GITHUB_RELEASES_URL_W : res.htmlUrl;
            ShellExecuteW(g_app.hwndMain, L"open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
        }
        return;
    }

    SetStatusText(L"Đã tải xong bản cập nhật " + res.tagName + L". Đang áp dụng và khởi động lại...");

    std::wstring applyErr;
    if (updater::ApplyUpdateAndRestart(res.tempFilePath, res.latestVersion, applyErr)) {
        // Exit current instance cleanly so the newly launched updated binary takes over
        DestroyWindow(g_app.hwndMain);
        return;
    }

    DeleteFileW(renamer::ToLongPath(res.tempFilePath).c_str());
    RestoreUpdateButtonLabel();
    SetStatusText(L"Lỗi áp dụng bản cập nhật: " + applyErr);

    std::wostringstream errMsg;
    errMsg << applyErr << L"\n\nBạn có muốn mở trang tải bản mới trên GitHub không?";
    if (MessageBoxW(g_app.hwndMain, errMsg.str().c_str(), L"Cập nhật thất bại", MB_YESNO | MB_ICONERROR) == IDYES) {
        std::wstring url = res.htmlUrl.empty() ? GITHUB_RELEASES_URL_W : res.htmlUrl;
        ShellExecuteW(g_app.hwndMain, L"open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
}

void LayoutControls(int width, int height) {
    if (!g_app.listPreview) return;

    const int m = S(10);      // outer margin
    const int gap = S(8);     // control gap
    const int rowH = S(24);
    int y = m;

    // Row 1: Folder bar
    int btnRescanW = S(82);
    int btnBrowseW = S(115);
    int lblFolderW = S(64);
    int editFolderW = width - m * 2 - lblFolderW - btnBrowseW - btnRescanW - gap * 3;
    if (editFolderW < S(120)) editFolderW = S(120);

    MoveWindow(g_app.lblFolder, m, y + S(4), lblFolderW, rowH, TRUE);
    MoveWindow(g_app.editFolder, m + lblFolderW + gap, y, editFolderW, rowH, TRUE);
    MoveWindow(g_app.btnBrowse, m + lblFolderW + gap + editFolderW + gap, y - S(1), btnBrowseW, rowH + S(2), TRUE);
    MoveWindow(g_app.btnRescan, m + lblFolderW + gap + editFolderW + gap + btnBrowseW + gap, y - S(1), btnRescanW, rowH + S(2), TRUE);

    y += rowH + S(10);

    // Options GroupBox (3 rows inside)
    int grpH = S(116);
    MoveWindow(g_app.grpOptions, m, y, width - m * 2, grpH, TRUE);

    int gx = m + S(12);
    int gy = y + S(20);

    // Option Row 1
    int x = gx;
    MoveWindow(g_app.chkVietnamese, x, gy + S(2), S(140), S(20), TRUE); x += S(146);
    MoveWindow(g_app.chkSpecial, x, gy + S(2), S(138), S(20), TRUE); x += S(144);
    MoveWindow(g_app.lblSep, x, gy + S(4), S(68), S(20), TRUE); x += S(70);
    MoveWindow(g_app.cmbSep, x, gy, S(138), S(140), TRUE); x += S(148);
    MoveWindow(g_app.chkLowerExt, x, gy + S(2), S(165), S(20), TRUE);

    // Option Row 2
    gy += S(30);
    x = gx;
    MoveWindow(g_app.lblCase, x, gy + S(4), S(112), S(20), TRUE); x += S(114);
    MoveWindow(g_app.cmbCase, x, gy, S(168), S(160), TRUE); x += S(180);
    MoveWindow(g_app.chkShorten, x, gy + S(2), S(128), S(20), TRUE); x += S(130);
    MoveWindow(g_app.editMaxLen, x, gy, S(54), S(22), TRUE);
    SendMessageW(g_app.spinMaxLen, UDM_SETBUDDY, reinterpret_cast<WPARAM>(g_app.editMaxLen), 0);
    x += S(58);
    MoveWindow(g_app.lblChars, x, gy + S(4), S(38), S(20), TRUE); x += S(40);
    int cmbShortW = (width - m - S(12)) - x;
    if (cmbShortW > S(210)) cmbShortW = S(210);
    if (cmbShortW < S(120)) cmbShortW = S(120);
    MoveWindow(g_app.cmbShorten, x, gy, cmbShortW, S(140), TRUE);

    // Option Row 3
    gy += S(30);
    x = gx;
    MoveWindow(g_app.lblScope, x, gy + S(4), S(62), S(20), TRUE); x += S(64);
    MoveWindow(g_app.cmbScope, x, gy, S(148), S(140), TRUE); x += S(162);
    MoveWindow(g_app.chkSubfolders, x, gy + S(2), S(178), S(20), TRUE); x += S(186);
    MoveWindow(g_app.chkOnlyChanged, x, gy + S(2), S(195), S(20), TRUE);

    y += grpH + S(8);

    // Toolbar above ListView
    int btnUpdateW = S(142);
    MoveWindow(g_app.btnSelectAll, m, y, S(96), S(24), TRUE);
    MoveWindow(g_app.btnDeselectAll, m + S(102), y, S(96), S(24), TRUE);
    MoveWindow(g_app.btnUpdate, width - m - btnUpdateW, y, btnUpdateW, S(24), TRUE);
    int hintX = m + S(210);
    int hintW = width - m - btnUpdateW - gap - hintX;
    if (hintW < S(80)) hintW = S(80);
    MoveWindow(g_app.lblHint, hintX, y + S(4), hintW, S(20), TRUE);

    y += S(30);

    // Status bar at very bottom (2 panes: status on left, author on right)
    SendMessageW(g_app.statusBar, WM_SIZE, 0, 0);
    int authorPaneW = S(260);
    int sbParts[2] = { (width > authorPaneW + S(120)) ? (width - authorPaneW) : (width / 2), -1 };
    SendMessageW(g_app.statusBar, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(sbParts));
    SendMessageW(g_app.statusBar, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(L"Tác giả: hophuonglam@outlook.com"));
    RECT sbRect;
    GetWindowRect(g_app.statusBar, &sbRect);
    int sbH = sbRect.bottom - sbRect.top;

    // Bottom action row
    int actionH = S(32);
    int actionY = height - sbH - m - actionH;
    int btnRenameW = S(156);
    int btnUndoW = S(124);

    MoveWindow(g_app.btnRename, width - m - btnRenameW, actionY, btnRenameW, actionH, TRUE);
    MoveWindow(g_app.btnUndo, width - m - btnRenameW - gap - btnUndoW, actionY, btnUndoW, actionH, TRUE);
    int sumW = width - m * 2 - btnRenameW - btnUndoW - gap * 2;
    if (sumW < S(100)) sumW = S(100);
    MoveWindow(g_app.lblSummary, m, actionY + S(8), sumW, S(20), TRUE);

    // Preview ListView fills remaining middle space
    int listH = actionY - S(8) - y;
    if (listH < S(100)) listH = S(100);
    MoveWindow(g_app.listPreview, m, y, width - m * 2, listH, TRUE);

    // Adjust column widths nicely on first layout / resize
    int lvClientW = width - m * 2 - S(26);
    if (lvClientW > S(400)) {
        int col0 = S(92);
        int col3 = S(150);
        int col4 = S(125);
        int rem = lvClientW - col0 - col3 - col4;
        if (rem < S(200)) rem = S(200);
        int col1 = rem / 2;
        int col2 = rem - col1;
        ListView_SetColumnWidth(g_app.listPreview, 0, col0);
        ListView_SetColumnWidth(g_app.listPreview, 1, col1);
        ListView_SetColumnWidth(g_app.listPreview, 2, col2);
        ListView_SetColumnWidth(g_app.listPreview, 3, col3);
        ListView_SetColumnWidth(g_app.listPreview, 4, col4);
    }
}

void CreateChildControls(HWND hwnd) {
    HINSTANCE hInst = g_app.hInst;

    // Row 1: Folder
    g_app.lblFolder = CreateWindowW(L"STATIC", L"Thư mục:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_FOLDER, hInst, NULL);
    g_app.editFolder = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_EDIT_FOLDER, hInst, NULL);
    g_app.btnBrowse = CreateWindowW(L"BUTTON", L"Chọn thư mục...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_BROWSE, hInst, NULL);
    g_app.btnRescan = CreateWindowW(L"BUTTON", L"Quét lại", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_RESCAN, hInst, NULL);

    // Options GroupBox
    g_app.grpOptions = CreateWindowW(L"BUTTON", L"Tùy chọn đổi tên", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 0, 0, 0, 0, hwnd, (HMENU)IDC_GRP_OPTIONS, hInst, NULL);

    // Option Row 1
    g_app.chkVietnamese = CreateWindowW(L"BUTTON", L"Bỏ dấu tiếng Việt", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_VIETNAMESE, hInst, NULL);
    g_app.chkSpecial = CreateWindowW(L"BUTTON", L"Bỏ kí tự đặc biệt", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_SPECIAL, hInst, NULL);
    g_app.lblSep = CreateWindowW(L"STATIC", L"Thay bằng:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_SEP, hInst, NULL);
    g_app.cmbSep = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CMB_SEP, hInst, NULL);
    g_app.chkLowerExt = CreateWindowW(L"BUTTON", L"Đuôi file chữ thường", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_LOWER_EXT, hInst, NULL);

    // Option Row 2
    g_app.lblCase = CreateWindowW(L"STATIC", L"Chữ hoa / thường:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_CASE, hInst, NULL);
    g_app.cmbCase = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CMB_CASE, hInst, NULL);
    g_app.chkShorten = CreateWindowW(L"BUTTON", L"Rút gọn — Tối đa:", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_SHORTEN, hInst, NULL);
    g_app.editMaxLen = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"50", WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_RIGHT | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_EDIT_MAXLEN, hInst, NULL);
    g_app.spinMaxLen = CreateWindowW(UPDOWN_CLASSW, NULL, WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, 0, 0, 0, 0, hwnd, (HMENU)IDC_SPIN_MAXLEN, hInst, NULL);
    g_app.lblChars = CreateWindowW(L"STATIC", L"kí tự", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_CHARS, hInst, NULL);
    g_app.cmbShorten = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CMB_SHORTEN, hInst, NULL);

    // Option Row 3
    g_app.lblScope = CreateWindowW(L"STATIC", L"Phạm vi:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_SCOPE, hInst, NULL);
    g_app.cmbScope = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CMB_SCOPE, hInst, NULL);
    g_app.chkSubfolders = CreateWindowW(L"BUTTON", L"Bao gồm thư mục con", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_SUBFOLDERS, hInst, NULL);
    g_app.chkOnlyChanged = CreateWindowW(L"BUTTON", L"Chỉ hiện mục có thay đổi", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_CHK_ONLY_CHANGED, hInst, NULL);

    // Toolbar
    g_app.btnSelectAll = CreateWindowW(L"BUTTON", L"Chọn tất cả", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_SELECT_ALL, hInst, NULL);
    g_app.btnDeselectAll = CreateWindowW(L"BUTTON", L"Bỏ chọn tất cả", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_DESELECT_ALL, hInst, NULL);
    g_app.lblHint = CreateWindowW(L"STATIC", L"Mẹo: Bạn có thể kéo thả trực tiếp thư mục hoặc file vào cửa sổ này.", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_HINT, hInst, NULL);
    g_app.btnUpdate = CreateWindowW(L"BUTTON", L"Kiểm tra cập nhật", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_UPDATE, hInst, NULL);

    // Preview ListView
    g_app.listPreview = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | WS_TABSTOP,
        0, 0, 0, 0, hwnd, (HMENU)IDC_LIST_PREVIEW, hInst, NULL);
    ListView_SetExtendedListViewStyle(
        g_app.listPreview,
        LVS_EX_FULLROWSELECT | LVS_EX_CHECKBOXES | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    const wchar_t* cols[5] = { L"Loại", L"Tên cũ", L"Tên mới (Xem trước)", L"Trạng thái", L"Thư mục con" };
    int widths[5] = { S(90), S(240), S(240), S(150), S(120) };
    for (int i = 0; i < 5; ++i) {
        LVCOLUMNW col;
        ZeroMemory(&col, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.cx = widths[i];
        col.pszText = const_cast<LPWSTR>(cols[i]);
        col.iSubItem = i;
        ListView_InsertColumn(g_app.listPreview, i, &col);
    }

    // Bottom bar
    g_app.lblSummary = CreateWindowW(L"STATIC", L"Tổng: 0 mục", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)IDC_LBL_SUMMARY, hInst, NULL);
    g_app.btnUndo = CreateWindowW(L"BUTTON", L"Hoàn tác (Undo)", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_UNDO, hInst, NULL);
    g_app.btnRename = CreateWindowW(L"BUTTON", L"Thực hiện đổi tên", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, 0, 0, 0, 0, hwnd, (HMENU)IDC_BTN_RENAME, hInst, NULL);
    g_app.statusBar = CreateWindowW(STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, hwnd, (HMENU)IDC_STATUSBAR, hInst, NULL);

    // Apply fonts
    HWND allCtrls[] = {
        g_app.lblFolder, g_app.editFolder, g_app.btnBrowse, g_app.btnRescan,
        g_app.grpOptions, g_app.chkVietnamese, g_app.chkSpecial, g_app.lblSep, g_app.cmbSep, g_app.chkLowerExt,
        g_app.lblCase, g_app.cmbCase, g_app.chkShorten, g_app.editMaxLen, g_app.lblChars, g_app.cmbShorten,
        g_app.lblScope, g_app.cmbScope, g_app.chkSubfolders, g_app.chkOnlyChanged,
        g_app.btnSelectAll, g_app.btnDeselectAll, g_app.lblHint, g_app.btnUpdate,
        g_app.listPreview, g_app.lblSummary, g_app.btnUndo, g_app.statusBar
    };
    for (size_t i = 0; i < sizeof(allCtrls) / sizeof(allCtrls[0]); ++i) {
        SetCtrlFont(allCtrls[i], false);
    }
    SetCtrlFont(g_app.btnRename, true);

    // Populate dropdowns & default values
    g_app.updatingControls = true;

    SendMessageW(g_app.cmbSep, CB_ADDSTRING, 0, (LPARAM)L"Gạch dưới (_)");
    SendMessageW(g_app.cmbSep, CB_ADDSTRING, 0, (LPARAM)L"Gạch ngang (-)");
    SendMessageW(g_app.cmbSep, CB_ADDSTRING, 0, (LPARAM)L"Khoảng trắng ( )");
    SendMessageW(g_app.cmbSep, CB_ADDSTRING, 0, (LPARAM)L"Xóa bỏ (nối liền)");
    SendMessageW(g_app.cmbSep, CB_SETCURSEL, 0, 0);

    SendMessageW(g_app.cmbCase, CB_ADDSTRING, 0, (LPARAM)L"Giữ nguyên");
    SendMessageW(g_app.cmbCase, CB_ADDSTRING, 0, (LPARAM)L"chữ thường (lowercase)");
    SendMessageW(g_app.cmbCase, CB_ADDSTRING, 0, (LPARAM)L"CHỮ IN HOA (UPPERCASE)");
    SendMessageW(g_app.cmbCase, CB_ADDSTRING, 0, (LPARAM)L"Viết Hoa Từng Từ (Title)");
    SendMessageW(g_app.cmbCase, CB_ADDSTRING, 0, (LPARAM)L"Viết hoa đầu câu");
    SendMessageW(g_app.cmbCase, CB_SETCURSEL, 0, 0);

    SendMessageW(g_app.cmbShorten, CB_ADDSTRING, 0, (LPARAM)L"Cắt cuối (ưu tiên nguyên từ)");
    SendMessageW(g_app.cmbShorten, CB_ADDSTRING, 0, (LPARAM)L"Cắt cuối (đúng số kí tự)");
    SendMessageW(g_app.cmbShorten, CB_ADDSTRING, 0, (LPARAM)L"Giữ phần đầu & cuối");
    SendMessageW(g_app.cmbShorten, CB_SETCURSEL, 0, 0);

    SendMessageW(g_app.cmbScope, CB_ADDSTRING, 0, (LPARAM)L"File và Thư mục");
    SendMessageW(g_app.cmbScope, CB_ADDSTRING, 0, (LPARAM)L"Chỉ File");
    SendMessageW(g_app.cmbScope, CB_ADDSTRING, 0, (LPARAM)L"Chỉ Thư mục");
    SendMessageW(g_app.cmbScope, CB_SETCURSEL, 0, 0);

    SendMessageW(g_app.spinMaxLen, UDM_SETRANGE32, 3, 240);
    SendMessageW(g_app.spinMaxLen, UDM_SETPOS32, 0, 50);

    SendMessageW(g_app.chkVietnamese, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g_app.chkSpecial, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g_app.chkLowerExt, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g_app.chkShorten, BM_SETCHECK, BST_UNCHECKED, 0);
    SendMessageW(g_app.chkSubfolders, BM_SETCHECK, BST_UNCHECKED, 0);
    SendMessageW(g_app.chkOnlyChanged, BM_SETCHECK, BST_UNCHECKED, 0);

    UpdateShortenControlsEnabled();
    UpdateSummaryAndButtons();

    g_app.updatingControls = false;
    int initParts[2] = { S(650), -1 };
    SendMessageW(g_app.statusBar, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(initParts));
    SetStatusText(L"Sẵn sàng. Chọn thư mục hoặc kéo thả file/thư mục vào cửa sổ để bắt đầu.");
    SendMessageW(g_app.statusBar, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(L"Tác giả: hophuonglam@outlook.com"));
}

LRESULT HandleListCustomDraw(LPNMLVCUSTOMDRAW cd) {
    switch (cd->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            return CDRF_NOTIFYITEMDRAW;

        case CDDS_ITEMPREPAINT: {
            size_t row = static_cast<size_t>(cd->nmcd.dwItemSpec);
            if (row < g_app.visibleIndices.size()) {
                const renamer::RenameItem& it = g_app.items[g_app.visibleIndices[row]];
                switch (it.status) {
                    case renamer::STATUS_UNCHANGED:
                        cd->clrText = RGB(130, 130, 130);
                        break;
                    case renamer::STATUS_READY:
                        if (it.selected) {
                            cd->clrText = RGB(0, 70, 160);
                            cd->clrTextBk = RGB(244, 249, 255);
                        } else {
                            cd->clrText = RGB(120, 120, 120);
                        }
                        break;
                    case renamer::STATUS_COLLISION_RESOLVED:
                        cd->clrText = RGB(175, 90, 0);
                        cd->clrTextBk = RGB(255, 250, 238);
                        break;
                    case renamer::STATUS_RENAMED:
                        cd->clrText = RGB(0, 130, 0);
                        cd->clrTextBk = RGB(240, 255, 240);
                        break;
                    case renamer::STATUS_ERROR:
                        cd->clrText = RGB(195, 0, 0);
                        cd->clrTextBk = RGB(255, 242, 242);
                        break;
                }
            }
            return CDRF_NEWFONT;
        }
    }
    return CDRF_DODEFAULT;
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HDC hdc = GetDC(hwnd);
            g_app.dpi = GetDeviceCaps(hdc, LOGPIXELSY);
            if (g_app.dpi <= 0) g_app.dpi = 96;
            ReleaseDC(hwnd, hdc);

            int fontHeight = -MulDiv(9, g_app.dpi, 72);
            g_app.hFont = CreateFontW(fontHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            g_app.hFontBold = CreateFontW(fontHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

            CreateChildControls(hwnd);
            DragAcceptFiles(hwnd, TRUE);
            return 0;
        }

        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            LayoutControls(w, h);
            return 0;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = S(820);
            mmi->ptMinTrackSize.y = S(520);
            return 0;
        }

        case WM_DROPFILES: {
            OnDropFiles(reinterpret_cast<HDROP>(wParam));
            return 0;
        }

        case WM_COMMAND: {
            if (g_app.updatingControls) return 0;

            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            switch (id) {
                case IDC_BTN_BROWSE:
                    if (code == BN_CLICKED) OnBrowseFolder();
                    return 0;

                case IDC_BTN_RESCAN:
                    if (code == BN_CLICKED) {
                        g_app.usingDroppedFiles = false;
                        RescanSource();
                    }
                    return 0;

                case IDC_BTN_SELECT_ALL:
                    if (code == BN_CLICKED) OnSelectAll(true);
                    return 0;

                case IDC_BTN_DESELECT_ALL:
                    if (code == BN_CLICKED) OnSelectAll(false);
                    return 0;

                case IDC_BTN_UPDATE:
                    if (code == BN_CLICKED) StartUpdateCheck(true);
                    return 0;

                case IDC_BTN_RENAME:
                    if (code == BN_CLICKED) OnExecuteRename();
                    return 0;

                case IDC_BTN_UNDO:
                    if (code == BN_CLICKED) OnUndo();
                    return 0;

                case IDC_CHK_VIETNAMESE:
                case IDC_CHK_SPECIAL:
                case IDC_CHK_LOWER_EXT:
                    if (code == BN_CLICKED) RefreshPreviewOnly();
                    return 0;

                case IDC_CHK_SHORTEN:
                    if (code == BN_CLICKED) {
                        UpdateShortenControlsEnabled();
                        RefreshPreviewOnly();
                    }
                    return 0;

                case IDC_CHK_ONLY_CHANGED:
                    if (code == BN_CLICKED) PopulateListView();
                    return 0;

                case IDC_CHK_SUBFOLDERS:
                    if (code == BN_CLICKED) RescanSource();
                    return 0;

                case IDC_CMB_SEP:
                case IDC_CMB_CASE:
                case IDC_CMB_SHORTEN:
                    if (code == CBN_SELCHANGE) RefreshPreviewOnly();
                    return 0;

                case IDC_CMB_SCOPE:
                    if (code == CBN_SELCHANGE) RescanSource();
                    return 0;

                case IDC_EDIT_MAXLEN:
                    if (code == EN_CHANGE) RefreshPreviewOnly();
                    return 0;
            }
            break;
        }

        case WM_NOTIFY: {
            LPNMHDR nm = reinterpret_cast<LPNMHDR>(lParam);
            if (nm->idFrom == IDC_LIST_PREVIEW) {
                if (nm->code == NM_CUSTOMDRAW) {
                    return HandleListCustomDraw(reinterpret_cast<LPNMLVCUSTOMDRAW>(lParam));
                }
                if (nm->code == LVN_ITEMCHANGED && !g_app.populatingList) {
                    LPNMLISTVIEW lv = reinterpret_cast<LPNMLISTVIEW>(lParam);
                    // Detect checkbox state change (bits 12..15 of uNewState/uOldState)
                    UINT oldState = (lv->uOldState & LVIS_STATEIMAGEMASK);
                    UINT newState = (lv->uNewState & LVIS_STATEIMAGEMASK);
                    if (oldState != newState && newState != 0) {
                        size_t row = static_cast<size_t>(lv->iItem);
                        if (row < g_app.visibleIndices.size()) {
                            size_t idx = g_app.visibleIndices[row];
                            bool checked = (ListView_GetCheckState(g_app.listPreview, lv->iItem) != FALSE);
                            if (g_app.items[idx].selected != checked) {
                                g_app.items[idx].selected = checked;
                                // Recompute preview so collision suffixes update cleanly if an item is unchecked
                                RefreshPreviewOnly();
                            }
                        }
                    }
                }
            }
            break;
        }

        case WM_APP_UPDATE_CHECK_DONE: {
            OnUpdateCheckDone(wParam != 0, reinterpret_cast<updater::ReleaseInfo*>(lParam));
            return 0;
        }

        case WM_APP_UPDATE_DL_PROGRESS: {
            OnUpdateDownloadProgress(static_cast<DWORD>(wParam), static_cast<DWORD>(lParam));
            return 0;
        }

        case WM_APP_UPDATE_DL_DONE: {
            OnUpdateDownloadDone(reinterpret_cast<DownloadUpdateDonePayload*>(lParam));
            return 0;
        }

        case WM_DESTROY: {
            if (g_app.hFont) DeleteObject(g_app.hFont);
            if (g_app.hFontBold) DeleteObject(g_app.hFontBold);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // anonymous namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR lpCmdLine, int nCmdShow) {
    g_app.hInst = hInstance;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_UPDOWN_CLASS;
    InitCommonControlsEx(&icc);

    const wchar_t* kClassName = L"VNFileRenamerMainWindow";
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!wc.hIcon) wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kClassName;

    if (!RegisterClassExW(&wc)) {
        CoUninitialize();
        return 1;
    }

    // Determine initial DPI for crisp startup window size
    HDC hdc = GetDC(NULL);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    if (dpi <= 0) dpi = 96;
    ReleaseDC(NULL, hdc);
    g_app.dpi = dpi;

    int initW = MulDiv(960, dpi, 96);
    int initH = MulDiv(640, dpi, 96);

    HWND hwnd = CreateWindowExW(
        0,
        kClassName,
        L"VN File Renamer v" APP_VERSION_STR_W L" - Đổi tên File & Thư mục (Win7 / Server 2008 / Win11)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, initW, initH,
        NULL, NULL, hInstance, NULL);

    if (!hwnd) {
        CoUninitialize();
        return 1;
    }

    g_app.hwndMain = hwnd;

    // Center on screen
    RECT rc;
    GetWindowRect(hwnd, &rc);
    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int scrH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (scrW - (rc.right - rc.left)) / 2;
    int posY = (scrH - (rc.bottom - rc.top)) / 2;
    if (posX < 0) posX = 0;
    if (posY < 0) posY = 0;
    SetWindowPos(hwnd, NULL, posX, posY, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    bool justUpdated = false;
    std::wstring updatedVerStr;

    // Parse command-line arguments: handle "--updated <ver>" and optional folder/file arguments
    if (lpCmdLine && lpCmdLine[0] != L'\0') {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argv && argc > 1) {
            std::vector<std::wstring> args;
            for (int i = 1; i < argc; ++i) {
                std::wstring arg = argv[i];
                if (arg == L"--updated") {
                    justUpdated = true;
                    if (i + 1 < argc) {
                        updatedVerStr = argv[++i];
                    }
                    continue;
                }
                args.push_back(renamer::NormalizeDirPath(arg));
            }
            if (args.size() == 1) {
                DWORD attrs = GetFileAttributesW(renamer::ToLongPath(args[0]).c_str());
                if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                    g_app.currentRootDir = args[0];
                    SetWindowTextW(g_app.editFolder, args[0].c_str());
                    RescanSource();
                } else {
                    g_app.usingDroppedFiles = true;
                    g_app.droppedPaths = args;
                    SetWindowTextW(g_app.editFolder, args[0].c_str());
                    RescanSource();
                }
            } else if (args.size() > 1) {
                g_app.usingDroppedFiles = true;
                g_app.droppedPaths = args;
                SetWindowTextW(g_app.editFolder, L"[Nhiều mục từ dòng lệnh]");
                RescanSource();
            }
            LocalFree(argv);
        }
    }

    if (justUpdated) {
        std::wstring verDisp = updatedVerStr.empty() ? APP_VERSION_STR_W : updatedVerStr;
        SetStatusText(L"Đã tự động cập nhật thành công lên phiên bản v" + verDisp + L"!");
        // Clean up "<exe>.old" asynchronously in background without re-checking GitHub immediately
        StartUpdateCheck(false, true);
    } else {
        // Silent background check for updates on GitHub (~1.2s after window appears)
        StartUpdateCheck(false, false);
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        // Support pressing Enter inside the folder Edit box to scan immediately
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && GetFocus() == g_app.editFolder) {
            g_app.usingDroppedFiles = false;
            RescanSource();
            continue;
        }
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
