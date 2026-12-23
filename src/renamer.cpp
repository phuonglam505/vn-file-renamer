#include "renamer.h"

#include <algorithm>
#include <cwctype>
#include <map>
#include <set>
#include <sstream>

namespace renamer {

namespace {

// Maps a single BMP Unicode character to its unaccented ASCII/Latin equivalent.
// Returns 0 if the character is a combining diacritical mark to be stripped.
// Returns ch unchanged if no mapping applies.
wchar_t MapSingleDiacritic(wchar_t ch) {
    // Strip Unicode Combining Diacritical Marks (NFD accents: grave, acute, tilde, hook above, dot below, circumflex, breve, horn, etc.)
    if ((ch >= 0x0300 && ch <= 0x036F) ||
        (ch >= 0x1AB0 && ch <= 0x1AFF) ||
        (ch >= 0x1DC0 && ch <= 0x1DFF) ||
        (ch >= 0xFE20 && ch <= 0xFE2F)) {
        return 0;
    }

    switch (ch) {
        // Lowercase a
        case 0x00E0: case 0x00E1: case 0x00E2: case 0x00E3: case 0x00E4: case 0x00E5:
        case 0x0103: // ă
        case 0x1EA1: case 0x1EA3: case 0x1EA5: case 0x1EA7: case 0x1EA9: case 0x1EAB: case 0x1EAD:
        case 0x1EAF: case 0x1EB1: case 0x1EB3: case 0x1EB5: case 0x1EB7:
            return L'a';

        // Uppercase A
        case 0x00C0: case 0x00C1: case 0x00C2: case 0x00C3: case 0x00C4: case 0x00C5:
        case 0x0102: // Ă
        case 0x1EA0: case 0x1EA2: case 0x1EA4: case 0x1EA6: case 0x1EA8: case 0x1EAA: case 0x1EAC:
        case 0x1EAE: case 0x1EB0: case 0x1EB2: case 0x1EB4: case 0x1EB6:
            return L'A';

        // Lowercase d
        case 0x0111: // đ
            return L'd';

        // Uppercase D
        case 0x0110: // Đ
            return L'D';

        // Lowercase e
        case 0x00E8: case 0x00E9: case 0x00EA: case 0x00EB:
        case 0x1EB9: case 0x1EBB: case 0x1EBD: case 0x1EBF: case 0x1EC1: case 0x1EC3: case 0x1EC5: case 0x1EC7:
            return L'e';

        // Uppercase E
        case 0x00C8: case 0x00C9: case 0x00CA: case 0x00CB:
        case 0x1EB8: case 0x1EBA: case 0x1EBC: case 0x1EBE: case 0x1EC0: case 0x1EC2: case 0x1EC4: case 0x1EC6:
            return L'E';

        // Lowercase i
        case 0x00EC: case 0x00ED: case 0x00EE: case 0x00EF:
        case 0x0129: // ĩ
        case 0x1EC9: case 0x1ECB:
            return L'i';

        // Uppercase I
        case 0x00CC: case 0x00CD: case 0x00CE: case 0x00CF:
        case 0x0128: // Ĩ
        case 0x1EC8: case 0x1ECA:
            return L'I';

        // Lowercase o
        case 0x00F2: case 0x00F3: case 0x00F4: case 0x00F5: case 0x00F6: case 0x00F8:
        case 0x01A1: // ơ
        case 0x1ECD: case 0x1ECF: case 0x1ED1: case 0x1ED3: case 0x1ED5: case 0x1ED7: case 0x1ED9:
        case 0x1EDB: case 0x1EDD: case 0x1EDF: case 0x1EE1: case 0x1EE3:
            return L'o';

        // Uppercase O
        case 0x00D2: case 0x00D3: case 0x00D4: case 0x00D5: case 0x00D6: case 0x00D8:
        case 0x01A0: // Ơ
        case 0x1ECC: case 0x1ECE: case 0x1ED0: case 0x1ED2: case 0x1ED4: case 0x1ED6: case 0x1ED8:
        case 0x1EDA: case 0x1EDC: case 0x1EDE: case 0x1EE0: case 0x1EE2:
            return L'O';

        // Lowercase u
        case 0x00F9: case 0x00FA: case 0x00FB: case 0x00FC:
        case 0x0169: // ũ
        case 0x01B0: // ư
        case 0x1EE5: case 0x1EE7: case 0x1EE9: case 0x1EEB: case 0x1EED: case 0x1EEF: case 0x1EF1:
            return L'u';

        // Uppercase U
        case 0x00D9: case 0x00DA: case 0x00DB: case 0x00DC:
        case 0x0168: // Ũ
        case 0x01AF: // Ư
        case 0x1EE4: case 0x1EE6: case 0x1EE8: case 0x1EEA: case 0x1EEC: case 0x1EEE: case 0x1EF0:
            return L'U';

        // Lowercase y
        case 0x00FD: case 0x00FF:
        case 0x1EF3: case 0x1EF5: case 0x1EF7: case 0x1EF9:
            return L'y';

        // Uppercase Y
        case 0x00DD: case 0x0178:
        case 0x1EF2: case 0x1EF4: case 0x1EF6: case 0x1EF8:
            return L'Y';

        // Other common Latin diacritics
        case 0x00E7: return L'c'; // ç
        case 0x00C7: return L'C'; // Ç
        case 0x00F1: return L'n'; // ñ
        case 0x00D1: return L'N'; // Ñ

        default:
            return ch;
    }
}

bool IsAsciiAlphaNum(wchar_t ch) {
    return (ch >= L'0' && ch <= L'9') ||
           (ch >= L'A' && ch <= L'Z') ||
           (ch >= L'a' && ch <= L'z');
}

bool IsUnicodeLetterOrDigit(wchar_t ch) {
    if (IsAsciiAlphaNum(ch)) return true;
    WORD type = 0;
    if (GetStringTypeW(CT_CTYPE1, &ch, 1, &type)) {
        if ((type & (C1_ALPHA | C1_DIGIT)) != 0) return true;
    }
    // Combining marks attached to letters when removeVietnamese is OFF
    if (ch >= 0x0300 && ch <= 0x036F) return true;
    return false;
}

bool IsCombiningMark(wchar_t ch) {
    return (ch >= 0x0300 && ch <= 0x036F) ||
           (ch >= 0x1AB0 && ch <= 0x1AFF) ||
           (ch >= 0x1DC0 && ch <= 0x1DFF) ||
           (ch >= 0xFE20 && ch <= 0xFE2F);
}

wchar_t GetSeparatorChar(SeparatorMode mode) {
    switch (mode) {
        case SEP_KEEP_SPACE: return L' ';
        case SEP_UNDERSCORE: return L'_';
        case SEP_HYPHEN:     return L'-';
        case SEP_NONE:       return 0;
        default:             return L'_';
    }
}

bool IsWordDelimiter(wchar_t ch) {
    return ch == L' ' || ch == L'_' || ch == L'-' || ch == L'.' ||
           ch == L',' || ch == L';' || ch == L'/' || ch == L'\\' ||
           ch == L'(' || ch == L')' || ch == L'[' || ch == L']' ||
           ch == L'{' || ch == L'}' || ch == L'+' || ch == L'&';
}

// Locale-aware Unicode lowercase/uppercase via Win32 CharLowerBuffW / CharUpperBuffW
// Works identically on Server 2008, Win7, and Win11 without needing CRT locale setup.
std::wstring ToLowerUnicode(const std::wstring& s) {
    if (s.empty()) return s;
    std::wstring res = s;
    CharLowerBuffW(&res[0], static_cast<DWORD>(res.size()));
    return res;
}

std::wstring ToUpperUnicode(const std::wstring& s) {
    if (s.empty()) return s;
    std::wstring res = s;
    CharUpperBuffW(&res[0], static_cast<DWORD>(res.size()));
    return res;
}

wchar_t ToUpperChar(wchar_t ch) {
    wchar_t buf[2] = { ch, 0 };
    CharUpperBuffW(buf, 1);
    return buf[0];
}

std::wstring ApplyCase(const std::wstring& s, CaseMode mode) {
    if (s.empty() || mode == CASE_KEEP) return s;

    if (mode == CASE_LOWER) {
        return ToLowerUnicode(s);
    }
    if (mode == CASE_UPPER) {
        return ToUpperUnicode(s);
    }

    std::wstring lower = ToLowerUnicode(s);
    if (mode == CASE_TITLE) {
        bool newWord = true;
        for (size_t i = 0; i < lower.size(); ++i) {
            wchar_t ch = lower[i];
            if (IsCombiningMark(ch)) continue;
            if (IsUnicodeLetterOrDigit(ch)) {
                if (newWord) {
                    lower[i] = ToUpperChar(ch);
                    newWord = false;
                }
            } else {
                newWord = true;
            }
        }
        return lower;
    }

    if (mode == CASE_SENTENCE) {
        for (size_t i = 0; i < lower.size(); ++i) {
            wchar_t ch = lower[i];
            if (IsCombiningMark(ch)) continue;
            if (IsUnicodeLetterOrDigit(ch)) {
                lower[i] = ToUpperChar(ch);
                break;
            }
        }
        return lower;
    }

    return s;
}

bool IsInvalidWindowsChar(wchar_t ch) {
    if (ch < 32) return true;
    switch (ch) {
        case L'<': case L'>': case L':': case L'"':
        case L'/': case L'\\': case L'|': case L'?': case L'*':
            return true;
        default:
            return false;
    }
}

std::wstring TrimEdges(const std::wstring& s, wchar_t extraSep) {
    size_t start = 0;
    while (start < s.size() && (s[start] == L' ' || s[start] == L'\t' || s[start] == L'.' || (extraSep != 0 && s[start] == extraSep))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == L' ' || s[end - 1] == L'\t' || s[end - 1] == L'.' || (extraSep != 0 && s[end - 1] == extraSep))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::wstring SanitizeCharacters(const std::wstring& input, bool removeSpecialChars, SeparatorMode sepMode, bool removeVietnamese) {
    wchar_t sep = GetSeparatorChar(sepMode);
    std::wstring out;
    out.reserve(input.size());

    if (removeSpecialChars) {
        bool lastWasSep = false;
        for (size_t i = 0; i < input.size(); ++i) {
            wchar_t ch = input[i];
            bool keep = removeVietnamese ? IsAsciiAlphaNum(ch) : IsUnicodeLetterOrDigit(ch);
            if (keep) {
                out.push_back(ch);
                lastWasSep = false;
            } else {
                // Treat spaces, punctuation, symbols as separators
                if (sep != 0 && !lastWasSep && !out.empty()) {
                    out.push_back(sep);
                    lastWasSep = true;
                }
            }
        }
        // Trim trailing separator
        while (!out.empty() && sep != 0 && out[out.size() - 1] == sep) {
            out.erase(out.size() - 1);
        }
    } else {
        // Only normalize spaces/separators if user chose a specific replacement, and strip illegal Windows filename chars
        bool lastWasSep = false;
        for (size_t i = 0; i < input.size(); ++i) {
            wchar_t ch = input[i];
            if (IsInvalidWindowsChar(ch)) {
                if (sep != 0 && !lastWasSep && !out.empty()) {
                    out.push_back(sep);
                    lastWasSep = true;
                }
            } else if (ch == L' ' || ch == L'\t') {
                if (sep != 0 && !lastWasSep && !out.empty()) {
                    out.push_back(sep);
                    lastWasSep = true;
                }
            } else {
                out.push_back(ch);
                lastWasSep = (sep != 0 && ch == sep);
            }
        }
        out = TrimEdges(out, sep == L' ' ? 0 : 0);
        // Always strip trailing spaces and dots (illegal in Win32 filenames)
        while (!out.empty() && (out[out.size() - 1] == L' ' || out[out.size() - 1] == L'.')) {
            out.erase(out.size() - 1);
        }
        while (!out.empty() && out[0] == L' ') {
            out.erase(0, 1);
        }
    }

    return out;
}

// Count logical characters (excluding combining marks so we never split a base char from its accent)
size_t AdvanceLogicalChars(const std::wstring& s, size_t maxLogical) {
    size_t count = 0;
    size_t i = 0;
    while (i < s.size()) {
        if (!IsCombiningMark(s[i])) {
            if (count == maxLogical) break;
            ++count;
        }
        ++i;
    }
    return i;
}

size_t CountLogicalChars(const std::wstring& s) {
    size_t count = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!IsCombiningMark(s[i])) ++count;
    }
    return count;
}

std::wstring ApplyShortening(const std::wstring& base, int maxLength, ShortenMode mode, SeparatorMode sepMode) {
    if (maxLength < 1) maxLength = 1;
    size_t logicalLen = CountLogicalChars(base);
    if (logicalLen <= static_cast<size_t>(maxLength)) {
        return base;
    }

    wchar_t sep = GetSeparatorChar(sepMode);

    if (mode == SHORTEN_END_EXACT) {
        size_t cut = AdvanceLogicalChars(base, static_cast<size_t>(maxLength));
        std::wstring res = base.substr(0, cut);
        while (!res.empty() && (res[res.size() - 1] == L' ' || res[res.size() - 1] == L'.' || (sep != 0 && res[res.size() - 1] == sep))) {
            res.erase(res.size() - 1);
        }
        return res.empty() ? base.substr(0, cut) : res;
    }

    if (mode == SHORTEN_END_WORD) {
        size_t cut = AdvanceLogicalChars(base, static_cast<size_t>(maxLength));
        std::wstring sub = base.substr(0, cut);
        // If the next character in base is NOT a delimiter, backtrack to the last delimiter (if at least half the length remains)
        if (cut < base.size() && !IsWordDelimiter(base[cut])) {
            size_t lastDelim = std::wstring::npos;
            for (size_t i = sub.size(); i > 0; --i) {
                if (IsWordDelimiter(sub[i - 1])) {
                    lastDelim = i - 1;
                    break;
                }
            }
            if (lastDelim != std::wstring::npos && lastDelim >= sub.size() / 2) {
                sub = sub.substr(0, lastDelim);
            }
        }
        while (!sub.empty() && (sub[sub.size() - 1] == L' ' || sub[sub.size() - 1] == L'.' || (sep != 0 && sub[sub.size() - 1] == sep))) {
            sub.erase(sub.size() - 1);
        }
        return sub.empty() ? base.substr(0, cut) : sub;
    }

    // SHORTEN_MIDDLE: keep prefix + bridge + suffix
    if (maxLength <= 4) {
        size_t cut = AdvanceLogicalChars(base, static_cast<size_t>(maxLength));
        return base.substr(0, cut);
    }

    std::wstring bridge = (sep == L'-') ? L"--" : (sep == L' ' ? L" - " : L"__");
    if (sepMode == SEP_NONE) bridge = L"_";
    if (static_cast<size_t>(maxLength) <= bridge.size() + 2) {
        size_t cut = AdvanceLogicalChars(base, static_cast<size_t>(maxLength));
        return base.substr(0, cut);
    }

    size_t avail = static_cast<size_t>(maxLength) - bridge.size();
    size_t headCount = (avail + 1) / 2;
    size_t tailCount = avail - headCount;

    size_t headCut = AdvanceLogicalChars(base, headCount);
    size_t tailStartLogical = logicalLen - tailCount;
    size_t tailStart = AdvanceLogicalChars(base, tailStartLogical);

    std::wstring head = base.substr(0, headCut);
    std::wstring tail = base.substr(tailStart);

    while (!head.empty() && (head[head.size() - 1] == L' ' || head[head.size() - 1] == L'_' || head[head.size() - 1] == L'-')) {
        head.erase(head.size() - 1);
    }
    while (!tail.empty() && (tail[0] == L' ' || tail[0] == L'_' || tail[0] == L'-')) {
        tail.erase(0, 1);
    }

    return head + bridge + tail;
}

bool IsWindowsReservedName(const std::wstring& baseName) {
    std::wstring up = ToUpperUnicode(baseName);
    if (up == L"CON" || up == L"PRN" || up == L"AUX" || up == L"NUL") return true;
    if (up.size() == 4) {
        if ((up.compare(0, 3, L"COM") == 0 || up.compare(0, 3, L"LPT") == 0) &&
            up[3] >= L'1' && up[3] <= L'9') {
            return true;
        }
    }
    return false;
}

void SplitFileName(const std::wstring& name, bool isDirectory, std::wstring& outBase, std::wstring& outExt) {
    if (isDirectory) {
        outBase = name;
        outExt.clear();
        return;
    }
    size_t dot = name.rfind(L'.');
    // Dotfiles like ".gitignore" have dot at 0 -> treat whole name as base
    if (dot == std::wstring::npos || dot == 0 || dot == name.size() - 1) {
        outBase = name;
        outExt.clear();
    } else {
        outBase = name.substr(0, dot);
        outExt = name.substr(dot); // includes '.'
    }
}

std::wstring FormatWin32Error(DWORD err) {
    wchar_t* msgBuf = NULL;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&msgBuf), 0, NULL);
    std::wstring res;
    if (len > 0 && msgBuf) {
        res.assign(msgBuf, len);
        LocalFree(msgBuf);
        while (!res.empty() && (res[res.size() - 1] == L'\r' || res[res.size() - 1] == L'\n' || res[res.size() - 1] == L' ')) {
            res.erase(res.size() - 1);
        }
    } else {
        std::wostringstream oss;
        oss << L"Error " << err;
        res = oss.str();
    }
    return res;
}

