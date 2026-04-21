#include "VersionDatabase.h"
#include "utils/constants.h"
#include "utils/helpers.h"
#include "Logger.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>
#include <unordered_set>

using json = nlohmann::json;

namespace sentinel {

VersionDatabase::VersionDatabase() : m_isLoaded(false) {}

Result<void> VersionDatabase::load(const fs::path& rootPath) {
    fs::path metadataPath = rootPath / METADATA_FILE;

    if (!fs::exists(metadataPath)) {
        // no metadata yet, this is fine for new repos
        LOG_INFO("No existing metadata found, starting fresh");
        m_snapshots.clear();
        m_isLoaded = true;
        return Result<void>::ok();
    }

    try {
        std::ifstream file(metadataPath);
        if (!file.is_open()) {
            return Result<void>::error(Status::Error,
                "Failed to open metadata file: " + metadataPath.string());
        }

        json j;
        file >> j;
        file.close();

        // parse snapshots
        m_snapshots.clear();

        if (j.contains("snapshots") && j["snapshots"].is_array()) {
            for (const auto& snapshotJson : j["snapshots"]) {
                Snapshot snapshot = deserializeSnapshot(snapshotJson);
                m_snapshots.push_back(snapshot);
            }
        }

        // sort by timestamp (newest first)
        std::sort(m_snapshots.begin(), m_snapshots.end(),
            [](const Snapshot& a, const Snapshot& b) {
                return a.timestamp > b.timestamp;
            });

        LOG_INFO("Loaded " + std::to_string(m_snapshots.size()) + " snapshots from database");

        m_isLoaded = true;
        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to load database: " + std::string(e.what()));
    }
}

Result<void> VersionDatabase::save(const fs::path& rootPath) {
    if (!m_isLoaded) {
        return Result<void>::error(Status::NotInitialized,
            "Database not loaded");
    }

    fs::path metadataPath = rootPath / METADATA_FILE;

    try {
        json j;
        j["snapshots"] = json::array();

        for (const auto& snapshot : m_snapshots) {
            json snapshotJson;
            serializeSnapshot(snapshot, snapshotJson);
            j["snapshots"].push_back(snapshotJson);
        }

        // add metadata about the database itself
        j["version"] = VERSION;
        j["lastUpdate"] = std::chrono::system_clock::now().time_since_epoch().count();

        std::ofstream file(metadataPath);
        if (!file.is_open()) {
            return Result<void>::error(Status::Error,
                "Failed to open metadata file for writing: " + metadataPath.string());
        }

        file << j.dump(2);
        file.close();

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to save database: " + std::string(e.what()));
    }
}

Result<void> VersionDatabase::addSnapshot(const Snapshot& snapshot) {
    if (!m_isLoaded) {
        return Result<void>::error(Status::NotInitialized,
            "Database not loaded");
    }

    // check if snapshot id already exists
    for (const auto& existing : m_snapshots) {
        if (existing.id == snapshot.id) {
            return Result<void>::error(Status::AlreadyExists,
                "Snapshot with this ID already exists: " + snapshot.id);
        }
    }

    m_snapshots.push_back(snapshot);

    // re-sort
    std::sort(m_snapshots.begin(), m_snapshots.end(),
        [](const Snapshot& a, const Snapshot& b) {
            return a.timestamp > b.timestamp;
        });

    return Result<void>::ok();
}

std::optional<Snapshot> VersionDatabase::getSnapshot(const std::string& snapshotId) const {
    for (const auto& snapshot : m_snapshots) {
        if (snapshot.id == snapshotId) {
            return snapshot;
        }
    }
    return std::nullopt;
}

std::vector<Snapshot> VersionDatabase::getAllSnapshots() const {
    return m_snapshots;
}

std::optional<Snapshot> VersionDatabase::getLatestSnapshot() const {
    if (m_snapshots.empty()) {
        return std::nullopt;
    }
    return m_snapshots.front();  // already sorted with newest first
}

std::vector<FileInfo> VersionDatabase::getFileHistory(const fs::path& filePath) const {
    std::vector<FileInfo> history;

    std::string pathStr = utils::sanitizePath(filePath);

    for (const auto& snapshot : m_snapshots) {
        for (const auto& file : snapshot.files) {
            if (utils::sanitizePath(file.path) == pathStr) {
                history.push_back(file);
            }
        }
    }

    return history;
}

std::vector<Snapshot> VersionDatabase::getSnapshotsContainingFile(
    const fs::path& filePath) const
{
    std::vector<Snapshot> result;
    std::string pathStr = utils::sanitizePath(filePath);

    for (const auto& snapshot : m_snapshots) {
        for (const auto& file : snapshot.files) {
            if (utils::sanitizePath(file.path) == pathStr) {
                result.push_back(snapshot);
                break;
            }
        }
    }

    return result;
}

Result<void> VersionDatabase::deleteSnapshot(const std::string& snapshotId) {
    auto it = std::find_if(m_snapshots.begin(), m_snapshots.end(),
        [&snapshotId](const Snapshot& s) { return s.id == snapshotId; });

    if (it == m_snapshots.end()) {
        return Result<void>::error(Status::NotFound,
            "Snapshot not found: " + snapshotId);
    }

    m_snapshots.erase(it);

    return Result<void>::ok();
}

VersionDatabase::Stats VersionDatabase::getStats() const {
    Stats stats{};

    stats.totalSnapshots = m_snapshots.size();

    if (m_snapshots.empty()) {
        return stats;
    }

    // find oldest and newest
    stats.newestSnapshot = m_snapshots.front().timestamp;
    stats.oldestSnapshot = m_snapshots.back().timestamp;

    // count unique files and total size
    std::unordered_set<std::string> uniqueHashes;

    for (const auto& snapshot : m_snapshots) {
        stats.totalSize += snapshot.totalSize;
        stats.totalFiles += snapshot.files.size();

        for (const auto& file : snapshot.files) {
            uniqueHashes.insert(file.hash);
        }
    }

    stats.uniqueFiles = uniqueHashes.size();

    return stats;
}

Result<void> VersionDatabase::pruneOldSnapshots(size_t keepCount) {
    if (m_snapshots.size() <= keepCount) {
        return Result<void>::ok();  // nothing to prune
    }

    size_t toRemove = m_snapshots.size() - keepCount;

    // remove oldest snapshots (they're at the end since we sort newest first)
    m_snapshots.erase(
        m_snapshots.end() - toRemove,
        m_snapshots.end()
    );

    LOG_INFO("Pruned " + std::to_string(toRemove) + " old snapshots");

    return Result<void>::ok();
}

std::unordered_map<std::string, std::vector<fs::path>>
VersionDatabase::findDuplicates() const {
    std::unordered_map<std::string, std::vector<fs::path>> duplicates;

    // group files by hash
    for (const auto& snapshot : m_snapshots) {
        for (const auto& file : snapshot.files) {
            duplicates[file.hash].push_back(file.path);
        }
    }

    // remove non-duplicates
    auto it = duplicates.begin();
    while (it != duplicates.end()) {
        if (it->second.size() <= 1) {
            it = duplicates.erase(it);
        } else {
            ++it;
        }
    }

    return duplicates;
}

void VersionDatabase::serializeSnapshot(const Snapshot& snapshot, json& j) const {
    j["id"] = snapshot.id;
    j["timestamp"] = snapshot.timestamp.time_since_epoch().count();
    j["message"] = snapshot.message;
    j["totalSize"] = snapshot.totalSize;

    j["files"] = json::array();
    for (const auto& file : snapshot.files) {
        json fileJson;
        serializeFileInfo(file, fileJson);
        j["files"].push_back(fileJson);
    }
}

Snapshot VersionDatabase::deserializeSnapshot(const json& j) const {
    Snapshot snapshot;

    snapshot.id = j.value("id", "");

    if (j.contains("timestamp")) {
        auto count = j["timestamp"].get<int64_t>();
        snapshot.timestamp = TimePoint(std::chrono::system_clock::duration(count));
    }

    snapshot.message = j.value("message", "");
    snapshot.totalSize = j.value("totalSize", 0);

    if (j.contains("files") && j["files"].is_array()) {
        for (const auto& fileJson : j["files"]) {
            FileInfo file = deserializeFileInfo(fileJson);
            snapshot.files.push_back(file);
        }
    }

    return snapshot;
}

void VersionDatabase::serializeFileInfo(const FileInfo& info, json& j) const {
    j["path"] = utils::sanitizePath(info.path);
    j["hash"] = info.hash;
    j["size"] = info.size;
    j["lastModified"] = info.lastModified.time_since_epoch().count();
    j["isTracked"] = info.isTracked;
}

FileInfo VersionDatabase::deserializeFileInfo(const json& j) const {
    FileInfo info;

    info.path = fs::path(j.value("path", ""));
    info.hash = j.value("hash", "");
    info.size = j.value("size", 0);

    if (j.contains("lastModified")) {
        auto count = j["lastModified"].get<int64_t>();
        info.lastModified = TimePoint(
            std::chrono::system_clock::duration(count));
    }

    info.isTracked = j.value("isTracked", true);

    return info;
}

} // namespace sentinel
