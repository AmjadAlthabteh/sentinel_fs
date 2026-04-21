#pragma once

#include <string>
#include <filesystem>
#include <optional>

namespace sentinel {

namespace fs = std::filesystem;

// handles cryptographic hashing of files using SHA-256
// this is how we detect if a file's content actually changed
class Hasher {
public:
    Hasher() = default;
    ~Hasher() = default;

    // compute sha256 hash of a file
    // returns the hex string representation of the hash
    // returns nullopt if file can't be read or is too large
    std::optional<std::string> hashFile(const fs::path& filePath);

    // compute sha256 hash of a string/buffer
    // useful for hashing content in memory
    std::string hashString(const std::string& data);

    // compute a fast hash (for deduplication checks)
    // faster but less secure than sha256
    std::string quickHash(const fs::path& filePath);

    // verify if a file matches a given hash
    bool verifyHash(const fs::path& filePath, const std::string& expectedHash);

private:
    // buffer size for reading files in chunks
    static constexpr size_t BUFFER_SIZE = 8192;

    // convert binary hash to hex string
    std::string toHexString(const unsigned char* hash, size_t length);
};

} // namespace sentinel