bool PathExistsWin32(const std::wstring& fullPath) {
    DWORD attrs = GetFileAttributesW(ToLongPath(fullPath).c_str());
    return attrs != INVALID_FILE_ATTRIBUTES;
}

// Perform a safe rename, using a two-step temp rename when only casing differs
bool SafeMoveFile(const std::wstring& parentDir, const std::wstring& oldName, const std::wstring& newName, std::wstring& outError) {
    std::wstring srcFull = JoinPath(parentDir, oldName);
    std::wstring dstFull = JoinPath(parentDir, newName);

    if (srcFull == dstFull) {
        return true;
    }

    bool caseOnlyChange = (ToLowerUnicode(oldName) == ToLowerUnicode(newName));
    if (caseOnlyChange) {
        // Two-step rename avoids issues on SMB / FAT32 / older Windows Server shares
        std::wstring tempName;
        for (int attempt = 0; attempt < 100; ++attempt) {
            std::wostringstream oss;
            oss << oldName << L".__rntmp_" << GetTickCount() << L"_" << attempt;
            tempName = oss.str();
            if (!PathExistsWin32(JoinPath(parentDir, tempName))) {
                break;
            }
        }
        std::wstring tmpFull = JoinPath(parentDir, tempName);
        if (!MoveFileExW(ToLongPath(srcFull).c_str(), ToLongPath(tmpFull).c_str(), 0)) {
            outError = FormatWin32Error(GetLastError());
            return false;
        }
        if (!MoveFileExW(ToLongPath(tmpFull).c_str(), ToLongPath(dstFull).c_str(), 0)) {
            DWORD err = GetLastError();
            // Roll back temp rename
            MoveFileExW(ToLongPath(tmpFull).c_str(), ToLongPath(srcFull).c_str(), 0);
            outError = FormatWin32Error(err);
            return false;
        }
        return true;
    }

    if (!MoveFileExW(ToLongPath(srcFull).c_str(), ToLongPath(dstFull).c_str(), 0)) {
        outError = FormatWin32Error(GetLastError());
        return false;
    }
    return true;
}

