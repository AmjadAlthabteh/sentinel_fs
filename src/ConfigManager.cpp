#include "ConfigManager.h"
#include "utils/constants.h"
#include "utils/helpers.h"
#include "Logger.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>

using json = nlohmann::json;

namespace sentinel {

ConfigManager::ConfigManager() {}

Result<Config> ConfigManager::loadConfig(const fs::path& rootPath) {
    fs::path configPath = rootPath / CONFIG_FILE;

    if (!fs::exists(configPath)) {
        return Result<Config>::error(Status::NotFound,
            "Config file not found. Run 'sentinelfs init' first.");
    }

    try {
        std::ifstream file(configPath);
        if (!file.is_open()) {
            return Result<Config>::error(Status::Error,
                "Failed to open config file: " + configPath.string());
        }

        json j;
        file >> j;
        file.close();

        // parse json into config struct
        Config config;

        if (j.contains("trackedPaths")) {
            for (const auto& path : j["trackedPaths"]) {
                config.trackedPaths.push_back(fs::path(path.get<std::string>()));
            }
        }

        if (j.contains("ignorePatterns")) {
            for (const auto& pattern : j["ignorePatterns"]) {
                config.ignorePatterns.push_back(pattern.get<std::string>());
            }
        }

        config.enableCompression = j.value("enableCompression", true);
        config.enableDeduplication = j.value("enableDeduplication", true);
        config.threadCount = j.value("threadCount", DEFAULT_THREAD_COUNT);
        config.maxFileSize = j.value("maxFileSize", MAX_FILE_SIZE);

        return Result<Config>::ok(config);

    } catch (const std::exception& e) {
        return Result<Config>::error(Status::Error,
            "Failed to parse config: " + std::string(e.what()));
    }
}

Result<void> ConfigManager::saveConfig(const fs::path& rootPath, const Config& config) {
    fs::path configPath = rootPath / CONFIG_FILE;

    try {
        // convert config to json
        json j;

        j["trackedPaths"] = json::array();
        for (const auto& path : config.trackedPaths) {
            j["trackedPaths"].push_back(utils::sanitizePath(path));
        }

        j["ignorePatterns"] = json::array();
        for (const auto& pattern : config.ignorePatterns) {
            j["ignorePatterns"].push_back(pattern);
        }

        j["enableCompression"] = config.enableCompression;
        j["enableDeduplication"] = config.enableDeduplication;
        j["threadCount"] = config.threadCount;
        j["maxFileSize"] = config.maxFileSize;

        // write to file
        std::ofstream file(configPath);
        if (!file.is_open()) {
            return Result<void>::error(Status::Error,
                "Failed to open config file for writing: " + configPath.string());
        }

        file << j.dump(2);  // pretty print with 2-space indent
        file.close();

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to save config: " + std::string(e.what()));
    }
}

Result<void> ConfigManager::initializeConfig(const fs::path& rootPath) {
    fs::path sentinelDir = rootPath / SENTINEL_DIR;
    fs::path snapshotsDir = rootPath / SNAPSHOTS_DIR;
    fs::path configPath = rootPath / CONFIG_FILE;

    // check if already initialized
    if (fs::exists(sentinelDir)) {
        return Result<void>::error(Status::AlreadyExists,
            "SentinelFS already initialized in this directory.");
    }

    try {
        // create directories
        fs::create_directories(sentinelDir);
        fs::create_directories(snapshotsDir);

        // create default config
        Config defaultConfig;
        defaultConfig.trackedPaths.push_back(rootPath);
        defaultConfig.ignorePatterns = DEFAULT_IGNORE_PATTERNS;

        // also load patterns from .sentinelignore if it exists
        auto additionalPatterns = loadIgnorePatterns(rootPath);
        defaultConfig.ignorePatterns.insert(
            defaultConfig.ignorePatterns.end(),
            additionalPatterns.begin(),
            additionalPatterns.end()
        );

        // save the config
        auto result = saveConfig(rootPath, defaultConfig);
        if (result.isError()) {
            return result;
        }

        LOG_SUCCESS("Initialized SentinelFS in " + rootPath.string());
        LOG_INFO("Tracking: " + rootPath.string());

        return Result<void>::ok();

    } catch (const std::exception& e) {
        return Result<void>::error(Status::Error,
            "Failed to initialize: " + std::string(e.what()));
    }
}

std::vector<std::string> ConfigManager::loadIgnorePatterns(const fs::path& rootPath) {
    std::vector<std::string> patterns;
    fs::path ignorePath = rootPath / IGNORE_FILE;

    if (!fs::exists(ignorePath)) {
        return patterns;
    }

    try {
        std::ifstream file(ignorePath);
        if (!file.is_open()) {
            LOG_WARN("Failed to open .sentinelignore file");
            return patterns;
        }

        std::string line;
        while (std::getline(file, line)) {
            // trim whitespace
            line.erase(0, line.find_first_not_of(" \t\r\n"));
            line.erase(line.find_last_not_of(" \t\r\n") + 1);

            // skip empty lines and comments
            if (line.empty() || line[0] == '#') {
                continue;
            }

            if (isValidPattern(line)) {
                patterns.push_back(line);
            }
        }

        file.close();
        LOG_INFO("Loaded " + std::to_string(patterns.size()) +
                " patterns from .sentinelignore");

    } catch (const std::exception& e) {
        LOG_ERROR("Error reading .sentinelignore: " + std::string(e.what()));
    }

    return patterns;
}

bool ConfigManager::shouldIgnore(const fs::path& path, const Config& config) const {
    std::string pathStr = utils::sanitizePath(path);

    for (const auto& pattern : config.ignorePatterns) {
        if (matchPattern(path, pattern)) {
            return true;
        }
    }

    return false;
}

Result<void> ConfigManager::addTrackedPath(const fs::path& rootPath,
                                          const fs::path& pathToTrack) {
    auto configResult = loadConfig(rootPath);
    if (configResult.isError()) {
        return Result<void>::error(configResult.status, configResult.errorMessage);
    }

    Config config = configResult.value.value();

    // check if already tracked
    auto it = std::find(config.trackedPaths.begin(),
                       config.trackedPaths.end(),
                       pathToTrack);

    if (it != config.trackedPaths.end()) {
        return Result<void>::error(Status::AlreadyExists,
            "Path is already being tracked: " + pathToTrack.string());
    }

    config.trackedPaths.push_back(pathToTrack);

    return saveConfig(rootPath, config);
}

Result<void> ConfigManager::removeTrackedPath(const fs::path& rootPath,
                                              const fs::path& pathToRemove) {
    auto configResult = loadConfig(rootPath);
    if (configResult.isError()) {
        return Result<void>::error(configResult.status, configResult.errorMessage);
    }

    Config config = configResult.value.value();

    auto it = std::find(config.trackedPaths.begin(),
                       config.trackedPaths.end(),
                       pathToRemove);

    if (it == config.trackedPaths.end()) {
        return Result<void>::error(Status::NotFound,
            "Path is not being tracked: " + pathToRemove.string());
    }

    config.trackedPaths.erase(it);

    return saveConfig(rootPath, config);
}

std::vector<fs::path> ConfigManager::getTrackedPaths(const fs::path& rootPath) {
    auto configResult = loadConfig(rootPath);
    if (configResult.isError()) {
        return {};
    }
    return configResult.value.value().trackedPaths;
}

bool ConfigManager::matchPattern(const fs::path& path, const std::string& pattern) const {
    return utils::matchesPattern(path, pattern);
}

bool ConfigManager::isValidPattern(const std::string& line) const {
    // basic validation - not empty and doesn't contain invalid chars
    return !line.empty() && line.find('\0') == std::string::npos;
}

} // namespace sentinel
