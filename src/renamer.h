#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <string>
#include <vector>

namespace renamer {

enum CaseMode {
    CASE_KEEP = 0,
    CASE_LOWER = 1,
    CASE_UPPER = 2,
    CASE_TITLE = 3,
    CASE_SENTENCE = 4
};

enum SeparatorMode {
    SEP_KEEP_SPACE = 0,   // ' '
    SEP_UNDERSCORE = 1,   // '_'
    SEP_HYPHEN = 2,       // '-'
    SEP_NONE = 3          // remove separator completely
};

enum ShortenMode {
    SHORTEN_END_WORD = 0,   // Cut end, prefer word boundary
    SHORTEN_END_EXACT = 1,  // Cut end at exact max length
    SHORTEN_MIDDLE = 2      // Keep start + separator + end
};

enum TargetScope {
    SCOPE_BOTH = 0,
    SCOPE_FILES_ONLY = 1,
    SCOPE_FOLDERS_ONLY = 2
};

struct RenameOptions {
    bool removeVietnamese;
    bool removeSpecialChars;
    SeparatorMode separatorMode;
    CaseMode caseMode;
    bool lowercaseExtension;
    bool shortenName;
    int maxLength;          // Applies to base name (without extension for files)
    ShortenMode shortenMode;
    TargetScope scope;
    bool includeSubfolders;

    RenameOptions()
        : removeVietnamese(true)
        , removeSpecialChars(true)
        , separatorMode(SEP_UNDERSCORE)
        , caseMode(CASE_KEEP)
        , lowercaseExtension(true)
        , shortenName(false)
        , maxLength(50)
        , shortenMode(SHORTEN_END_WORD)
        , scope(SCOPE_BOTH)
        , includeSubfolders(false)
    {}
};

enum ItemStatus {
    STATUS_UNCHANGED = 0,
    STATUS_READY = 1,
    STATUS_COLLISION_RESOLVED = 2,
    STATUS_RENAMED = 3,
    STATUS_ERROR = 4
};

struct RenameItem {
    std::wstring parentDir;       // Full parent directory path (no trailing backslash unless root like C:\)
    std::wstring relativeDir;     // Relative directory from scan root (empty for direct children)
    std::wstring oldName;         // Original filename or folder name
    std::wstring newName;         // Computed target name (after collision resolution)
    bool isDirectory;
    int depth;                    // 0 = direct child of root, 1 = inside 1st subfolder, etc.
    bool selected;                // Checked in UI
    ItemStatus status;
    std::wstring statusText;
};

struct UndoEntry {
    std::wstring parentDir;
    std::wstring beforeName;      // Original name before rename
    std::wstring afterName;       // New name after rename
    bool isDirectory;
};

struct BatchResult {
    int succeeded;
    int failed;
    int skipped;
    std::vector<UndoEntry> undoEntries;

    BatchResult() : succeeded(0), failed(0), skipped(0) {}
};

// Pure string transformation functions (UTF-16)
std::wstring RemoveVietnameseDiacritics(const std::wstring& input);
std::wstring TransformName(const std::wstring& originalName, bool isDirectory, const RenameOptions& opts);

// Path helpers
std::wstring NormalizeDirPath(const std::wstring& path);
std::wstring JoinPath(const std::wstring& dir, const std::wstring& name);
std::wstring ToLongPath(const std::wstring& path);

// Scanning, previewing, executing, and undoing
bool ScanDirectory(const std::wstring& rootDir, const RenameOptions& opts, std::vector<RenameItem>& outItems, std::wstring& outError);
bool ScanDroppedPaths(const std::vector<std::wstring>& droppedPaths, const RenameOptions& opts, std::vector<RenameItem>& outItems, std::wstring& outError);
void RecomputePreview(std::vector<RenameItem>& items, const RenameOptions& opts);
BatchResult ExecuteRenames(std::vector<RenameItem>& items);
BatchResult ExecuteUndo(const std::vector<UndoEntry>& undoEntries, std::vector<std::wstring>& outErrors);

} // namespace renamer