void ScanRecursiveHelper(
    const std::wstring& currentDir,
    const std::wstring& relativeDir,
    int depth,
    const RenameOptions& opts,
    std::vector<RenameItem>& outItems)
{
    std::wstring searchPattern = JoinPath(currentDir, L"*");
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(ToLongPath(searchPattern).c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }

    std::vector<std::wstring> subDirs;

    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;

        bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        // Skip reparse points / symlinks / junctions to prevent infinite recursion
        bool isReparse = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;

        bool includeItem = false;
        if (opts.scope == SCOPE_BOTH) includeItem = true;
        else if (opts.scope == SCOPE_FILES_ONLY && !isDir) includeItem = true;
        else if (opts.scope == SCOPE_FOLDERS_ONLY && isDir) includeItem = true;

        if (includeItem) {
            RenameItem item;
            item.parentDir = currentDir;
            item.relativeDir = relativeDir;
            item.oldName = name;
            item.isDirectory = isDir;
            item.depth = depth;
            item.selected = true;
            item.status = STATUS_UNCHANGED;
            outItems.push_back(item);
        }

        if (isDir && opts.includeSubfolders && !isReparse) {
            subDirs.push_back(name);
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);

    for (size_t i = 0; i < subDirs.size(); ++i) {
        std::wstring nextDir = JoinPath(currentDir, subDirs[i]);
        std::wstring nextRel = relativeDir.empty() ? subDirs[i] : (relativeDir + L"\\" + subDirs[i]);
        ScanRecursiveHelper(nextDir, nextRel, depth + 1, opts, outItems);
    }
}

