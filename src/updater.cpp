#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include "updater.h"
#include "version.h"
#include "renamer.h"

#include <winhttp.h>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <vector>

#pragma comment(lib, "winhttp.lib")

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 0x00000200
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 0x00000800
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

namespace updater {

namespace {

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), NULL, 0);
    if (needed <= 0) return L"";
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &out[0], needed);
    return out;
}

std::wstring ToLowerAscii(const std::wstring& s) {
    std::wstring r = s;
    for (size_t i = 0; i < r.size(); ++i) {
        if (r[i] >= L'A' && r[i] <= L'Z') {
            r[i] = static_cast<wchar_t>(r[i] - L'A' + L'a');
        }
    }
    return r;
}

std::vector<int> ParseVersionParts(const std::wstring& ver) {
    std::wstring clean = NormalizeVersionString(ver);
    std::vector<int> parts;
    size_t i = 0;
    while (i < clean.size()) {
        if (clean[i] >= L'0' && clean[i] <= L'9') {
            int val = 0;
            while (i < clean.size() && clean[i] >= L'0' && clean[i] <= L'9') {
                val = val * 10 + static_cast<int>(clean[i] - L'0');
                ++i;
            }
            parts.push_back(val);
        } else if (clean[i] == L'.') {
            ++i;
        } else {
            // Stop at pre-release suffix like "-beta"
            break;
        }
    }
    while (parts.size() < 4) {
        parts.push_back(0);
    }
    return parts;
}

// Minimal, safe JSON string extractor supporting escaped quotes, \n, \r, \t, \uXXXX
bool ExtractJsonStringAfterPos(
    const std::string& json,
    size_t searchStart,
    size_t searchLimit,
    const std::string& key,
    std::string& outValue,
    size_t* outMatchEnd = NULL)
{
    std::string pattern = "\"" + key + "\"";
    size_t pos = searchStart;
    while (pos < searchLimit) {
        size_t found = json.find(pattern, pos);
        if (found == std::string::npos || found >= searchLimit) return false;

        size_t p = found + pattern.size();
        while (p < searchLimit && (json[p] == ' ' || json[p] == '\t' || json[p] == '\r' || json[p] == '\n')) ++p;
        if (p >= searchLimit || json[p] != ':') {
            pos = found + 1;
            continue;
        }
        ++p;
        while (p < searchLimit && (json[p] == ' ' || json[p] == '\t' || json[p] == '\r' || json[p] == '\n')) ++p;
        if (p >= searchLimit || json[p] != '"') {
            // Value might be null (e.g., "body": null)
            pos = found + 1;
            continue;
        }
        ++p; // skip opening quote

        std::string result;
        while (p < searchLimit) {
            char c = json[p++];
            if (c == '"') {
                outValue = result;
                if (outMatchEnd) *outMatchEnd = p;
                return true;
            }
            if (c == '\\' && p < searchLimit) {
                char esc = json[p++];
                switch (esc) {
                    case '"':  result.push_back('"'); break;
                    case '\\': result.push_back('\\'); break;
                    case '/':  result.push_back('/'); break;
                    case 'n':  result.push_back('\n'); break;
                    case 'r':  result.push_back('\r'); break;
                    case 't':  result.push_back('\t'); break;
                    case 'u': {
                        if (p + 4 <= searchLimit) {
                            std::string hex = json.substr(p, 4);
                            p += 4;
                            unsigned int cp = static_cast<unsigned int>(strtoul(hex.c_str(), NULL, 16));
                            if (cp < 0x80) {
                                result.push_back(static_cast<char>(cp));
                            } else if (cp < 0x800) {
                                result.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                                result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            } else {
                                result.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                                result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                                result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            }
                        }
                        break;
                    }
                    default:
                        result.push_back(esc);
                        break;
                }
            } else {
                result.push_back(c);
            }
        }
        return false;
    }
    return false;
}

void ConfigureModernTls(HINTERNET hSession) {
    // Try TLS 1.2 + TLS 1.3 first (Windows 10/11)
    DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos))) {
        return;
    }
    // Fallback to TLS 1.2 (Windows 7 SP1 / Server 2008 R2 with KB3140245)
    protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    if (WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos))) {
        return;
    }
    // Fallback to TLS 1.1 + 1.2
    protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos));
}

