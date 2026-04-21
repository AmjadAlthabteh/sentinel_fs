#include "FileScanner.h"
#include "Logger.h"
#include "utils/helpers.h"
#include <thread>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <unordered_map>

namespace sentinel {

FileScanner::FileScanner() {}

Result<std::vector<FileInfo>> FileScanner::scanDirectory(
    const fs::path& rootPath,
    const Config& config,
    ScanProgressCallback progressCallback)
{
    if (!fs::exists(rootPath)) {
        return Result<std::vector<FileInfo>>::error(Status::NotFound,
            "Path does not exist: " + rootPath.string());
    }

    if (!fs::is_directory(rootPath)) {
        return Result<std::vector<FileInfo>>::error(Status::InvalidPath,
            "Path is not a directory: " + rootPath.string());
    }

    try {
        LOG_INFO("Scanning directory: " + rootPath.string());

        // first, recursively gather all file paths
        std::vector<fs::path> filePaths;
        walkDirectory(rootPath, config, filePaths);

        LOG_INFO("Found " + std::to_string(filePaths.size()) + " files to process");

        // now process them in parallel with hashing
        std::vector<FileInfo> results;
        results.reserve(filePaths.size());

        processFilesParallel(filePaths, results, config.threadCount, progressCallback);

        LOG_SUCCESS("Scan complete: " + std::to_string(results.size()) + " files");

        return Result<std::vector<FileInfo>>::ok(results);

    } catch (const std::exception& e) {
        return Result<std::vector<FileInfo>>::error(Status::Error,
            "Scan failed: " + std::string(e.what()));
    }
}

Result<std::vector<FileInfo>> FileScanner::scanMultipleDirectories(
    const std::vector<fs::path>& paths,
    const Config& config,
    ScanProgressCallback progressCallback)
{
    std::vector<FileInfo> allFiles;

    for (const auto& path : paths) {
        auto result = scanDirectory(path, config, progressCallback);
        if (result.isOk()) {
            auto& files = result.value.value();
            allFiles.insert(allFiles.end(), files.begin(), files.end());
        } else {
            LOG_WARN("Failed to scan " + path.string() + ": " + result.errorMessage);
        }
    }

    return Result<std::vector<FileInfo>>::ok(allFiles);
}

Result<std::vector<FileInfo>> FileScanner::quickScan(
    const fs::path& rootPath,
    const Config& config)
{
    // quick scan skips hashing, only gets metadata
    // much faster for detecting if something changed

    if (!fs::exists(rootPath)) {
        return Result<std::vector<FileInfo>>::error(Status::NotFound,
            "Path does not exist: " + rootPath.string());
    }

    try {
        std::vector<FileInfo> results;
        std::vector<fs::path> filePaths;

        walkDirectory(rootPath, config, filePaths);

        for (const auto& path : filePaths) {
            if (!shouldProcess(path, config)) continue;

            FileInfo info;
            info.path = path;
            info.size = fs::file_size(path);
            info.lastModified = fs::last_write_time(path);
            info.isTracked = true;
            // leave hash empty for quick scan

            results.push_back(info);
        }

        return Result<std::vector<FileInfo>>::ok(results);

    } catch (const std::exception& e) {
        return Result<std::vector<FileInfo>>::error(Status::Error,
            "Quick scan failed: " + std::string(e.what()));
    }
}

std::vector<FileDiff> FileScanner::detectChanges(
    const std::vector<FileInfo>& oldFiles,
    const std::vector<FileInfo>& newFiles)
{
    std::vector<FileDiff> changes;

    // create maps for faster lookup
    std::unordered_map<std::string, FileInfo> oldMap;
    std::unordered_map<std::string, FileInfo> newMap;

    for (const auto& file : oldFiles) {
        oldMap[file.path.string()] = file;
    }

    for (const auto& file : newFiles) {
        newMap[file.path.string()] = file;
    }

    // detect added and modified files
    for (const auto& [path, newInfo] : newMap) {
        FileDiff diff;
        diff.path = newInfo.path;

        auto oldIt = oldMap.find(path);
        if (oldIt == oldMap.end()) {
            // file is new
            diff.changeType = ChangeType::Added;
            diff.newHash = newInfo.hash;
            diff.newSize = newInfo.size;
        } else {
            // file exists in both, check if modified
            const auto& oldInfo = oldIt->second;

            if (oldInfo.hash != newInfo.hash) {
                diff.changeType = ChangeType::Modified;
                diff.oldHash = oldInfo.hash;
                diff.newHash = newInfo.hash;
                diff.oldSize = oldInfo.size;
                diff.newSize = newInfo.size;
            } else {
                diff.changeType = ChangeType::Unchanged;
                diff.oldHash = oldInfo.hash;
                diff.newHash = newInfo.hash;
                diff.oldSize = oldInfo.size;
                diff.newSize = newInfo.size;
            }
        }

        changes.push_back(diff);
    }

    // detect deleted files
    for (const auto& [path, oldInfo] : oldMap) {
        if (newMap.find(path) == newMap.end()) {
            FileDiff diff;
            diff.path = oldInfo.path;
            diff.changeType = ChangeType::Deleted;
            diff.oldHash = oldInfo.hash;
            diff.oldSize = oldInfo.size;
            changes.push_back(diff);
        }
    }

    return changes;
}

uintmax_t FileScanner::calculateTotalSize(const fs::path& rootPath, const Config& config) {
    uintmax_t totalSize = 0;

    try {
        std::vector<fs::path> filePaths;
        walkDirectory(rootPath, config, filePaths);

        for (const auto& path : filePaths) {
            if (fs::exists(path) && fs::is_regular_file(path)) {
                totalSize += fs::file_size(path);
            }
        }
    } catch (const std::exception& e) {
        LOG_ERROR("Error calculating size: " + std::string(e.what()));
    }

    return totalSize;
}

std::optional<FileInfo> FileScanner::scanFile(const fs::path& filePath) {
    try {
        if (!fs::exists(filePath) || !fs::is_regular_file(filePath)) {
            return std::nullopt;
        }

        FileInfo info;
        info.path = filePath;
        info.size = fs::file_size(filePath);
        info.lastModified = fs::last_write_time(filePath);
        info.isTracked = true;

        // compute hash
        auto hash = m_hasher.hashFile(filePath);
        if (hash.has_value()) {
            info.hash = hash.value();
        } else {
            LOG_WARN("Failed to hash: " + filePath.string());
            return std::nullopt;
        }

        return info;

    } catch (const std::exception& e) {
        LOG_ERROR("Error scanning file " + filePath.string() + ": " + e.what());
        return std::nullopt;
    }
}

void FileScanner::walkDirectory(
    const fs::path& rootPath,
    const Config& config,
    std::vector<fs::path>& outFiles)
{
    try {
        // use recursive directory iterator
        for (const auto& entry : fs::recursive_directory_iterator(
                rootPath,
                fs::directory_options::skip_permission_denied))
        {
            if (!entry.is_regular_file()) continue;

            const auto& path = entry.path();

            // check if we should ignore this file
            if (m_configManager.shouldIgnore(path, config)) {
                continue;
            }

            // check file size
            if (entry.file_size() > config.maxFileSize) {
                LOG_DEBUG("Skipping large file: " + path.string());
                continue;
            }

            outFiles.push_back(path);
        }

    } catch (const std::exception& e) {
        LOG_WARN("Error walking directory: " + std::string(e.what()));
    }
}

bool FileScanner::shouldProcess(const fs::path& path, const Config& config) const {
    // basic checks
    if (!fs::exists(path)) return false;
    if (!fs::is_regular_file(path)) return false;

    // check if ignored
    if (m_configManager.shouldIgnore(path, config)) {
        return false;
    }

    // check size
    try {
        if (fs::file_size(path) > config.maxFileSize) {
            return false;
        }
    } catch (...) {
        return false;
    }

    return true;
}

void FileScanner::processFilesParallel(
    const std::vector<fs::path>& files,
    std::vector<FileInfo>& outResults,
    int threadCount,
    ScanProgressCallback progressCallback)
{
    // thread-safe counters and storage
    std::mutex resultsMutex;
    std::atomic<size_t> filesProcessed{0};
    size_t totalFiles = files.size();

    // lambda for worker threads
    auto worker = [&](size_t startIdx, size_t endIdx) {
        for (size_t i = startIdx; i < endIdx && i < files.size(); i++) {
            auto fileInfo = scanFile(files[i]);

            if (fileInfo.has_value()) {
                std::lock_guard<std::mutex> lock(resultsMutex);
                outResults.push_back(fileInfo.value());
            }

            // update progress
            size_t processed = ++filesProcessed;

            if (progressCallback && processed % 10 == 0) {
                progressCallback(processed, totalFiles);
            }
        }
    };

    // split work among threads
    std::vector<std::thread> threads;
    size_t filesPerThread = (files.size() + threadCount - 1) / threadCount;

    for (int t = 0; t < threadCount; t++) {
        size_t startIdx = t * filesPerThread;
        size_t endIdx = std::min(startIdx + filesPerThread, files.size());

        if (startIdx < files.size()) {
            threads.emplace_back(worker, startIdx, endIdx);
        }
    }

    // wait for all threads to complete
    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }

    // final progress callback
    if (progressCallback) {
        progressCallback(totalFiles, totalFiles);
    }
}

} // namespace sentinel