bool ItemSortPredicate(const RenameItem& a, const RenameItem& b) {
    // Group visually by relativeDir, then folders before files, then name
    int cmpDir = _wcsicmp(a.relativeDir.c_str(), b.relativeDir.c_str());
    if (cmpDir != 0) return cmpDir < 0;
    if (a.isDirectory != b.isDirectory) return a.isDirectory;
    return _wcsicmp(a.oldName.c_str(), b.oldName.c_str()) < 0;
}

} // anonymous namespace

std::wstring RemoveVietnameseDiacritics(const std::wstring& input) {
    std::wstring out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        wchar_t mapped = MapSingleDiacritic(input[i]);
        if (mapped != 0) {
            out.push_back(mapped);
        }
    }
    return out;
}

std::wstring TransformName(const std::wstring& originalName, bool isDirectory, const RenameOptions& opts) {
    std::wstring base;
    std::wstring ext;
    SplitFileName(originalName, isDirectory, base, ext);

    // 1. Remove Vietnamese diacritics
    if (opts.removeVietnamese) {
        base = RemoveVietnameseDiacritics(base);
        if (!ext.empty()) {
            ext = RemoveVietnameseDiacritics(ext);
        }
    }

    // 2. Remove special characters / normalize separators
    base = SanitizeCharacters(base, opts.removeSpecialChars, opts.separatorMode, opts.removeVietnamese);

    // 3. Apply case mode
    base = ApplyCase(base, opts.caseMode);
    if (!ext.empty()) {
        if (opts.lowercaseExtension) {
            ext = ToLowerUnicode(ext);
        } else if (opts.caseMode == CASE_UPPER) {
            ext = ToUpperUnicode(ext);
        } else if (opts.caseMode == CASE_LOWER) {
            ext = ToLowerUnicode(ext);
        }
    }

    // 4. Shorten name (applied to base name so extension is preserved)
    if (opts.shortenName && opts.maxLength > 0) {
        base = ApplyShortening(base, opts.maxLength, opts.shortenMode, opts.separatorMode);
    }

    // 5. Ensure non-empty & safe Windows filename
    while (!base.empty() && (base[base.size() - 1] == L' ' || base[base.size() - 1] == L'.')) {
        base.erase(base.size() - 1);
    }
    if (base.empty()) {
        base = L"unnamed";
    }
    if (IsWindowsReservedName(base)) {
        base += L"_file";
    }

    return base + ext;
}

