#include "RestoreEngine.h"
#include "Logger.h"
#include "utils/helpers.h"
#include "utils/constants.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace sentinel {

RestoreEngine::RestoreEngine() {}

Result<void> RestoreEngine::restoreFile(
    const fs::path& rootPath,
    const fs::path& filePath,
    const std::string& snapshotId,
    bool createBackup)
{
    LOG_INFO("Restoring " + filePath.string() + " from snapshot " + snapshotId);

    try {
        // load database to find the file info
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return Result<void>::error(loadResult.status, loadResult.errorMessage);
        }

        // get the snapshot
        auto snapshot = m_database.getSnapshot(snapshotId);
        if (!snapshot.has_value()) {
            return Result<void>::error(Status::NotFound,
                "Snapshot not found: " + snapshotId);
        }

        // find the file in the snapshot
        std::string targetPath = utils::sanitizePath(filePath);
        FileInfo* fileInfo = nullptr;

        for (auto& file : snapshot.value().files) {
            if (utils::sanitizePath(file.path) == targetPath) {
                fileInfo = &file;
                break;
            }
        }

        if (!fileInfo) {
            return Result<void>::error(Status::NotFound,
                "File not found in snapshot: " + filePath.string());
        }

        // backup current file if it exists
        if (createBackup && fs::exists(filePath)) {
            auto backupResult = backupFile(filePath);
            if (backupResult.isError()) {
                LOG_WARN("Failed to create backup: " + backupResult.errorMessage);
            }
        }

        // get stored file path
        auto storedPath = getStoredFilePath(rootPath, filePath,
                                           snapshotId, fileInfo->hash);

        if (storedPath.isError()) {
            return Result<void>::error(storedPath.status, storedPath.errorMessage);
        }

        // copy from storage
        auto copyResult = copyFromStorage(storedPath.value.value(), filePath, true);

        if (copyResult.isOk()) {
            LOG_SUCCESS("Restored " + filePath.string());
        }

        return copyResult;

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Restore failed: " + std::string(e.what()));
    }
}

Result<void> RestoreEngine::restoreSnapshot(
    const fs::path& rootPath,
    const std::string& snapshotId,
    bool createBackup)
{
    LOG_INFO("Restoring entire snapshot " + snapshotId);

    try {
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return loadResult;
        }

        auto snapshot = m_database.getSnapshot(snapshotId);
        if (!snapshot.has_value()) {
            return Result<void>::error(Status::NotFound,
                "Snapshot not found: " + snapshotId);
        }

        size_t filesRestored = 0;
        size_t filesFailed = 0;

        for (const auto& file : snapshot.value().files) {
            auto result = restoreFile(rootPath, file.path, snapshotId, createBackup);

            if (result.isOk()) {
                filesRestored++;
            } else {
                filesFailed++;
                LOG_WARN("Failed to restore: " + file.path.string());
            }

            // progress
            if ((filesRestored + filesFailed) % 10 == 0) {
                Logger::getInstance().progress("Restoring files",
                    filesRestored + filesFailed, snapshot.value().files.size());
            }
        }

        Logger::getInstance().progress("Restoring files",
            snapshot.value().files.size(), snapshot.value().files.size());

        LOG_SUCCESS("Restored " + std::to_string(filesRestored) + " files");

        if (filesFailed > 0) {
            LOG_WARN("Failed to restore " + std::to_string(filesFailed) + " files");
        }

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Snapshot restore failed: " + std::string(e.what()));
    }
}

Result<void> RestoreEngine::restoreFileTo(
    const fs::path& rootPath,
    const fs::path& filePath,
    const std::string& snapshotId,
    const fs::path& outputPath)
{
    // similar to restoreFile but doesn't backup and uses custom output path
    try {
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return loadResult;
        }

        auto snapshot = m_database.getSnapshot(snapshotId);
        if (!snapshot.has_value()) {
            return Result<void>::error(Status::NotFound,
                "Snapshot not found: " + snapshotId);
        }

        std::string targetPath = utils::sanitizePath(filePath);
        FileInfo* fileInfo = nullptr;

        for (auto& file : snapshot.value().files) {
            if (utils::sanitizePath(file.path) == targetPath) {
                fileInfo = &file;
                break;
            }
        }

        if (!fileInfo) {
            return Result<void>::error(Status::NotFound,
                "File not found in snapshot");
        }

        auto storedPath = getStoredFilePath(rootPath, filePath,
                                           snapshotId, fileInfo->hash);

        if (storedPath.isError()) {
            return Result<void>::error(storedPath.status, storedPath.errorMessage);
        }

        return copyFromStorage(storedPath.value.value(), outputPath, true);

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Restore failed: " + std::string(e.what()));
    }
}

