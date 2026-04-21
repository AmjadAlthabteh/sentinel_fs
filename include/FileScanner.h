#pragma once

#include "utils/types.h"
#include "Hasher.h"
#include "ConfigManager.h"
#include <filesystem>
#include <vector>
#include <functional>

namespace sentinel {

namespace fs = std::filesystem;

// callback for progress updates during scanning
using ScanProgressCallback = std::function<void(size_t filesScanned, size_t totalFiles)>;

// recursively scans directories and gathers file information
// supports parallel scanning with thread pool
class FileScanner {
public:
    FileScanner();
    ~FileScanner() = default;

    // scan a directory tree and return all file info
    // respects ignore patterns from config
    Result<std::vector<FileInfo>> scanDirectory(
        const fs::path& rootPath,
        const Config& config,
        ScanProgressCallback progressCallback = nullptr
    );

    // scan multiple directories in parallel
    Result<std::vector<FileInfo>> scanMultipleDirectories(
        const std::vector<fs::path>& paths,
        const Config& config,
        ScanProgressCallback progressCallback = nullptr
    );

    // quick scan that only checks file metadata (no hashing)
    // much faster, useful for detecting what changed before full scan
    Result<std::vector<FileInfo>> quickScan(
        const fs::path& rootPath,
        const Config& config
    );

    // compare two sets of file info to detect changes
    std::vector<FileDiff> detectChanges(
        const std::vector<FileInfo>& oldFiles,
        const std::vector<FileInfo>& newFiles
    );

    // get total size of all files in a directory
    uintmax_t calculateTotalSize(const fs::path& rootPath, const Config& config);

private:
    Hasher m_hasher;
    ConfigManager m_configManager;

    // gather file info for a single file
    std::optional<FileInfo> scanFile(const fs::path& filePath);

    // recursively walk directory tree
    void walkDirectory(
        const fs::path& rootPath,
        const Config& config,
        std::vector<fs::path>& outFiles
    );

    // check if we should process this file
    bool shouldProcess(const fs::path& path, const Config& config) const;

    // parallel processing of file list
    void processFilesParallel(
        const std::vector<fs::path>& files,
        std::vector<FileInfo>& outResults,
        int threadCount,
        ScanProgressCallback progressCallback
    );
};

} // namespace sentinel
