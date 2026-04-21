#pragma once

#include <string>
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <algorithm>

namespace sentinel {
namespace utils {

namespace fs = std::filesystem;

// convert a timepoint to a human-readable string
inline std::string timeToString(const std::chrono::system_clock::time_point& tp) {
    auto time = std::chrono::system_clock::to_time_t(tp);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

// generate a unique id based on current timestamp
inline std::string generateSnapshotId() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
    return "snapshot_" + std::to_string(ms);
}

// convert bytes to human-readable format (e.g., "1.5 MB")
inline std::string formatBytes(uintmax_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unitIndex = 0;
    double size = static_cast<double>(bytes);

    while (size >= 1024.0 && unitIndex < 4) {
        size /= 1024.0;
        unitIndex++;
    }

    std::stringstream ss;
    ss << std::fixed << std::setprecision(2) << size << " " << units[unitIndex];
    return ss.str();
}

// check if a path matches any of the ignore patterns
inline bool matchesPattern(const fs::path& path, const std::string& pattern) {
    std::string pathStr = path.string();
    std::string patternStr = pattern;

    // convert to lowercase for case-insensitive matching on windows
    std::transform(pathStr.begin(), pathStr.end(), pathStr.begin(), ::tolower);
    std::transform(patternStr.begin(), patternStr.end(), patternStr.begin(), ::tolower);

    // simple wildcard matching
    if (patternStr.find('*') != std::string::npos) {
        // replace * with .* for regex-style matching
        size_t pos = 0;
        while ((pos = patternStr.find('*', pos)) != std::string::npos) {
            patternStr.replace(pos, 1, "");
            pos++;
        }
        return pathStr.find(patternStr) != std::string::npos;
    }

    // exact match or substring match
    return pathStr.find(patternStr) != std::string::npos;
}

// check if path should be ignored based on patterns
inline bool shouldIgnore(const fs::path& path,
                        const std::vector<std::string>& patterns) {
    std::string pathStr = path.string();

    for (const auto& pattern : patterns) {
        if (matchesPattern(path, pattern)) {
            return true;
        }
    }
    return false;
}

// ensure a directory exists, create if it doesn't
inline bool ensureDirectoryExists(const fs::path& path) {
    try {
        if (!fs::exists(path)) {
            fs::create_directories(path);
        }
        return true;
    } catch (...) {
        return false;
    }
}

// get relative path from a base path
inline fs::path getRelativePath(const fs::path& path, const fs::path& base) {
    try {
        return fs::relative(path, base);
    } catch (...) {
        return path;
    }
}

// calculate percentage (with division by zero protection)
inline double calculatePercentage(size_t current, size_t total) {
    if (total == 0) return 0.0;
    return (static_cast<double>(current) / static_cast<double>(total)) * 100.0;
}

// sanitize a path for safe storage
inline std::string sanitizePath(const fs::path& path) {
    std::string result = path.string();
    // replace backslashes with forward slashes for cross-platform compatibility
    std::replace(result.begin(), result.end(), '\\', '/');
    return result;
}

// truncate string to max length with ellipsis
inline std::string truncate(const std::string& str, size_t maxLen) {
    if (str.length() <= maxLen) return str;
    return str.substr(0, maxLen - 3) + "...";
}

} // namespace utils
} // namespace sentinel
