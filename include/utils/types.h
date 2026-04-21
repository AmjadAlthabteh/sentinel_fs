#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <optional>
#include <filesystem>

namespace sentinel {

namespace fs = std::filesystem;
using TimePoint = std::chrono::system_clock::time_point;

// represents a single file at a point in time
struct FileInfo {
    fs::path path;              // full path to the file
    std::string hash;           // sha256 hash of contents
    uintmax_t size;            // file size in bytes
    TimePoint lastModified;    // when it was last changed
    bool isTracked;            // whether we're monitoring it

    FileInfo() : size(0), isTracked(false) {}
};

// represents a snapshot (a point-in-time capture of all tracked files)
struct Snapshot {
    std::string id;                      // unique snapshot id (timestamp-based)
    TimePoint timestamp;                 // when this snapshot was created
    std::vector<FileInfo> files;        // all files in this snapshot
    std::string message;                 // optional description
    size_t totalSize;                   // total size of all files

    Snapshot() : totalSize(0) {}
};

// represents a change between two versions of a file
enum class ChangeType {
    Added,      // file was created
    Modified,   // file contents changed
    Deleted,    // file was removed
    Unchanged   // file is the same
};

struct FileDiff {
    fs::path path;
    ChangeType changeType;
    std::string oldHash;
    std::string newHash;
    uintmax_t oldSize;
    uintmax_t newSize;

    FileDiff() : changeType(ChangeType::Unchanged), oldSize(0), newSize(0) {}
};

// config settings for sentinel
struct Config {
    std::vector<fs::path> trackedPaths;     // directories we're monitoring
    std::vector<std::string> ignorePatterns; // patterns to skip
    bool enableCompression;                  // whether to compress snapshots
    bool enableDeduplication;                // avoid storing duplicate files
    int threadCount;                        // how many threads for scanning
    size_t maxFileSize;                     // ignore files bigger than this

    Config()
        : enableCompression(true)
        , enableDeduplication(true)
        , threadCount(4)
        , maxFileSize(100 * 1024 * 1024) {}
};

// result of an operation (modern error handling)
enum class Status {
    Success,
    Error,
    NotInitialized,
    AlreadyExists,
    NotFound,
    InvalidPath,
    PermissionDenied
};

template<typename T>
struct Result {
    Status status;
    std::optional<T> value;
    std::string errorMessage;

    bool isOk() const { return status == Status::Success && value.has_value(); }
    bool isError() const { return status != Status::Success; }

    static Result<T> ok(T val) {
        Result<T> r;
        r.status = Status::Success;
        r.value = std::move(val);
        return r;
    }

    static Result<T> error(Status s, const std::string& msg) {
        Result<T> r;
        r.status = s;
        r.errorMessage = msg;
        return r;
    }
};

// specialization for void operations
template<>
struct Result<void> {
    Status status;
    std::string errorMessage;

    bool isOk() const { return status == Status::Success; }
    bool isError() const { return status != Status::Success; }

    static Result<void> ok() {
        Result<void> r;
        r.status = Status::Success;
        return r;
    }

    static Result<void> error(Status s, const std::string& msg) {
        Result<void> r;
        r.status = s;
        r.errorMessage = msg;
        return r;
    }
};

} // namespace sentinel