Result<std::vector<RestoreEngine::DiffLine>> RestoreEngine::diff(
    const fs::path& rootPath,
    const fs::path& filePath,
    const std::string& snapshotId)
{
    try {
        // get the old version from snapshot
        fs::path tempPath = fs::temp_directory_path() / "sentinel_temp_diff";

        auto restoreResult = restoreFileTo(rootPath, filePath, snapshotId, tempPath);

        if (restoreResult.isError()) {
            return Result<std::vector<DiffLine>>::error(
                restoreResult.status, restoreResult.errorMessage);
        }

        // read both files
        auto oldLines = readFileLines(tempPath);
        auto newLines = readFileLines(filePath);

        // compute diff
        auto diffLines = computeLineDiff(oldLines, newLines);

        // cleanup temp file
        fs::remove(tempPath);

        return Result<std::vector<DiffLine>>::ok(diffLines);

    } catch (const std::exception& e) {
        return Result<std::vector<DiffLine>>::error(Status::Error,
            "Diff failed: " + std::string(e.what()));
    }
}

Result<std::vector<FileDiff>> RestoreEngine::diffSnapshots(
    const fs::path& rootPath,
    const std::string& snapshotId1,
    const std::string& snapshotId2)
{
    try {
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return Result<std::vector<FileDiff>>::error(
                loadResult.status, loadResult.errorMessage);
        }

        auto snapshot1 = m_database.getSnapshot(snapshotId1);
        auto snapshot2 = m_database.getSnapshot(snapshotId2);

        if (!snapshot1.has_value() || !snapshot2.has_value()) {
            return Result<std::vector<FileDiff>>::error(Status::NotFound,
                "One or both snapshots not found");
        }

        // use FileScanner to detect changes
        FileScanner scanner;
        auto diffs = scanner.detectChanges(snapshot1.value().files,
                                          snapshot2.value().files);

        return Result<std::vector<FileDiff>>::ok(diffs);

    } catch (const std::exception& e) {
        return Result<std::vector<FileDiff>>::error(Status::Error,
            "Snapshot diff failed: " + std::string(e.what()));
    }
}

Result<std::vector<RestoreEngine::FileVersion>> RestoreEngine::listVersions(
    const fs::path& rootPath,
    const fs::path& filePath)
{
    try {
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return Result<std::vector<FileVersion>>::error(
                loadResult.status, loadResult.errorMessage);
        }

        auto history = m_database.getFileHistory(filePath);

        std::vector<FileVersion> versions;
        auto snapshots = m_database.getSnapshotsContainingFile(filePath);

        for (const auto& snapshot : snapshots) {
            for (const auto& file : snapshot.files) {
                if (utils::sanitizePath(file.path) == utils::sanitizePath(filePath)) {
                    FileVersion version;
                    version.snapshotId = snapshot.id;
                    version.timestamp = snapshot.timestamp;
                    version.hash = file.hash;
                    version.size = file.size;
                    version.message = snapshot.message;
                    versions.push_back(version);
                    break;
                }
            }
        }

        return Result<std::vector<FileVersion>>::ok(versions);

    } catch (const std::exception& e) {
        return Result<std::vector<FileVersion>>::error(Status::Error,
            "Failed to list versions: " + std::string(e.what()));
    }
}

Result<RestoreEngine::RestorePreview> RestoreEngine::previewRestore(
    const fs::path& rootPath,
    const std::string& snapshotId)
{
    try {
        auto loadResult = m_database.load(rootPath);
        if (loadResult.isError()) {
            return Result<RestorePreview>::error(
                loadResult.status, loadResult.errorMessage);
        }

        auto snapshot = m_database.getSnapshot(snapshotId);
        if (!snapshot.has_value()) {
            return Result<RestorePreview>::error(Status::NotFound,
                "Snapshot not found");
        }

        RestorePreview preview;
        preview.totalFiles = snapshot.value().files.size();
        preview.totalSize = snapshot.value().totalSize;

        for (const auto& file : snapshot.value().files) {
            preview.filesToRestore.push_back(file.path);

            if (fs::exists(file.path)) {
                preview.filesToOverwrite.push_back(file.path);
            }
        }

        return Result<RestorePreview>::ok(preview);

    } catch (const std::exception& e) {
        return Result<RestorePreview>::error(Status::Error,
            "Preview failed: " + std::string(e.what()));
    }
}