std::wstring NormalizeDirPath(const std::wstring& path) {
    std::wstring p = path;
    while (!p.empty() && (p[p.size() - 1] == L' ' || p[p.size() - 1] == L'"')) {
        p.erase(p.size() - 1);
    }
    while (!p.empty() && (p[0] == L' ' || p[0] == L'"')) {
        p.erase(0, 1);
    }
    for (size_t i = 0; i < p.size(); ++i) {
        if (p[i] == L'/') p[i] = L'\\';
    }
    // Trim trailing backslash unless it is drive root like "C:\"
    while (p.size() > 3 && p[p.size() - 1] == L'\\') {
        p.erase(p.size() - 1);
    }
    if (p.size() == 2 && p[1] == L':') {
        p.push_back(L'\\');
    }
    return p;
}

std::wstring JoinPath(const std::wstring& dir, const std::wstring& name) {
    if (dir.empty()) return name;
    if (dir[dir.size() - 1] == L'\\') return dir + name;
    return dir + L"\\" + name;
}

std::wstring ToLongPath(const std::wstring& path) {
    if (path.empty()) return path;
    if (path.compare(0, 4, L"\\\\?\\") == 0) return path;
    if (path.compare(0, 2, L"\\\\") == 0) {
        // UNC path \\server\share -> \\?\UNC\server\share
        return L"\\\\?\\UNC\\" + path.substr(2);
    }
    if (path.size() >= 2 && path[1] == L':') {
        return L"\\\\?\\" + path;
    }
    return path;
}

