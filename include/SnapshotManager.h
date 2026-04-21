#pragma once

#include "utils/types.h"
#include "VersionDatabase.h"
#include "FileScanner.h"
#include <filesystem>
#include <string>

namespace sentinel {

namespace fs = std::filesystem;

// manages creation and storage of snapshots
// handles compression and deduplication
class SnapshotManager {
public:
    SnapshotManager();
    ~SnapshotManager() = default;

    // create a new snapshot of current state
    Result<Snapshot> createSnapshot(
        const fs::path& rootPath,
        const Config& config,
        const std::string& message = ""
    );

    // save snapshot data to disk
    Result<void> saveSnapshot(
        const fs::path& rootPath,
        const Snapshot& snapshot,
        const Config& config
    );

    // load a snapshot from disk
    Result<Snapshot> loadSnapshot(
        const fs::path& rootPath,
        const std::string& snapshotId
    );

    // delete a snapshot and its associated data
    Result<void> deleteSnapshot(
        const fs::path& rootPath,
        const std::string& snapshotId
    );

    // get the directory where snapshot files are stored
    fs::path getSnapshotDirectory(const fs::path& rootPath,
                                  const std::string& snapshotId) const;

    // get the path to a specific file in a snapshot
    fs::path getSnapshotFilePath(const fs::path& rootPath,
                                 const std::string& snapshotId,
                                 const fs::path& originalPath) const;

    // check if a file exists in snapshot storage
    bool fileExistsInStorage(const fs::path& rootPath,
                            const std::string& hash) const;

    // calculate space saved by deduplication
    struct DeduplicationStats {
        size_t totalFiles;
        size_t uniqueFiles;
        uintmax_t actualSize;
        uintmax_t savedSpace;
    };
    DeduplicationStats getDeduplicationStats(const fs::path& rootPath) const;

private:
    FileScanner m_scanner;

    // compress a file and return compressed data
    std::vector<char> compressFile(const fs::path& filePath);

    // decompress data to a file
    Result<void> decompressToFile(const std::vector<char>& compressedData,
                                  const fs::path& outputPath);

    // copy file to snapshot storage
    Result<void> storeFile(const fs::path& sourceFile,
                          const fs::path& destFile,
                          bool compress);

    // get storage path for a file based on its hash
    // used for deduplication
    fs::path getHashedStoragePath(const fs::path& rootPath,
                                  const std::string& hash) const;
};

} // namespace sentinel