Result<void> RestoreEngine::backupFile(const fs::path& filePath) {
    try {
        fs::path backupPath = filePath.string() + ".backup";

        // if backup already exists, add timestamp
        if (fs::exists(backupPath)) {
            auto now = std::chrono::system_clock::now();
            auto timestamp = now.time_since_epoch().count();
            backupPath = filePath.string() + ".backup." + std::to_string(timestamp);
        }

        fs::copy_file(filePath, backupPath);
        LOG_INFO("Created backup: " + backupPath.string());

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Backup failed: " + std::string(e.what()));
    }
}

Result<fs::path> RestoreEngine::getStoredFilePath(
    const fs::path& rootPath,
    const fs::path& originalPath,
    const std::string& snapshotId,
    const std::string& hash)
{
    // try hash-based storage first (deduplication)
    fs::path hashedPath = m_snapshotManager.getHashedStoragePath(rootPath, hash);

    if (fs::exists(hashedPath)) {
        return Result<fs::path>::ok(hashedPath);
    }

    // fallback to snapshot-specific storage
    fs::path snapshotPath = m_snapshotManager.getSnapshotFilePath(
        rootPath, snapshotId, originalPath);

    if (fs::exists(snapshotPath)) {
        return Result<fs::path>::ok(snapshotPath);
    }

    return Result<fs::path>::error(Status::NotFound,
        "Stored file not found in either location");
}

Result<void> RestoreEngine::copyFromStorage(
    const fs::path& storagePath,
    const fs::path& destPath,
    bool isCompressed)
{
    try {
        // ensure destination directory exists
        utils::ensureDirectoryExists(destPath.parent_path());

        if (isCompressed) {
            // read compressed data
            std::ifstream file(storagePath, std::ios::binary);
            if (!file.is_open()) {
                return Result<void>::error(Status::Error,
                    "Failed to open stored file");
            }

            std::vector<char> compressedData(
                (std::istreambuf_iterator<char>(file)),
                std::istreambuf_iterator<char>()
            );
            file.close();

            // decompress (this is a simplification; in reality you'd check
            // if file is actually compressed)
            // for now, just copy directly
            fs::copy_file(storagePath, destPath,
                fs::copy_options::overwrite_existing);

        } else {
            // direct copy
            fs::copy_file(storagePath, destPath,
                fs::copy_options::overwrite_existing);
        }

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Copy from storage failed: " + std::string(e.what()));
    }
}

std::vector<RestoreEngine::DiffLine> RestoreEngine::computeLineDiff(
    const std::vector<std::string>& oldLines,
    const std::vector<std::string>& newLines)
{
    // simple diff algorithm (not optimal but good enough)
    // in production, you'd use a proper diff algorithm like Myers

    std::vector<DiffLine> result;

    size_t oldIdx = 0;
    size_t newIdx = 0;

    while (oldIdx < oldLines.size() || newIdx < newLines.size()) {
        if (oldIdx >= oldLines.size()) {
            // remaining lines are additions
            DiffLine line;
            line.type = DiffLine::Added;
            line.lineNumber = newIdx + 1;
            line.content = newLines[newIdx];
            result.push_back(line);
            newIdx++;
        }
        else if (newIdx >= newLines.size()) {
            // remaining lines are deletions
            DiffLine line;
            line.type = DiffLine::Removed;
            line.lineNumber = oldIdx + 1;
            line.content = oldLines[oldIdx];
            result.push_back(line);
            oldIdx++;
        }
        else if (oldLines[oldIdx] == newLines[newIdx]) {
            // lines match - context
            DiffLine line;
            line.type = DiffLine::Context;
            line.lineNumber = newIdx + 1;
            line.content = newLines[newIdx];
            result.push_back(line);
            oldIdx++;
            newIdx++;
        }
        else {
            // lines differ - mark as removed then added
            DiffLine removed;
            removed.type = DiffLine::Removed;
            removed.lineNumber = oldIdx + 1;
            removed.content = oldLines[oldIdx];
            result.push_back(removed);

            DiffLine added;
            added.type = DiffLine::Added;
            added.lineNumber = newIdx + 1;
            added.content = newLines[newIdx];
            result.push_back(added);

            oldIdx++;
            newIdx++;
        }
    }

    return result;
}

std::vector<std::string> RestoreEngine::readFileLines(const fs::path& filePath) {
    std::vector<std::string> lines;

    try {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            return lines;
        }

        std::string line;
        while (std::getline(file, line)) {
            lines.push_back(line);
        }

        file.close();

    } catch (const std::exception& e) {
        LOG_ERROR("Error reading file: " + std::string(e.what()));
    }

    return lines;
}

} // namespace sentinel