bool ScanDirectory(const std::wstring& rootDir, const RenameOptions& opts, std::vector<RenameItem>& outItems, std::wstring& outError) {
    outItems.clear();
    outError.clear();

    std::wstring normRoot = NormalizeDirPath(rootDir);
    if (normRoot.empty()) {
        outError = L"Vui lòng chọn thư mục.";
        return false;
    }

    DWORD attrs = GetFileAttributesW(ToLongPath(normRoot).c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        outError = L"Thư mục không tồn tại hoặc không truy cập được.";
        return false;
    }

    ScanRecursiveHelper(normRoot, L"", 0, opts, outItems);
    std::sort(outItems.begin(), outItems.end(), ItemSortPredicate);
    RecomputePreview(outItems, opts);
    return true;
}

bool ScanDroppedPaths(const std::vector<std::wstring>& droppedPaths, const RenameOptions& opts, std::vector<RenameItem>& outItems, std::wstring& outError) {
    outItems.clear();
    outError.clear();

    if (droppedPaths.empty()) {
        outError = L"Không có file hoặc thư mục nào được chọn.";
        return false;
    }

    // If a single directory was dropped, scan its contents directly (most intuitive workflow)
    if (droppedPaths.size() == 1) {
        std::wstring p = NormalizeDirPath(droppedPaths[0]);
        DWORD attrs = GetFileAttributesW(ToLongPath(p).c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return ScanDirectory(p, opts, outItems, outError);
        }
    }

    // Multiple files/folders or single file dropped: add them directly to the list
    for (size_t i = 0; i < droppedPaths.size(); ++i) {
        std::wstring p = NormalizeDirPath(droppedPaths[i]);
        DWORD attrs = GetFileAttributesW(ToLongPath(p).c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) continue;
        bool isDir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;

        size_t pos = p.rfind(L'\\');
        if (pos == std::wstring::npos) continue;

        RenameItem item;
        item.parentDir = (pos == 2 && p[1] == L':') ? p.substr(0, 3) : p.substr(0, pos);
        item.relativeDir = L"";
        item.oldName = p.substr(pos + 1);
        item.isDirectory = isDir;
        item.depth = 0;
        item.selected = true;
        item.status = STATUS_UNCHANGED;
        outItems.push_back(item);
    }

    std::sort(outItems.begin(), outItems.end(), ItemSortPredicate);
    RecomputePreview(outItems, opts);
    return true;
}

void RecomputePreview(std::vector<RenameItem>& items, const RenameOptions& opts) {
    // Group indices by parent directory (case-insensitive key) to detect collisions accurately
    std::map<std::wstring, std::vector<size_t> > dirGroups;
    for (size_t i = 0; i < items.size(); ++i) {
        dirGroups[ToLowerUnicode(items[i].parentDir)].push_back(i);
    }

    for (std::map<std::wstring, std::vector<size_t> >::iterator it = dirGroups.begin(); it != dirGroups.end(); ++it) {
        const std::vector<size_t>& group = it->second;
        if (group.empty()) continue;

        const std::wstring& parentDir = items[group[0]].parentDir;

        // Gather existing entries in parentDir that are NOT being renamed in this batch
        std::set<std::wstring> batchOldLower;
        for (size_t k = 0; k < group.size(); ++k) {
            batchOldLower.insert(ToLowerUnicode(items[group[k]].oldName));
        }

        std::set<std::wstring> occupiedLower;
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(ToLongPath(JoinPath(parentDir, L"*")).c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName;
                if (n == L"." || n == L"..") continue;
                std::wstring nLow = ToLowerUnicode(n);
                // If an existing file on disk is NOT part of the items we are transforming, its name is occupied
                if (batchOldLower.find(nLow) == batchOldLower.end()) {
                    occupiedLower.insert(nLow);
                }
            } while (FindNextFileW(hFind, &fd));
            FindClose(hFind);
        }

        // First pass: mark items that won't change or are deselected as occupying their original name
        std::vector<std::wstring> rawTargets(group.size());
        for (size_t k = 0; k < group.size(); ++k) {
            RenameItem& item = items[group[k]];
            rawTargets[k] = TransformName(item.oldName, item.isDirectory, opts);
            if (!item.selected || rawTargets[k] == item.oldName) {
                occupiedLower.insert(ToLowerUnicode(item.oldName));
            }
        }

        // Second pass: assign final names and resolve any collisions with _1, _2, ...
        for (size_t k = 0; k < group.size(); ++k) {
            RenameItem& item = items[group[k]];
            const std::wstring& candidate = rawTargets[k];

            if (candidate == item.oldName) {
                item.newName = item.oldName;
                item.status = STATUS_UNCHANGED;
                item.statusText = L"Không đổi";
                continue;
            }

            if (!item.selected) {
                item.newName = candidate;
                item.status = STATUS_READY;
                item.statusText = L"Bỏ qua (không chọn)";
                continue;
            }

            std::wstring candLow = ToLowerUnicode(candidate);
            std::wstring oldLow = ToLowerUnicode(item.oldName);

            // Case-only rename to self is never a collision with itself
            bool isSelfCaseChange = (candLow == oldLow);

            if (!isSelfCaseChange && occupiedLower.find(candLow) != occupiedLower.end()) {
                std::wstring base, ext;
                SplitFileName(candidate, item.isDirectory, base, ext);

                std::wstring uniqueName;
                for (int suffix = 1; suffix < 100000; ++suffix) {
                    std::wostringstream oss;
                    oss << base << L"_" << suffix << ext;
                    std::wstring tryName = oss.str();
                    std::wstring tryLow = ToLowerUnicode(tryName);
                    if (occupiedLower.find(tryLow) == occupiedLower.end()) {
                        uniqueName = tryName;
                        occupiedLower.insert(tryLow);
                        break;
                    }
                }
                item.newName = uniqueName;
                item.status = STATUS_COLLISION_RESOLVED;
                item.statusText = L"Trùng tên -> thêm số";
            } else {
                item.newName = candidate;
                occupiedLower.insert(candLow);
                item.status = STATUS_READY;
                item.statusText = L"Sẵn sàng";
            }
        }
    }
}