bool CrackHttpsUrl(
    const std::wstring& url,
    std::wstring& outHost,
    INTERNET_PORT& outPort,
    std::wstring& outPath,
    bool& outIsHttps)
{
    URL_COMPONENTS uc;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);

    wchar_t hostBuf[256] = { 0 };
    wchar_t pathBuf[2048] = { 0 };
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = sizeof(hostBuf) / sizeof(hostBuf[0]);
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = sizeof(pathBuf) / sizeof(pathBuf[0]);

    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc)) {
        return false;
    }
    outHost.assign(uc.lpszHostName, uc.dwHostNameLength);
    outPath.assign(uc.lpszUrlPath, uc.dwUrlPathLength);
    outPort = uc.nPort;
    outIsHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    return true;
}

std::wstring FormatWinHttpError(DWORD err, bool& outTlsError) {
    outTlsError = false;
    if (err == ERROR_WINHTTP_SECURE_FAILURE ||
        err == ERROR_WINHTTP_CLIENT_AUTH_CERT_NEEDED ||
        err == 0x80090326 /* SEC_E_ILLEGAL_MESSAGE */ ||
        err == 0x80090331 /* SEC_E_ALGORITHM_MISMATCH */) {
        outTlsError = true;
        return L"Hệ điều hành chưa bật hỗ trợ giao thức bảo mật TLS 1.2 để kết nối trực tiếp GitHub.";
    }
    if (err == ERROR_WINHTTP_NAME_NOT_RESOLVED || err == ERROR_WINHTTP_CANNOT_CONNECT) {
        return L"Không thể kết nối tới máy chủ GitHub. Vui lòng kiểm tra kết nối mạng.";
    }
    if (err == ERROR_WINHTTP_TIMEOUT) {
        return L"Kết nối tới GitHub quá thời gian chờ (timeout).";
    }
    std::wostringstream oss;
    oss << L"Lỗi kết nối mạng (mã " << err << L").";
    return oss.str();
}

// Fallback tag check via https://github.com/<owner>/<repo>/releases/latest 302 Location header
// Works even when api.github.com hits unauthenticated IP rate limit!
bool CheckViaRedirectFallback(bool is64BitBuild, ReleaseInfo& outInfo) {
    HINTERNET hSession = WinHttpOpen(
        L"VNFileRenamer/" APP_VERSION_STR_W,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) return false;

    ConfigureModernTls(hSession);
    WinHttpSetTimeouts(hSession, 8000, 8000, 10000, 10000);

    HINTERNET hConnect = WinHttpConnect(hSession, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    std::wstring path = std::wstring(L"/") + GITHUB_REPO_OWNER_W + L"/" + GITHUB_REPO_NAME_W + L"/releases/latest";
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect, L"GET", path.c_str(), NULL,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // Disable redirects so we can read the 302 Location: .../releases/tag/vX.Y.Z
    DWORD disableRedir = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_DISABLE_FEATURE, &disableRedir, sizeof(disableRedir));

    bool ok = false;
    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, NULL)) {
        wchar_t locBuf[1024] = { 0 };
        DWORD locLen = sizeof(locBuf);
        if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, locBuf, &locLen, WINHTTP_NO_HEADER_INDEX)) {
            std::wstring loc(locBuf);
            std::wstring marker = L"/releases/tag/";
            size_t pos = loc.find(marker);
            if (pos != std::wstring::npos) {
                std::wstring tag = loc.substr(pos + marker.size());
                // Trim query string or slash if any
                size_t q = tag.find_first_of(L"?/#");
                if (q != std::wstring::npos) tag = tag.substr(0, q);
                if (!tag.empty()) {
                    std::wstring assetName = is64BitBuild ? L"RenameFile_x64.exe" : L"RenameFile.exe";
                    outInfo.tagName = tag;
                    outInfo.latestVersion = NormalizeVersionString(tag);
                    outInfo.releaseTitle = L"VN File Renamer " + tag;
                    outInfo.htmlUrl = loc;
                    outInfo.downloadUrl = std::wstring(L"https://github.com/") + GITHUB_REPO_OWNER_W + L"/" +
                                          GITHUB_REPO_NAME_W + L"/releases/download/" + tag + L"/" + assetName;
                    outInfo.checkSucceeded = true;
                    ok = true;
                }
            }
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

std::wstring GetCurrentExecutablePath() {
    std::vector<wchar_t> buf(32768, L'\0');
    DWORD len = GetModuleFileNameW(NULL, &buf[0], static_cast<DWORD>(buf.size()));
    if (len == 0 || len >= buf.size()) return L"";
    return std::wstring(&buf[0], len);
}

} // anonymous namespace

