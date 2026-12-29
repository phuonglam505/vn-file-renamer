#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <windows.h>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "../src/renamer.h"
#include "../src/updater.h"

static int g_passed = 0;
static int g_failed = 0;

static void AssertEq(const std::wstring& actual, const std::wstring& expected, const char* testName) {
    if (actual == expected) {
        ++g_passed;
    } else {
        ++g_failed;
        wprintf(L"[FAIL] %S\n  Expected: [%ls]\n  Actual:   [%ls]\n", testName, expected.c_str(), actual.c_str());
    }
}

static void AssertTrue(bool cond, const char* testName) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        wprintf(L"[FAIL] %S (condition false)\n", testName);
    }
}

static void CreateEmptyFile(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}

static bool Exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static std::wstring GetActualNameOnDisk(const std::wstring& dir, const std::wstring& pattern) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\" + pattern).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring res = fd.cFileName;
    FindClose(h);
    return res;
}

static void RemoveTree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring full = dir + L"\\" + n;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                RemoveTree(full);
            } else {
                DeleteFileW(full.c_str());
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

int wmain() {
    using namespace renamer;

    // 1. Vietnamese NFC diacritics removal (full alphabet)
    AssertEq(
        RemoveVietnameseDiacritics(L"Báo cáo tài chính Đắk Lắk — Ước lượng Quý 4 (Năm 2026)"),
        L"Bao cao tai chinh Dak Lak — Uoc luong Quy 4 (Nam 2026)",
        "Vietnamese NFC full sentence");

    AssertEq(
        RemoveVietnameseDiacritics(L"àáảãạăằắẳẵặâầấẩẫậèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵđ"),
        L"aaaaaaaaaaaaaaaaaeeeeeeeeeeeiiiiiooooooooooooooooouuuuuuuuuuuyyyyyd",
        "Vietnamese NFC lowercase complete");

    AssertEq(
        RemoveVietnameseDiacritics(L"ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴĐ"),
        L"AAAAAAAAAAAAAAAAAEEEEEEEEEEEIIIIIOOOOOOOOOOOOOOOOOUUUUUUUUUUUYYYYYD",
        "Vietnamese NFC uppercase complete");

    // 2. Vietnamese NFD (decomposed combining marks, common from macOS)
    std::wstring nfd = L"Ba\u0301o ca\u0301o Ti\u00EA\u0301ng Vi\u00EA\u0323t \u0110a\u0323i ho\u0323c";
    AssertEq(RemoveVietnameseDiacritics(nfd), L"Bao cao Tieng Viet Dai hoc", "Vietnamese NFD decomposed");

    // 3. Special characters + separator modes
    {
        RenameOptions opts;
        opts.removeVietnamese = true;
        opts.removeSpecialChars = true;
        opts.separatorMode = SEP_UNDERSCORE;
        opts.caseMode = CASE_LOWER;
        opts.lowercaseExtension = true;

        AssertEq(TransformName(L"Báo cáo @2026!! (Bản #1) - Final.PDF", false, opts),
                 L"bao_cao_2026_ban_1_final.pdf", "Special chars underscore + lowercase");

        opts.separatorMode = SEP_HYPHEN;
        AssertEq(TransformName(L"Hợp đồng [Mới] & Phụ lục.DOCX", false, opts),
                 L"hop-dong-moi-phu-luc.docx", "Special chars hyphen");

        opts.separatorMode = SEP_KEEP_SPACE;
        opts.caseMode = CASE_TITLE;
        AssertEq(TransformName(L"hình ảnh du lịch đà nẵng (2026).JPG", false, opts),
                 L"Hinh Anh Du Lich Da Nang 2026.jpg", "Special chars space + Title Case");

        opts.separatorMode = SEP_NONE;
        opts.caseMode = CASE_UPPER;
        opts.lowercaseExtension = false;
        AssertEq(TransformName(L"mã hóa đơn #01.txt", false, opts),
                 L"MAHOADON01.TXT", "Special chars remove + UPPERCASE + upper ext");
    }

    // 4. Folder name with dots should NOT treat .2.3 as file extension
    {
        RenameOptions opts;
        opts.removeVietnamese = true;
        opts.removeSpecialChars = true;
        opts.separatorMode = SEP_UNDERSCORE;
        opts.caseMode = CASE_LOWER;

        AssertEq(TransformName(L"Phiên bản v1.2.3 (Chính thức)", true, opts),
                 L"phien_ban_v1_2_3_chinh_thuc", "Folder name with dots");
    }

    // 5. Sentence case & keeping Vietnamese accents
    {
        RenameOptions opts;
        opts.removeVietnamese = false;
        opts.removeSpecialChars = true;
        opts.separatorMode = SEP_KEEP_SPACE;
        opts.caseMode = CASE_SENTENCE;
        AssertEq(TransformName(L"BÁO CÁO TÀI CHÍNH!! (2026).xlsx", false, opts),
                 L"Báo cáo tài chính 2026.xlsx", "Keep Vietnamese + Sentence case");
    }

    // 6. Shortening modes
    {
        RenameOptions opts;
        opts.removeVietnamese = true;
        opts.removeSpecialChars = true;
        opts.separatorMode = SEP_UNDERSCORE;
        opts.caseMode = CASE_LOWER;
        opts.shortenName = true;
        opts.maxLength = 20;

        opts.shortenMode = SHORTEN_END_WORD;
        AssertEq(TransformName(L"Báo cáo tổng kết kinh doanh quý 4 năm 2026.pdf", false, opts),
                 L"bao_cao_tong_ket.pdf", "Shorten end word boundary");

        opts.shortenMode = SHORTEN_END_EXACT;
        AssertEq(TransformName(L"Báo cáo tổng kết kinh doanh quý 4 năm 2026.pdf", false, opts),
                 L"bao_cao_tong_ket_kin.pdf", "Shorten end exact");

        opts.shortenMode = SHORTEN_MIDDLE;
        std::wstring mid = TransformName(L"Báo cáo tổng kết kinh doanh quý 4 năm 2026.pdf", false, opts);
        AssertTrue(mid.size() <= 24 && mid.find(L"__") != std::wstring::npos && mid.rfind(L".pdf") == mid.size() - 4,
                   "Shorten middle keeps start, end, and extension");
    }

    // 7. Reserved Windows name guard & empty fallback
    {
        RenameOptions opts;
        opts.removeVietnamese = true;
        opts.removeSpecialChars = true;
        AssertEq(TransformName(L"CON.txt", false, opts), L"CON_file.txt", "Reserved Windows name CON");
        AssertEq(TransformName(L"!!!@@@###.txt", false, opts), L"unnamed.txt", "Empty sanitized fallback");
    }

    // 8. End-to-end filesystem test: collisions, case-only rename, recursive bottom-up rename, and Undo!
    {
        wchar_t tempPath[MAX_PATH] = { 0 };
        GetTempPathW(MAX_PATH, tempPath);
        std::wstring root = std::wstring(tempPath) + L"vn_renamer_test_suite";
        RemoveTree(root);
        CreateDirectoryW(root.c_str(), NULL);

        // Collision pair: both normalize to "bao_cao.txt"
        CreateEmptyFile(root + L"\\Báo cáo.txt");
        CreateEmptyFile(root + L"\\Bao cao!.txt");

        // Case-only change
        CreateEmptyFile(root + L"\\README.TXT");

        // Recursive subfolder + nested Vietnamese file
        std::wstring subDir = root + L"\\Thư mục #1 (Mới)";
        CreateDirectoryW(subDir.c_str(), NULL);
        CreateEmptyFile(subDir + L"\\Tài liệu mật @2026.docx");

        RenameOptions opts;
        opts.removeVietnamese = true;
        opts.removeSpecialChars = true;
        opts.separatorMode = SEP_UNDERSCORE;
        opts.caseMode = CASE_LOWER;
        opts.lowercaseExtension = true;
        opts.scope = SCOPE_BOTH;
        opts.includeSubfolders = true;

        std::vector<RenameItem> items;
        std::wstring err;
        AssertTrue(ScanDirectory(root, opts, items, err), "ScanDirectory succeeds");
        AssertTrue(items.size() == 5, "Scanned all 5 items recursively");

        BatchResult res = ExecuteRenames(items);
        AssertTrue(res.succeeded == 5 && res.failed == 0, "All 5 recursive/collision/case-only renames succeed");

        AssertTrue(Exists(root + L"\\bao_cao.txt"), "Collision first file exists");
        AssertTrue(Exists(root + L"\\bao_cao_1.txt"), "Collision second file resolved with _1");
        AssertEq(GetActualNameOnDisk(root, L"readme.txt"), L"readme.txt", "Case-only NTFS rename succeeded");
        AssertTrue(Exists(root + L"\\thu_muc_1_moi"), "Subfolder renamed");
        AssertTrue(Exists(root + L"\\thu_muc_1_moi\\tai_lieu_mat_2026.docx"), "Nested file inside renamed subfolder exists");

        // Undo everything!
        std::vector<std::wstring> undoErrors;
        BatchResult undoRes = ExecuteUndo(res.undoEntries, undoErrors);
        AssertTrue(undoRes.succeeded == 5 && undoRes.failed == 0 && undoErrors.empty(), "Undo restored all 5 items cleanly");

        AssertTrue(Exists(root + L"\\Báo cáo.txt"), "Undo restored Báo cáo.txt");
        AssertTrue(Exists(root + L"\\Bao cao!.txt"), "Undo restored Bao cao!.txt");
        AssertEq(GetActualNameOnDisk(root, L"README.TXT"), L"README.TXT", "Undo restored README.TXT case");
        AssertTrue(Exists(root + L"\\Thư mục #1 (Mới)\\Tài liệu mật @2026.docx"), "Undo restored nested folder and file");

        RemoveTree(root);
    }

    // 9. Auto-updater unit & live GitHub verification tests
    {
        using namespace updater;

        AssertEq(NormalizeVersionString(L"v1.1.0"), L"1.1.0", "NormalizeVersionString v1.1.0");
        AssertEq(NormalizeVersionString(L"  V2.10.3 \r\n"), L"2.10.3", "NormalizeVersionString V2.10.3");

        AssertTrue(CompareVersions(L"1.0.0", L"1.1.0") < 0, "CompareVersions 1.0.0 < 1.1.0");
        AssertTrue(CompareVersions(L"v1.10.0", L"v1.2.9") > 0, "CompareVersions 1.10.0 > 1.2.9");
        AssertTrue(CompareVersions(L"v1.1.0", L"1.1.0.0") == 0, "CompareVersions v1.1.0 == 1.1.0.0");

        std::string sampleJson =
            "{"
            "\"html_url\":\"https://github.com/phuonglam505/vn-file-renamer/releases/tag/v1.2.0\","
            "\"author\":{\"login\":\"phuonglam505\",\"html_url\":\"https://github.com/phuonglam505\"},"
            "\"tag_name\":\"v1.2.0\","
            "\"name\":\"VN File Renamer v1.2.0\","
            "\"assets\":["
            "{\"name\":\"RenameFile.exe\",\"browser_download_url\":\"https://github.com/phuonglam505/vn-file-renamer/releases/download/v1.2.0/RenameFile.exe\"},"
            "{\"name\":\"RenameFile_x64.exe\",\"browser_download_url\":\"https://github.com/phuonglam505/vn-file-renamer/releases/download/v1.2.0/RenameFile_x64.exe\"}"
            "],"
            "\"body\":\"## B\\u1ea3n c\\u1eadp nh\\u1eadt m\\u1edbi\\n- T\\u1ef1 \\u0111\\u1ed9ng c\\u1eadp nh\\u1eadt\""
            "}";

        ReleaseInfo r32, r64;
        AssertTrue(ParseGitHubReleaseJson(sampleJson, false, r32), "ParseGitHubReleaseJson x86");
        AssertEq(r32.latestVersion, L"1.2.0", "Parsed latestVersion 1.2.0");
        AssertEq(r32.releaseTitle, L"VN File Renamer v1.2.0", "Parsed top-level releaseTitle");
        AssertEq(r32.htmlUrl, L"https://github.com/phuonglam505/vn-file-renamer/releases/tag/v1.2.0", "Parsed top-level htmlUrl");
        AssertEq(r32.downloadUrl, L"https://github.com/phuonglam505/vn-file-renamer/releases/download/v1.2.0/RenameFile.exe", "Picked x86 EXE URL");
        AssertTrue(r32.releaseNotes.find(L"Tự động cập nhật") != std::wstring::npos, "Parsed Unicode escaped body after assets");

        AssertTrue(ParseGitHubReleaseJson(sampleJson, true, r64), "ParseGitHubReleaseJson x64");
        AssertEq(r64.downloadUrl, L"https://github.com/phuonglam505/vn-file-renamer/releases/download/v1.2.0/RenameFile_x64.exe", "Picked x64 EXE URL");

        // PE validator check: reject fake/small file, accept real compiled bin\RenameFile.exe
        wchar_t tempPath[MAX_PATH] = { 0 };
        GetTempPathW(MAX_PATH, tempPath);
        std::wstring fakeExe = std::wstring(tempPath) + L"fake_not_pe.exe";
        CreateEmptyFile(fakeExe);
        AssertTrue(!IsValidPeExecutableFile(fakeExe), "Rejects invalid/empty fake .exe");
        DeleteFileW(fakeExe.c_str());

        AssertTrue(IsValidPeExecutableFile(L"bin\\RenameFile.exe"), "Accepts real compiled bin\\RenameFile.exe");
        AssertTrue(IsValidPeExecutableFile(L"bin\\RenameFile_x64.exe"), "Accepts real compiled bin\\RenameFile_x64.exe");

        // Live GitHub end-to-end check against phuonglam505/vn-file-renamer
        ReleaseInfo liveOlder = CheckForUpdates(L"0.9.0", false);
        AssertTrue(liveOlder.checkSucceeded, "Live GitHub checkSucceeded for simulated v0.9.0");
        AssertTrue(liveOlder.hasUpdate, "Live GitHub detects newer version than v0.9.0");
        AssertTrue(liveOlder.downloadUrl.find(L"RenameFile.exe") != std::wstring::npos, "Live GitHub resolved RenameFile.exe download URL");
    }

    wprintf(L"\nTests completed: %d passed, %d failed.\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
