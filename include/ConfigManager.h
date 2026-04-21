#pragma once

#include "utils/types.h"
#include <filesystem>
#include <vector>
#include <string>

namespace sentinel {

namespace fs = std::filesystem;

// manages configuration and ignore patterns
// loads/saves config from json and reads .sentinelignore files
class ConfigManager {
public:
    ConfigManager();
    ~ConfigManager() = default;

    // load configuration from .sentinel/config.json
    Result<Config> loadConfig(const fs::path& rootPath);

    // save configuration to .sentinel/config.json
    Result<void> saveConfig(const fs::path& rootPath, const Config& config);

    // create a default config file if it doesn't exist
    Result<void> initializeConfig(const fs::path& rootPath);

    // read patterns from .sentinelignore file
    std::vector<std::string> loadIgnorePatterns(const fs::path& rootPath);

    // check if a path should be ignored based on config
    bool shouldIgnore(const fs::path& path, const Config& config) const;

    // add a path to track
    Result<void> addTrackedPath(const fs::path& rootPath, const fs::path& pathToTrack);

    // remove a path from tracking
    Result<void> removeTrackedPath(const fs::path& rootPath, const fs::path& pathToRemove);

    // get list of all tracked paths
    std::vector<fs::path> getTrackedPaths(const fs::path& rootPath);

private:
    // check if pattern matches path
    bool matchPattern(const fs::path& path, const std::string& pattern) const;

    // parse a .sentinelignore line
    bool isValidPattern(const std::string& line) const;
};

} // namespace sentinel
