#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <string>

namespace updater {

struct ReleaseInfo {
    bool checkSucceeded;
    bool hasUpdate;
    std::wstring currentVersion;   // e.g. L"1.1.0"
    std::wstring latestVersion;    // e.g. L"1.2.0"
    std::wstring tagName;          // e.g. L"v1.2.0"
    std::wstring releaseTitle;     // e.g. L"VN File Renamer v1.2.0"
    std::wstring releaseNotes;     // Release body text
    std::wstring downloadUrl;      // Direct .exe asset URL
    std::wstring htmlUrl;          // Web page URL for fallback
    std::wstring errorMessage;     // Populated if checkSucceeded == false
    bool tlsUnsupported;           // True if old OS lacks TLS 1.2 support

    ReleaseInfo()
        : checkSucceeded(false)
        , hasUpdate(false)
        , tlsUnsupported(false)
    {}
};

// Callback invoked during download: (bytesRead, totalBytes). Return false to abort.
typedef bool (*DownloadProgressCallback)(DWORD bytesRead, DWORD totalBytes, void* userData);

// Pure testable helpers
std::wstring NormalizeVersionString(const std::wstring& tag);
int CompareVersions(const std::wstring& v1, const std::wstring& v2);
bool ParseGitHubReleaseJson(const std::string& utf8Json, bool is64BitBuild, ReleaseInfo& outInfo);
bool IsValidPeExecutableFile(const std::wstring& filePath);

// Network & self-update operations
ReleaseInfo CheckForUpdates(const std::wstring& currentVersion, bool is64BitBuild);
bool DownloadUpdateFile(
    const std::wstring& downloadUrl,
    const std::wstring& destFilePath,
    DownloadProgressCallback progressCb,
    void* userData,
    std::wstring& outError);

// Performs atomic in-place swap (RenameFile.exe -> RenameFile.exe.old, new -> RenameFile.exe)
// and spawns the updated process with "--updated <version>".
bool ApplyUpdateAndRestart(
    const std::wstring& downloadedNewExePath,
    const std::wstring& newVersionStr,
    std::wstring& outError);

// Called at startup to silently remove "<currentExe>.old" left from a just-completed update.
void CleanupOldExecutable();

} // namespace updater
