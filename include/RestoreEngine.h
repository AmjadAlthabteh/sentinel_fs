#pragma once

#include "utils/types.h"
#include "VersionDatabase.h"
#include "SnapshotManager.h"
#include <filesystem>
#include <string>
#include <vector>

namespace sentinel {

namespace fs = std::filesystem;

// handles restoring files from snapshots
// supports full restore, single file restore, and diff viewing
class RestoreEngine {
public:
    RestoreEngine();
    ~RestoreEngine() = default;

    // restore a specific file from a snapshot
    Result<void> restoreFile(
        const fs::path& rootPath,
        const fs::path& filePath,
        const std::string& snapshotId,
        bool createBackup = true
    );

    // restore all files from a snapshot
    Result<void> restoreSnapshot(
        const fs::path& rootPath,
        const std::string& snapshotId,
        bool createBackup = true
    );

    // restore a file to a specific output location (doesn't overwrite original)
    Result<void> restoreFileTo(
        const fs::path& rootPath,
        const fs::path& filePath,
        const std::string& snapshotId,
        const fs::path& outputPath
    );

    // show differences between current file and a snapshot version
    struct DiffLine {
        enum Type { Added, Removed, Context };
        Type type;
        size_t lineNumber;
        std::string content;
    };

    Result<std::vector<DiffLine>> diff(
        const fs::path& rootPath,
        const fs::path& filePath,
        const std::string& snapshotId
    );

    // show differences between two snapshots
    Result<std::vector<FileDiff>> diffSnapshots(
        const fs::path& rootPath,
        const std::string& snapshotId1,
        const std::string& snapshotId2
    );

    // list all versions of a file
    struct FileVersion {
        std::string snapshotId;
        TimePoint timestamp;
        std::string hash;
        uintmax_t size;
        std::string message;
    };

    Result<std::vector<FileVersion>> listVersions(
        const fs::path& rootPath,
        const fs::path& filePath
    );

    // preview what would be restored (without actually restoring)
    struct RestorePreview {
        std::vector<fs::path> filesToRestore;
        std::vector<fs::path> filesToOverwrite;
        size_t totalFiles;
        uintmax_t totalSize;
    };

    Result<RestorePreview> previewRestore(
        const fs::path& rootPath,
        const std::string& snapshotId
    );

private:
    SnapshotManager m_snapshotManager;
    VersionDatabase m_database;

    // create a backup of a file before overwriting
    Result<void> backupFile(const fs::path& filePath);

    // get the stored file from snapshot
    Result<fs::path> getStoredFilePath(
        const fs::path& rootPath,
        const fs::path& originalPath,
        const std::string& snapshotId,
        const std::string& hash
    );

    // copy file from storage to destination
    Result<void> copyFromStorage(
        const fs::path& storagePath,
        const fs::path& destPath,
        bool isCompressed
    );

    // simple line-by-line diff algorithm
    std::vector<DiffLine> computeLineDiff(
        const std::vector<std::string>& oldLines,
        const std::vector<std::string>& newLines
    );

    // read file lines
    std::vector<std::string> readFileLines(const fs::path& filePath);
};

} // namespace sentinel
