#include "Hasher.h"
#include "utils/constants.h"
#include "Logger.h"
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <vector>

namespace sentinel {

std::optional<std::string> Hasher::hashFile(const fs::path& filePath) {
    // sanity checks first
    if (!fs::exists(filePath)) {
        LOG_DEBUG("File doesn't exist: " + filePath.string());
        return std::nullopt;
    }

    if (!fs::is_regular_file(filePath)) {
        LOG_DEBUG("Not a regular file: " + filePath.string());
        return std::nullopt;
    }

    // check file size
    auto fileSize = fs::file_size(filePath);
    if (fileSize > MAX_FILE_SIZE) {
        LOG_WARN("File too large to hash: " + filePath.string());
        return std::nullopt;
    }

    // open file in binary mode
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open file for hashing: " + filePath.string());
        return std::nullopt;
    }

    // initialize sha256 context
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        LOG_ERROR("Failed to create hash context");
        return std::nullopt;
    }

    if (EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        LOG_ERROR("Failed to initialize SHA256");
        return std::nullopt;
    }

    // read file in chunks and update hash
    std::vector<char> buffer(BUFFER_SIZE);
    while (file.read(buffer.data(), BUFFER_SIZE) || file.gcount() > 0) {
        EVP_DigestUpdate(ctx, buffer.data(), file.gcount());
    }

    file.close();

    // finalize the hash
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hashLen = 0;

    if (EVP_DigestFinal_ex(ctx, hash, &hashLen) != 1) {
        EVP_MD_CTX_free(ctx);
        LOG_ERROR("Failed to finalize hash");
        return std::nullopt;
    }

    EVP_MD_CTX_free(ctx);

    // convert to hex string
    return toHexString(hash, hashLen);
}

std::string Hasher::hashString(const std::string& data) {
    unsigned char hash[SHA256_DIGEST_LENGTH];

    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, data.c_str(), data.length());
    SHA256_Final(hash, &sha256);

    return toHexString(hash, SHA256_DIGEST_LENGTH);
}

std::string Hasher::quickHash(const fs::path& filePath) {
    // for quick hashing, we just hash file metadata + first/last chunks
    // this is much faster than hashing the entire file
    // useful for quick deduplication checks

    if (!fs::exists(filePath)) {
        return "";
    }

    std::stringstream ss;

    // include file size and modification time in hash
    auto fileSize = fs::file_size(filePath);
    auto modTime = fs::last_write_time(filePath).time_since_epoch().count();

    ss << fileSize << "_" << modTime;

    // also hash first and last 1KB if file is large enough
    if (fileSize > 2048) {
        std::ifstream file(filePath, std::ios::binary);
        if (file.is_open()) {
            // read first 1KB
            std::vector<char> firstChunk(1024);
            file.read(firstChunk.data(), 1024);
            ss << "_" << hashString(std::string(firstChunk.begin(), firstChunk.end()));

            // read last 1KB
            file.seekg(-1024, std::ios::end);
            std::vector<char> lastChunk(1024);
            file.read(lastChunk.data(), 1024);
            ss << "_" << hashString(std::string(lastChunk.begin(), lastChunk.end()));

            file.close();
        }
    }

    return hashString(ss.str());
}

bool Hasher::verifyHash(const fs::path& filePath, const std::string& expectedHash) {
    auto actualHash = hashFile(filePath);
    if (!actualHash.has_value()) {
        return false;
    }
    return actualHash.value() == expectedHash;
}

std::string Hasher::toHexString(const unsigned char* hash, size_t length) {
    std::stringstream ss;
    ss << std::hex << std::setfill('0');

    for (size_t i = 0; i < length; i++) {
        ss << std::setw(2) << static_cast<int>(hash[i]);
    }

    return ss.str();
}

} // namespace sentinel
