#pragma once

#include "ConfigManager.h"
#include "VersionDatabase.h"
#include "SnapshotManager.h"
#include "RestoreEngine.h"
#include "FileScanner.h"
#include <string>
#include <vector>
#include <map>

namespace sentinel {

// command-line interface for sentinelfs
// parses commands and executes appropriate actions
class CLI {
public:
    CLI();
    ~CLI() = default;

    // parse and execute command
    int run(int argc, char* argv[]);

private:
    ConfigManager m_configManager;
    VersionDatabase m_database;
    SnapshotManager m_snapshotManager;
    RestoreEngine m_restoreEngine;
    FileScanner m_scanner;

    fs::path m_rootPath;  // current working directory

    // command handlers
    int cmdInit();
    int cmdTrack(const std::vector<std::string>& args);
    int cmdUntrack(const std::vector<std::string>& args);
    int cmdSnapshot(const std::vector<std::string>& args);
    int cmdList();
    int cmdHistory(const std::vector<std::string>& args);
    int cmdRestore(const std::vector<std::string>& args);
    int cmdDiff(const std::vector<std::string>& args);
    int cmdStatus();
    int cmdInfo(const std::vector<std::string>& args);
    int cmdClean(const std::vector<std::string>& args);
    int cmdHelp();
    int cmdVersion();

    // helpers
    void printUsage();
    void printBanner();
    void printSnapshot(const Snapshot& snapshot, bool detailed = false);
    void printFileVersion(const RestoreEngine::FileVersion& version);
    void printDiff(const std::vector<RestoreEngine::DiffLine>& diffLines);
    void printFileDiff(const std::vector<FileDiff>& diffs);
    void printStats(const VersionDatabase::Stats& stats);

    // argument parsing
    std::string getArgValue(const std::vector<std::string>& args,
                           const std::string& flag,
                           const std::string& defaultValue = "");

    bool hasFlag(const std::vector<std::string>& args,
                const std::string& flag);

    // error handling
    int error(const std::string& message);
    int success(const std::string& message);

    // find sentinel root (directory containing .sentinel)
    std::optional<fs::path> findSentinelRoot();
};

} // namespace sentinel