BatchResult ExecuteRenames(std::vector<RenameItem>& items) {
    BatchResult result;

    // Build execution order: DEEPEST paths first (bottom-up), files before folders at same depth!
    // This ensures renaming a parent folder never invalidates child paths.
    std::vector<size_t> order;
    order.reserve(items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        order.push_back(i);
    }

    struct DepthDesc {
        const std::vector<RenameItem>* items;
        bool operator()(size_t a, size_t b) const {
            const RenameItem& ia = (*items)[a];
            const RenameItem& ib = (*items)[b];
            if (ia.depth != ib.depth) return ia.depth > ib.depth;
            if (ia.isDirectory != ib.isDirectory) return !ia.isDirectory; // files first, then folders
            return a < b;
        }
    };
    DepthDesc cmp;
    cmp.items = &items;
    std::sort(order.begin(), order.end(), cmp);

    // Handle swap cycles or chain collisions in the same directory (e.g., A -> B and B -> C)
    // If destination already exists AND is another item in our pending list, move through a temp name first.
    // Simpler and 100% general: when MoveFileExW fails with ERROR_ALREADY_EXISTS or destination exists
    // for a non-case-only change, check if it's still occupied; actually doing a 2-phase rename
    // per depth level guarantees swap cycles (A->B, B->A) and chains (A->B, B->C) NEVER collide!
    // Let's group execution by (depth, isDirectory) or handle each parentDir cleanly:
    // Actually, within the same parentDir, two items have the SAME depth!
    // Doing 2-phase per depth level:
    //   Phase 1: for items whose target currently collides on disk (and isn't case-only self), rename to temp name.
    //   Phase 2: rename from current (orig or temp) to final newName.
    size_t idx = 0;
    while (idx < order.size()) {
        int currentDepth = items[order[idx]].depth;
        size_t levelStart = idx;
        while (idx < order.size() && items[order[idx]].depth == currentDepth) {
            ++idx;
        }
        size_t levelEnd = idx;

        // Collect all target names at this depth level per parent directory
        std::map<std::wstring, std::set<std::wstring> > levelTargets;
        for (size_t k = levelStart; k < levelEnd; ++k) {
            const RenameItem& item = items[order[k]];
            if (!item.selected || item.newName.empty() || item.newName == item.oldName) continue;
            levelTargets[ToLowerUnicode(item.parentDir)].insert(ToLowerUnicode(item.newName));
        }

        struct PendingOp {
            size_t itemIndex;
            std::wstring currentName;
            bool usedTemp;
        };
        std::vector<PendingOp> ops;

        for (size_t k = levelStart; k < levelEnd; ++k) {
            size_t itemIdx = order[k];
            RenameItem& item = items[itemIdx];
            if (!item.selected || item.newName.empty() || item.newName == item.oldName) {
                ++result.skipped;
                continue;
            }

            PendingOp op;
            op.itemIndex = itemIdx;
            op.currentName = item.oldName;
            op.usedTemp = false;

            std::wstring oldLow = ToLowerUnicode(item.oldName);
            std::wstring newLow = ToLowerUnicode(item.newName);
            bool caseOnly = (oldLow == newLow);
            const std::set<std::wstring>& dirTargets = levelTargets[ToLowerUnicode(item.parentDir)];
            bool anotherWantsMyName = (!caseOnly && dirTargets.find(oldLow) != dirTargets.end());
            bool targetCurrentlyExists = (!caseOnly && PathExistsWin32(JoinPath(item.parentDir, item.newName)));

            if (anotherWantsMyName || targetCurrentlyExists) {
                // Move aside to temporary name first so chains (A->B, B->C) and swaps (A<->B) succeed cleanly
                std::wstring tmpName;
                for (int attempt = 0; attempt < 100; ++attempt) {
                    std::wostringstream oss;
                    oss << item.oldName << L".__rnstage_" << GetTickCount() << L"_" << itemIdx << L"_" << attempt;
                    tmpName = oss.str();
                    if (!PathExistsWin32(JoinPath(item.parentDir, tmpName))) break;
                }
                std::wstring err;
                if (SafeMoveFile(item.parentDir, item.oldName, tmpName, err)) {
                    op.currentName = tmpName;
                    op.usedTemp = true;
                }
            }
            ops.push_back(op);
        }

        // Phase 2: move every pending item to its final name
        for (size_t k = 0; k < ops.size(); ++k) {
            RenameItem& item = items[ops[k].itemIndex];
            std::wstring err;
            if (SafeMoveFile(item.parentDir, ops[k].currentName, item.newName, err)) {
                UndoEntry ue;
                ue.parentDir = item.parentDir;
                ue.beforeName = item.oldName;
                ue.afterName = item.newName;
                ue.isDirectory = item.isDirectory;
                result.undoEntries.push_back(ue);

                item.oldName = item.newName;
                item.status = STATUS_RENAMED;
                item.statusText = L"Đã đổi tên";
                ++result.succeeded;
            } else {
                // If we moved it to a temp name in Phase 1, restore it back!
                if (ops[k].usedTemp) {
                    std::wstring dummyErr;
                    SafeMoveFile(item.parentDir, ops[k].currentName, item.oldName, dummyErr);
                }
                item.status = STATUS_ERROR;
                item.statusText = L"Lỗi: " + err;
                ++result.failed;
            }
        }
    }

    return result;
}

