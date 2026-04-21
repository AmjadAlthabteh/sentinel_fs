#include "SnapshotManager.h"
#include "utils/constants.h"
#include "utils/helpers.h"
#include "Logger.h"
#include <fstream>
#include <zlib.h>

namespace sentinel {

SnapshotManager::SnapshotManager() {}

Result<Snapshot> SnapshotManager::createSnapshot(
    const fs::path& rootPath,
    const Config& config,
    const std::string& message)
{
    LOG_INFO("Creating new snapshot...");

    try {
        Snapshot snapshot;
        snapshot.id = utils::generateSnapshotId();
        snapshot.timestamp = std::chrono::system_clock::now();
        snapshot.message = message.empty() ? "Snapshot created" : message;

        // scan all tracked paths
        auto scanResult = m_scanner.scanMultipleDirectories(
            config.trackedPaths,
            config,
            [](size_t current, size_t total) {
                Logger::getInstance().progress("Scanning files", current, total);
            }
        );

        if (scanResult.isError()) {
            return Result<Snapshot>::error(scanResult.status, scanResult.errorMessage);
        }

        snapshot.files = scanResult.value.value();

        // calculate total size
        snapshot.totalSize = 0;
        for (const auto& file : snapshot.files) {
            snapshot.totalSize += file.size;
        }

        LOG_SUCCESS("Snapshot created with " +
                   std::to_string(snapshot.files.size()) + " files (" +
                   utils::formatBytes(snapshot.totalSize) + ")");

        return Result<Snapshot>::ok(snapshot);

    } catch (const std::exception& e) {
        return Result<Snapshot>::error(Status::Error,
            "Failed to create snapshot: " + std::string(e.what()));
    }
}

Result<void> SnapshotManager::saveSnapshot(
    const fs::path& rootPath,
    const Snapshot& snapshot,
    const Config& config)
{
    LOG_INFO("Saving snapshot " + snapshot.id + "...");

    try {
        fs::path snapshotDir = getSnapshotDirectory(rootPath, snapshot.id);

        // create snapshot directory
        if (!utils::ensureDirectoryExists(snapshotDir)) {
            return Result<void>::error(Status::Error,
                "Failed to create snapshot directory");
        }

        size_t filesSaved = 0;
        size_t filesSkipped = 0;  // already exist due to deduplication

        // save each file
        for (const auto& fileInfo : snapshot.files) {
            // check if file already exists in storage (deduplication)
            if (config.enableDeduplication) {
                fs::path hashedPath = getHashedStoragePath(rootPath, fileInfo.hash);

                if (fs::exists(hashedPath)) {
                    filesSkipped++;
                    continue;  // file already stored, skip it
                }

                // store using hash-based path
                auto result = storeFile(fileInfo.path, hashedPath, config.enableCompression);
                if (result.isError()) {
                    LOG_WARN("Failed to save file: " + fileInfo.path.string());
                } else {
                    filesSaved++;
                }

            } else {
                // store in snapshot-specific directory
                fs::path destPath = getSnapshotFilePath(rootPath, snapshot.id, fileInfo.path);

                // ensure parent directory exists
                utils::ensureDirectoryExists(destPath.parent_path());

                auto result = storeFile(fileInfo.path, destPath, config.enableCompression);
                if (result.isError()) {
                    LOG_WARN("Failed to save file: " + fileInfo.path.string());
                } else {
                    filesSaved++;
                }
            }

            // progress feedback
            if ((filesSaved + filesSkipped) % 50 == 0) {
                Logger::getInstance().progress("Saving files",
                    filesSaved + filesSkipped, snapshot.files.size());
            }
        }

        Logger::getInstance().progress("Saving files",
            snapshot.files.size(), snapshot.files.size());

        LOG_SUCCESS("Saved " + std::to_string(filesSaved) + " files");

        if (filesSkipped > 0) {
            LOG_INFO("Skipped " + std::to_string(filesSkipped) +
                    " files (already in storage via deduplication)");
        }

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to save snapshot: " + std::string(e.what()));
    }
}

Result<Snapshot> SnapshotManager::loadSnapshot(
    const fs::path& rootPath,
    const std::string& snapshotId)
{
    // this would load from the version database
    // actual implementation depends on how you structure storage
    LOG_INFO("Loading snapshot " + snapshotId);

    // placeholder - in real implementation, this would reconstruct
    // the snapshot from stored data
    return Result<Snapshot>::error(Status::Error, "Not implemented");
}

Result<void> SnapshotManager::deleteSnapshot(
    const fs::path& rootPath,
    const std::string& snapshotId)
{
    try {
        fs::path snapshotDir = getSnapshotDirectory(rootPath, snapshotId);

        if (fs::exists(snapshotDir)) {
            fs::remove_all(snapshotDir);
            LOG_SUCCESS("Deleted snapshot " + snapshotId);
        }

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to delete snapshot: " + std::string(e.what()));
    }
}

fs::path SnapshotManager::getSnapshotDirectory(const fs::path& rootPath,
                                               const std::string& snapshotId) const
{
    return rootPath / SNAPSHOTS_DIR / snapshotId;
}

fs::path SnapshotManager::getSnapshotFilePath(const fs::path& rootPath,
                                              const std::string& snapshotId,
                                              const fs::path& originalPath) const
{
    // create a safe filename from the original path
    std::string safeName = utils::sanitizePath(originalPath);

    // replace directory separators with underscores
    std::replace(safeName.begin(), safeName.end(), '/', '_');
    std::replace(safeName.begin(), safeName.end(), ':', '_');

    return getSnapshotDirectory(rootPath, snapshotId) / safeName;
}

bool SnapshotManager::fileExistsInStorage(const fs::path& rootPath,
                                         const std::string& hash) const
{
    fs::path hashedPath = getHashedStoragePath(rootPath, hash);
    return fs::exists(hashedPath);
}

SnapshotManager::DeduplicationStats
SnapshotManager::getDeduplicationStats(const fs::path& rootPath) const
{
    DeduplicationStats stats{};

    // this would analyze the storage to calculate deduplication benefits
    // placeholder implementation

    return stats;
}

std::vector<char> SnapshotManager::compressFile(const fs::path& filePath) {
    std::vector<char> result;

    try {
        // read entire file
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) {
            LOG_ERROR("Failed to open file for compression: " + filePath.string());
            return result;
        }

        std::vector<char> fileData(
            (std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>()
        );
        file.close();

        if (fileData.empty()) {
            return result;
        }

        // compress using zlib
        uLongf compressedSize = compressBound(fileData.size());
        result.resize(compressedSize);

        int ret = compress2(
            reinterpret_cast<Bytef*>(result.data()),
            &compressedSize,
            reinterpret_cast<const Bytef*>(fileData.data()),
            fileData.size(),
            COMPRESSION_LEVEL
        );

        if (ret == Z_OK) {
            result.resize(compressedSize);
        } else {
            LOG_ERROR("Compression failed for: " + filePath.string());
            result.clear();
        }

    } catch (const std::exception& e) {
        LOG_ERROR("Error compressing file: " + std::string(e.what()));
        result.clear();
    }

    return result;
}

Result<void> SnapshotManager::decompressToFile(
    const std::vector<char>& compressedData,
    const fs::path& outputPath)
{
    try {
        // estimate uncompressed size (we'll expand if needed)
        uLongf uncompressedSize = compressedData.size() * 4;
        std::vector<char> uncompressedData(uncompressedSize);

        int ret = uncompress(
            reinterpret_cast<Bytef*>(uncompressedData.data()),
            &uncompressedSize,
            reinterpret_cast<const Bytef*>(compressedData.data()),
            compressedData.size()
        );

        if (ret != Z_OK) {
            return Result<void>::error(Status::Error,
                "Decompression failed: " + std::to_string(ret));
        }

        uncompressedData.resize(uncompressedSize);

        // write to file
        std::ofstream file(outputPath, std::ios::binary);
        if (!file.is_open()) {
            return Result<void>::error(Status::Error,
                "Failed to open output file: " + outputPath.string());
        }

        file.write(uncompressedData.data(), uncompressedData.size());
        file.close();

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Decompression error: " + std::string(e.what()));
    }
}

Result<void> SnapshotManager::storeFile(const fs::path& sourceFile,
                                       const fs::path& destFile,
                                       bool compress)
{
    try {
        if (!fs::exists(sourceFile)) {
            return Result<void>::error(Status::NotFound,
                "Source file not found: " + sourceFile.string());
        }

        // ensure destination directory exists
        utils::ensureDirectoryExists(destFile.parent_path());

        if (compress) {
            // compress and save
            auto compressedData = compressFile(sourceFile);

            if (compressedData.empty()) {
                // compression failed, fall back to direct copy
                fs::copy_file(sourceFile, destFile,
                    fs::copy_options::overwrite_existing);
            } else {
                // save compressed data
                std::ofstream file(destFile, std::ios::binary);
                if (!file.is_open()) {
                    return Result<void>::error(Status::Error,
                        "Failed to open destination file");
                }

                file.write(compressedData.data(), compressedData.size());
                file.close();
            }
        } else {
            // direct copy
            fs::copy_file(sourceFile, destFile,
                fs::copy_options::overwrite_existing);
        }

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to store file: " + std::string(e.what()));
    }
}

fs::path SnapshotManager::getHashedStoragePath(const fs::path& rootPath,
                                               const std::string& hash) const
{
    // store files in subdirectories based on first 2 chars of hash
    // e.g., hash "abc123..." goes to .sentinel/snapshots/ab/abc123...
    // this prevents too many files in one directory

    if (hash.length() < 2) {
        return rootPath / SNAPSHOTS_DIR / "shared" / hash;
    }

    std::string subdir = hash.substr(0, 2);
    return rootPath / SNAPSHOTS_DIR / "shared" / subdir / hash;
}

} // namespace sentinel
