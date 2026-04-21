#pragma once

#include "utils/types.h"
#include <filesystem>
#include <vector>
#include <optional>
#include <unordered_map>

namespace sentinel {

namespace fs = std::filesystem;

// manages the database of all snapshots and file versions
// stores metadata in json format
class VersionDatabase {
public:
    VersionDatabase();
    ~VersionDatabase() = default;

    // load database from metadata file
    Result<void> load(const fs::path& rootPath);

    // save database to metadata file
    Result<void> save(const fs::path& rootPath);

    // add a new snapshot to the database
    Result<void> addSnapshot(const Snapshot& snapshot);

    // get a specific snapshot by id
    std::optional<Snapshot> getSnapshot(const std::string& snapshotId) const;

    // get all snapshots sorted by timestamp (newest first)
    std::vector<Snapshot> getAllSnapshots() const;

    // get the most recent snapshot
    std::optional<Snapshot> getLatestSnapshot() const;

    // get history of a specific file
    std::vector<FileInfo> getFileHistory(const fs::path& filePath) const;

    // get all snapshots that contain a specific file
    std::vector<Snapshot> getSnapshotsContainingFile(const fs::path& filePath) const;

    // delete a snapshot from the database
    Result<void> deleteSnapshot(const std::string& snapshotId);

    // get statistics about the database
    struct Stats {
        size_t totalSnapshots;
        size_t totalFiles;
        size_t uniqueFiles;
        uintmax_t totalSize;
        TimePoint oldestSnapshot;
        TimePoint newestSnapshot;
    };
    Stats getStats() const;

    // cleanup old snapshots (keep only N most recent)
    Result<void> pruneOldSnapshots(size_t keepCount);

    // find duplicate files across snapshots
    std::unordered_map<std::string, std::vector<fs::path>> findDuplicates() const;

private:
    std::vector<Snapshot> m_snapshots;
    bool m_isLoaded;

    // helper to convert snapshot to/from json
    void serializeSnapshot(const Snapshot& snapshot, nlohmann::json& j) const;
    Snapshot deserializeSnapshot(const nlohmann::json& j) const;

    // helper to convert FileInfo to/from json
    void serializeFileInfo(const FileInfo& info, nlohmann::json& j) const;
    FileInfo deserializeFileInfo(const nlohmann::json& j) const;
};

} // namespace sentinel