std::wstring NormalizeVersionString(const std::wstring& tag) {
    std::wstring s = tag;
    while (!s.empty() && (s[0] == L' ' || s[0] == L'\t' || s[0] == L'v' || s[0] == L'V')) {
        s.erase(0, 1);
    }
    while (!s.empty() && (s[s.size() - 1] == L' ' || s[s.size() - 1] == L'\t' || s[s.size() - 1] == L'\r' || s[s.size() - 1] == L'\n')) {
        s.erase(s.size() - 1);
    }
    return s;
}

int CompareVersions(const std::wstring& v1, const std::wstring& v2) {
    std::vector<int> p1 = ParseVersionParts(v1);
    std::vector<int> p2 = ParseVersionParts(v2);
    size_t n = (p1.size() > p2.size()) ? p1.size() : p2.size();
    for (size_t i = 0; i < n; ++i) {
        int a = (i < p1.size()) ? p1[i] : 0;
        int b = (i < p2.size()) ? p2[i] : 0;
        if (a < b) return -1;
        if (a > b) return 1;
    }
    return 0;
}

bool ParseGitHubReleaseJson(const std::string& utf8Json, bool is64BitBuild, ReleaseInfo& outInfo) {
    size_t assetsPos = utf8Json.find("\"assets\"");
    size_t topLimit = (assetsPos != std::string::npos) ? assetsPos : utf8Json.size();

    std::string tagUtf8;
    size_t tagEndPos = 0;
    if (!ExtractJsonStringAfterPos(utf8Json, 0, utf8Json.size(), "tag_name", tagUtf8, &tagEndPos)) {
        return false;
    }

    std::string nameUtf8, bodyUtf8, htmlUtf8;
    // Top-level "html_url" is the very first html_url in the release object (before "author" & "assets")
    ExtractJsonStringAfterPos(utf8Json, 0, topLimit, "html_url", htmlUtf8);
    // Top-level "name" immediately follows "tag_name" (before "assets")
    size_t nameLimit = (tagEndPos < topLimit) ? topLimit : utf8Json.size();
    ExtractJsonStringAfterPos(utf8Json, tagEndPos, nameLimit, "name", nameUtf8);
    // Top-level "body" appears AFTER "assets" in GitHub REST API JSON (asset objects have no "body" field)
    ExtractJsonStringAfterPos(utf8Json, 0, utf8Json.size(), "body", bodyUtf8);

    outInfo.tagName = Utf8ToWide(tagUtf8);
    outInfo.latestVersion = NormalizeVersionString(outInfo.tagName);
    outInfo.releaseTitle = nameUtf8.empty() ? (L"VN File Renamer " + outInfo.tagName) : Utf8ToWide(nameUtf8);
    outInfo.releaseNotes = Utf8ToWide(bodyUtf8);
    outInfo.htmlUrl = htmlUtf8.empty() ? GITHUB_RELEASES_URL_W : Utf8ToWide(htmlUtf8);

    // Scan all browser_download_url entries inside "assets"
    std::wstring preferredName = is64BitBuild ? L"renamefile_x64.exe" : L"renamefile.exe";
    std::wstring fallbackExeUrl;
    std::wstring matchedExeUrl;

    size_t scanPos = (assetsPos != std::string::npos) ? assetsPos : 0;
    while (scanPos < utf8Json.size()) {
        std::string urlUtf8;
        size_t nextPos = 0;
        if (!ExtractJsonStringAfterPos(utf8Json, scanPos, utf8Json.size(), "browser_download_url", urlUtf8, &nextPos)) {
            break;
        }
        scanPos = nextPos;
        std::wstring urlW = Utf8ToWide(urlUtf8);
        std::wstring urlLow = ToLowerAscii(urlW);

        // Extract filename portion of URL
        size_t slash = urlLow.rfind(L'/');
        std::wstring fname = (slash != std::wstring::npos) ? urlLow.substr(slash + 1) : urlLow;

        if (fname == preferredName) {
            matchedExeUrl = urlW;
            break;
        }
        if (fname.size() > 4 && fname.substr(fname.size() - 4) == L".exe") {
            // For 32-bit OS, do not accidentally pick an _x64.exe asset as fallback
            if (!is64BitBuild && fname.find(L"x64") != std::wstring::npos) {
                continue;
            }
            if (fallbackExeUrl.empty()) {
                fallbackExeUrl = urlW;
            }
        }
    }

    if (!matchedExeUrl.empty()) {
        outInfo.downloadUrl = matchedExeUrl;
    } else if (!fallbackExeUrl.empty()) {
        outInfo.downloadUrl = fallbackExeUrl;
    } else {
        // Deterministic GitHub release asset fallback URL
        std::wstring assetFile = is64BitBuild ? L"RenameFile_x64.exe" : L"RenameFile.exe";
        outInfo.downloadUrl = std::wstring(L"https://github.com/") + GITHUB_REPO_OWNER_W + L"/" +
                              GITHUB_REPO_NAME_W + L"/releases/download/" + outInfo.tagName + L"/" + assetFile;
    }

    return !outInfo.latestVersion.empty();
}