BatchResult ExecuteUndo(const std::vector<UndoEntry>& undoEntries, std::vector<std::wstring>& outErrors) {
    BatchResult result;
    outErrors.clear();

    // Reverse order: parents FIRST (top-down), then children inside them.
    // Process contiguous entries sharing the same parentDir with 2-phase staging
    // so chains (A->B, B->C) and swaps undo cleanly without colliding.
    size_t n = undoEntries.size();
    std::vector<UndoEntry> rev;
    rev.reserve(n);
    for (size_t i = n; i > 0; --i) {
        rev.push_back(undoEntries[i - 1]);
    }

    size_t idx = 0;
    while (idx < rev.size()) {
        std::wstring groupDirLow = ToLowerUnicode(rev[idx].parentDir);
        size_t gStart = idx;
        while (idx < rev.size() && ToLowerUnicode(rev[idx].parentDir) == groupDirLow) {
            ++idx;
        }
        size_t gEnd = idx;

        std::set<std::wstring> undoTargets;
        for (size_t k = gStart; k < gEnd; ++k) {
            undoTargets.insert(ToLowerUnicode(rev[k].beforeName));
        }

        struct UndoOp {
            size_t revIdx;
            std::wstring currentName;
            bool usedTemp;
        };
        std::vector<UndoOp> ops;

        for (size_t k = gStart; k < gEnd; ++k) {
            const UndoEntry& ue = rev[k];
            UndoOp op;
            op.revIdx = k;
            op.currentName = ue.afterName;
            op.usedTemp = false;

            std::wstring curLow = ToLowerUnicode(ue.afterName);
            std::wstring dstLow = ToLowerUnicode(ue.beforeName);
            bool caseOnly = (curLow == dstLow);
            bool anotherWantsMyName = (!caseOnly && undoTargets.find(curLow) != undoTargets.end());
            bool targetExists = (!caseOnly && PathExistsWin32(JoinPath(ue.parentDir, ue.beforeName)));

            if (anotherWantsMyName || targetExists) {
                std::wstring tmpName;
                for (int attempt = 0; attempt < 100; ++attempt) {
                    std::wostringstream oss;
                    oss << ue.afterName << L".__rnundo_" << GetTickCount() << L"_" << k << L"_" << attempt;
                    tmpName = oss.str();
                    if (!PathExistsWin32(JoinPath(ue.parentDir, tmpName))) break;
                }
                std::wstring err;
                if (SafeMoveFile(ue.parentDir, ue.afterName, tmpName, err)) {
                    op.currentName = tmpName;
                    op.usedTemp = true;
                }
            }
            ops.push_back(op);
        }

        for (size_t k = 0; k < ops.size(); ++k) {
            const UndoEntry& ue = rev[ops[k].revIdx];
            std::wstring err;
            if (SafeMoveFile(ue.parentDir, ops[k].currentName, ue.beforeName, err)) {
                ++result.succeeded;
            } else {
                if (ops[k].usedTemp) {
                    std::wstring dummyErr;
                    SafeMoveFile(ue.parentDir, ops[k].currentName, ue.afterName, dummyErr);
                }
                ++result.failed;
                outErrors.push_back(ue.afterName + L" -> " + ue.beforeName + L": " + err);
            }
        }
    }
    return result;
}

} // namespace renamer
