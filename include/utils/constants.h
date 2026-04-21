#pragma once

#include <string>

namespace sentinel {

// where we store all our versioned data
constexpr const char* SENTINEL_DIR = ".sentinel";
constexpr const char* SNAPSHOTS_DIR = ".sentinel/snapshots";
constexpr const char* METADATA_FILE = ".sentinel/metadata.json";
constexpr const char* CONFIG_FILE = ".sentinel/config.json";
constexpr const char* IGNORE_FILE = ".sentinelignore";

// version info for the tool itself
constexpr const char* VERSION = "1.0.0";
constexpr const char* APP_NAME = "SentinelFS";

// file size limits (100MB per file for now, adjustable)
constexpr size_t MAX_FILE_SIZE = 100 * 1024 * 1024;

// compression level for zlib (0-9, where 9 = max compression)
constexpr int COMPRESSION_LEVEL = 6;

// how many threads to use for parallel scanning
constexpr int DEFAULT_THREAD_COUNT = 4;

// hash algorithm identifier
constexpr const char* HASH_ALGORITHM = "SHA256";

// default patterns to ignore (can be overridden in .sentinelignore)
inline const std::vector<std::string> DEFAULT_IGNORE_PATTERNS = {
    ".git",
    ".sentinel",
    "node_modules",
    "__pycache__",
    "*.tmp",
    "*.log",
    ".DS_Store",
    "Thumbs.db"
};

} // namespace sentinel