bool IsValidPeExecutableFile(const std::wstring& filePath) {
    HANDLE hFile = CreateFileW(
        renamer::ToLongPath(filePath).c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart < 65536) {
        CloseHandle(hFile);
        return false;
    }

    IMAGE_DOS_HEADER dosHeader;
    ZeroMemory(&dosHeader, sizeof(dosHeader));
    DWORD bytesRead = 0;
    if (!ReadFile(hFile, &dosHeader, sizeof(dosHeader), &bytesRead, NULL) ||
        bytesRead != sizeof(dosHeader) ||
        dosHeader.e_magic != IMAGE_DOS_SIGNATURE ||
        dosHeader.e_lfanew <= 0 ||
        dosHeader.e_lfanew > 4096) {
        CloseHandle(hFile);
        return false;
    }

    LARGE_INTEGER peOffset;
    peOffset.QuadPart = dosHeader.e_lfanew;
    DWORD peSig = 0;
    bool validPe = false;
    if (SetFilePointerEx(hFile, peOffset, NULL, FILE_BEGIN) &&
        ReadFile(hFile, &peSig, sizeof(peSig), &bytesRead, NULL) &&
        bytesRead == sizeof(peSig) &&
        peSig == IMAGE_NT_SIGNATURE) {
        validPe = true;
    }

    CloseHandle(hFile);
    return validPe;
}

ReleaseInfo CheckForUpdates(const std::wstring& currentVersion, bool is64BitBuild) {
    ReleaseInfo info;
    info.currentVersion = NormalizeVersionString(currentVersion);
    info.htmlUrl = GITHUB_RELEASES_URL_W;

    HINTERNET hSession = WinHttpOpen(
        L"VNFileRenamer/" APP_VERSION_STR_W,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) {
        info.errorMessage = L"Không thể khởi tạo kết nối WinHTTP.";
        return info;
    }

    ConfigureModernTls(hSession);
    WinHttpSetTimeouts(hSession, 8000, 8000, 12000, 12000);

    HINTERNET hConnect = WinHttpConnect(hSession, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hSession);
        info.errorMessage = FormatWinHttpError(err, info.tlsUnsupported);
        return info;
    }

    std::wstring apiPath = std::wstring(L"/repos/") + GITHUB_REPO_OWNER_W + L"/" + GITHUB_REPO_NAME_W + L"/releases/latest";
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        apiPath.c_str(),
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        info.errorMessage = FormatWinHttpError(err, info.tlsUnsupported);
        return info;
    }

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\nUser-Agent: VNFileRenamer/" APP_VERSION_STR_W L"\r\n";
    if (!WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        info.errorMessage = FormatWinHttpError(err, info.tlsUnsupported);
        return info;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusSize,
        WINHTTP_NO_HEADER_INDEX);

    std::string body;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        if (body.size() + avail > 2 * 1024 * 1024) break; // safety cap 2MB
        std::vector<char> chunk(avail);
        DWORD readBytes = 0;
        if (WinHttpReadData(hRequest, &chunk[0], avail, &readBytes) && readBytes > 0) {
            body.append(&chunk[0], readBytes);
        } else {
            break;
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (statusCode == 200) {
        if (ParseGitHubReleaseJson(body, is64BitBuild, info)) {
            info.checkSucceeded = true;
            info.hasUpdate = (CompareVersions(info.latestVersion, info.currentVersion) > 0);
            return info;
        }
    }

    // Fallback to github.com/.../releases/latest 302 redirect (handles API 403 rate limits cleanly)
    if (CheckViaRedirectFallback(is64BitBuild, info)) {
        info.hasUpdate = (CompareVersions(info.latestVersion, info.currentVersion) > 0);
        return info;
    }

    std::wostringstream oss;
    oss << L"Không lấy được thông tin bản phát hành từ GitHub (HTTP " << statusCode << L").";
    info.errorMessage = oss.str();
    return info;
}

bool DownloadUpdateFile(
    const std::wstring& downloadUrl,
    const std::wstring& destFilePath,
    DownloadProgressCallback progressCb,
    void* userData,
    std::wstring& outError)
{
    outError.clear();

    std::wstring host, path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    bool isHttps = true;
    if (!CrackHttpsUrl(downloadUrl, host, port, path, isHttps)) {
        outError = L"Đường dẫn tải bản cập nhật không hợp lệ.";
        return false;
    }

    HINTERNET hSession = WinHttpOpen(
        L"VNFileRenamer/" APP_VERSION_STR_W,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) {
        outError = L"Không thể khởi tạo phiên tải WinHTTP.";
        return false;
    }

    ConfigureModernTls(hSession);
    WinHttpSetTimeouts(hSession, 10000, 10000, 30000, 30000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        bool tlsErr = false;
        outError = FormatWinHttpError(GetLastError(), tlsErr);
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        path.c_str(),
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        isHttps ? WINHTTP_FLAG_SECURE : 0);
    if (!hRequest) {
        bool tlsErr = false;
        outError = FormatWinHttpError(GetLastError(), tlsErr);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    const wchar_t* headers = L"User-Agent: VNFileRenamer/" APP_VERSION_STR_W L"\r\n";
    if (!WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        bool tlsErr = false;
        outError = FormatWinHttpError(GetLastError(), tlsErr);
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusSize,
        WINHTTP_NO_HEADER_INDEX);

    if (statusCode != 200) {
        std::wostringstream oss;
        oss << L"Máy chủ trả về mã lỗi HTTP " << statusCode << L" khi tải tệp cập nhật.";
        outError = oss.str();
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD contentLength = 0;
    DWORD clSize = sizeof(contentLength);
    bool hasContentLength = (WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &contentLength,
        &clSize,
        WINHTTP_NO_HEADER_INDEX) != FALSE);

    HANDLE hFile = CreateFileW(
        renamer::ToLongPath(destFilePath).c_str(),
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        outError = L"Không thể tạo tệp tạm để lưu bản cập nhật (kiểm tra quyền ghi thư mục).";
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD totalRead = 0;
    bool writeOk = true;
    std::vector<char> buffer(32768);

    while (true) {
        DWORD readBytes = 0;
        if (!WinHttpReadData(hRequest, &buffer[0], static_cast<DWORD>(buffer.size()), &readBytes)) {
            writeOk = false;
            outError = L"Đứt kết nối trong quá trình tải tệp cập nhật.";
            break;
        }
        if (readBytes == 0) {
            break; // EOF
        }
        DWORD written = 0;
        if (!WriteFile(hFile, &buffer[0], readBytes, &written, NULL) || written != readBytes) {
            writeOk = false;
            outError = L"Không thể ghi dữ liệu bản cập nhật xuống ổ đĩa.";
            break;
        }
        totalRead += readBytes;
        if (progressCb) {
            if (!progressCb(totalRead, hasContentLength ? contentLength : 0, userData)) {
                writeOk = false;
                outError = L"Đã hủy tải bản cập nhật.";
                break;
            }
        }
    }

    FlushFileBuffers(hFile);
    CloseHandle(hFile);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (!writeOk) {
        DeleteFileW(renamer::ToLongPath(destFilePath).c_str());
        return false;
    }

    if (hasContentLength && contentLength > 0 && totalRead != contentLength) {
        DeleteFileW(renamer::ToLongPath(destFilePath).c_str());
        outError = L"Dung lượng tệp tải về không khớp (tệp bị tải thiếu).";
        return false;
    }

    if (!IsValidPeExecutableFile(destFilePath)) {
        DeleteFileW(renamer::ToLongPath(destFilePath).c_str());
        outError = L"Tệp tải về không phải là ứng dụng Windows (.exe) hợp lệ.";
        return false;
    }

    return true;
}

bool ApplyUpdateAndRestart(
    const std::wstring& downloadedNewExePath,
    const std::wstring& newVersionStr,
    std::wstring& outError)
{
    outError.clear();

    if (!IsValidPeExecutableFile(downloadedNewExePath)) {
        outError = L"Tệp cập nhật không hợp lệ, đã hủy thay thế để bảo vệ ứng dụng.";
        return false;
    }

    std::wstring currentExe = GetCurrentExecutablePath();
    if (currentExe.empty()) {
        outError = L"Không xác định được đường dẫn tệp đang chạy.";
        return false;
    }

    std::wstring oldBackupExe = currentExe + L".old";

    // Remove any leftover .old file from an earlier update
    SetFileAttributesW(renamer::ToLongPath(oldBackupExe).c_str(), FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(renamer::ToLongPath(oldBackupExe).c_str());

    // Step 1: Rename currently running .exe -> .exe.old (allowed by Windows NT while image is mapped!)
    if (!MoveFileExW(
            renamer::ToLongPath(currentExe).c_str(),
            renamer::ToLongPath(oldBackupExe).c_str(),
            MOVEFILE_REPLACE_EXISTING)) {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) {
            outError = L"Không có quyền ghi đè tại thư mục chứa ứng dụng (hãy chạy ứng dụng với quyền Administrator).";
        } else {
            std::wostringstream oss;
            oss << L"Không thể đổi tên tệp đang chạy để cập nhật (mã lỗi " << err << L").";
            outError = oss.str();
        }
        return false;
    }

    // Step 2: Move validated new .exe into the original path (MOVEFILE_COPY_ALLOWED handles %TEMP% on another drive!)
    if (!MoveFileExW(
            renamer::ToLongPath(downloadedNewExePath).c_str(),
            renamer::ToLongPath(currentExe).c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        DWORD err = GetLastError();
        // Roll back immediately so the user's existing executable stays intact!
        MoveFileExW(renamer::ToLongPath(oldBackupExe).c_str(), renamer::ToLongPath(currentExe).c_str(), 0);
        std::wostringstream oss;
        oss << L"Không thể chép phiên bản mới vào vị trí ứng dụng (mã lỗi " << err << L"). Đã khôi phục bản cũ an toàn.";
        outError = oss.str();
        return false;
    }

    // Step 3: Launch the newly updated executable with "--updated <ver>"
    std::wstring cmdLine = L"\"" + currentExe + L"\" --updated " + NormalizeVersionString(newVersionStr);
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessW(
            currentExe.c_str(),
            &cmdBuf[0],
            NULL,
            NULL,
            FALSE,
            0,
            NULL,
            NULL,
            &si,
            &pi)) {
        outError = L"Đã cập nhật tệp thành công nhưng không thể tự khởi động lại. Bạn hãy mở lại ứng dụng thủ công.";
        return false;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

void CleanupOldExecutable() {
    std::wstring currentExe = GetCurrentExecutablePath();
    if (currentExe.empty()) return;
    std::wstring oldBackupExe = currentExe + L".old";

    DWORD attrs = GetFileAttributesW(renamer::ToLongPath(oldBackupExe).c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return;

    // Wait briefly up to ~1.2s in case the previous process is still finishing exit teardown
    for (int attempt = 0; attempt < 8; ++attempt) {
        SetFileAttributesW(renamer::ToLongPath(oldBackupExe).c_str(), FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileW(renamer::ToLongPath(oldBackupExe).c_str())) {
            return;
        }
        Sleep(150);
    }
}

} // namespace updater
