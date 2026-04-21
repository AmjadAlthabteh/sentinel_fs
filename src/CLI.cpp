#include "CLI.h"
#include "Logger.h"
#include "utils/constants.h"
#include "utils/helpers.h"
#include <iostream>
#include <iomanip>

namespace sentinel {

CLI::CLI() {
    m_rootPath = fs::current_path();
}

int CLI::run(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 0;
    }

    std::string command = argv[1];
    std::vector<std::string> args;

    // collect remaining arguments
    for (int i = 2; i < argc; i++) {
        args.push_back(argv[i]);
    }

    // route to appropriate command handler
    if (command == "init") {
        return cmdInit();
    }
    else if (command == "track") {
        return cmdTrack(args);
    }
    else if (command == "untrack") {
        return cmdUntrack(args);
    }
    else if (command == "snapshot" || command == "snap") {
        return cmdSnapshot(args);
    }
    else if (command == "list" || command == "ls") {
        return cmdList();
    }
    else if (command == "history" || command == "log") {
        return cmdHistory(args);
    }
    else if (command == "restore") {
        return cmdRestore(args);
    }
    else if (command == "diff") {
        return cmdDiff(args);
    }
    else if (command == "status" || command == "st") {
        return cmdStatus();
    }
    else if (command == "info") {
        return cmdInfo(args);
    }
    else if (command == "clean") {
        return cmdClean(args);
    }
    else if (command == "help" || command == "--help" || command == "-h") {
        return cmdHelp();
    }
    else if (command == "version" || command == "--version" || command == "-v") {
        return cmdVersion();
    }
    else {
        return error("Unknown command: " + command + "\nRun 'sentinelfs help' for usage.");
    }
}

int CLI::cmdInit() {
    printBanner();

    auto result = m_configManager.initializeConfig(m_rootPath);

    if (result.isError()) {
        return error(result.errorMessage);
    }

    LOG_SUCCESS("SentinelFS initialized in " + m_rootPath.string());
    LOG_INFO("Run 'sentinelfs snapshot' to create your first snapshot");

    return 0;
}

int CLI::cmdTrack(const std::vector<std::string>& args) {
    if (args.empty()) {
        return error("Usage: sentinelfs track <path>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository. Run 'sentinelfs init' first.");
    }

    fs::path pathToTrack = args[0];

    if (!fs::exists(pathToTrack)) {
        return error("Path does not exist: " + pathToTrack.string());
    }

    auto result = m_configManager.addTrackedPath(root.value(), pathToTrack);

    if (result.isError()) {
        return error(result.errorMessage);
    }

    return success("Now tracking: " + pathToTrack.string());
}

int CLI::cmdUntrack(const std::vector<std::string>& args) {
    if (args.empty()) {
        return error("Usage: sentinelfs untrack <path>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    fs::path pathToRemove = args[0];

    auto result = m_configManager.removeTrackedPath(root.value(), pathToRemove);

    if (result.isError()) {
        return error(result.errorMessage);
    }

    return success("Stopped tracking: " + pathToRemove.string());
}

int CLI::cmdSnapshot(const std::vector<std::string>& args) {
    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    // load config
    auto configResult = m_configManager.loadConfig(root.value());
    if (configResult.isError()) {
        return error(configResult.errorMessage);
    }

    Config config = configResult.value.value();

    // get optional message
    std::string message = getArgValue(args, "-m", "");
    if (message.empty()) {
        message = getArgValue(args, "--message", "");
    }

    Logger::getInstance().separator();
    Logger::getInstance().header("Creating Snapshot");

    // create snapshot
    auto snapshotResult = m_snapshotManager.createSnapshot(root.value(), config, message);

    if (snapshotResult.isError()) {
        return error(snapshotResult.errorMessage);
    }

    Snapshot snapshot = snapshotResult.value.value();

    // save snapshot data
    auto saveResult = m_snapshotManager.saveSnapshot(root.value(), snapshot, config);

    if (saveResult.isError()) {
        return error("Failed to save snapshot: " + saveResult.errorMessage);
    }

    // add to database
    auto dbLoadResult = m_database.load(root.value());
    if (dbLoadResult.isError()) {
        return error(dbLoadResult.errorMessage);
    }

    auto addResult = m_database.addSnapshot(snapshot);
    if (addResult.isError()) {
        return error("Failed to add to database: " + addResult.errorMessage);
    }

    auto dbSaveResult = m_database.save(root.value());
    if (dbSaveResult.isError()) {
        return error("Failed to save database: " + dbSaveResult.errorMessage);
    }

    Logger::getInstance().separator();
    LOG_SUCCESS("Snapshot created: " + snapshot.id);
    LOG_INFO("Files: " + std::to_string(snapshot.files.size()));
    LOG_INFO("Total size: " + utils::formatBytes(snapshot.totalSize));

    return 0;
}

int CLI::cmdList() {
    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    auto loadResult = m_database.load(root.value());
    if (loadResult.isError()) {
        return error(loadResult.errorMessage);
    }

    auto snapshots = m_database.getAllSnapshots();

    if (snapshots.empty()) {
        LOG_INFO("No snapshots yet. Create one with 'sentinelfs snapshot'");
        return 0;
    }

    Logger::getInstance().header("Snapshots");

    for (const auto& snapshot : snapshots) {
        printSnapshot(snapshot);
    }

    LOG_INFO("Total snapshots: " + std::to_string(snapshots.size()));

    return 0;
}

int CLI::cmdHistory(const std::vector<std::string>& args) {
    if (args.empty()) {
        return error("Usage: sentinelfs history <file>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    fs::path filePath = args[0];

    auto versionsResult = m_restoreEngine.listVersions(root.value(), filePath);

    if (versionsResult.isError()) {
        return error(versionsResult.errorMessage);
    }

    auto versions = versionsResult.value.value();

    if (versions.empty()) {
        LOG_INFO("No version history found for: " + filePath.string());
        return 0;
    }

    Logger::getInstance().header("Version History: " + filePath.string());

    for (const auto& version : versions) {
        printFileVersion(version);
    }

    return 0;
}

int CLI::cmdRestore(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        return error("Usage: sentinelfs restore <file> --snapshot <id>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    fs::path filePath = args[0];
    std::string snapshotId = getArgValue(args, "--snapshot", "");

    if (snapshotId.empty()) {
        snapshotId = getArgValue(args, "-s", "");
    }

    if (snapshotId.empty()) {
        return error("Please specify snapshot ID with --snapshot <id>");
    }

    bool noBackup = hasFlag(args, "--no-backup");

    auto result = m_restoreEngine.restoreFile(root.value(), filePath,
                                             snapshotId, !noBackup);

    if (result.isError()) {
        return error(result.errorMessage);
    }

    return success("Restored: " + filePath.string());
}

int CLI::cmdDiff(const std::vector<std::string>& args) {
    if (args.size() < 2) {
        return error("Usage: sentinelfs diff <file> --snapshot <id>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    fs::path filePath = args[0];
    std::string snapshotId = getArgValue(args, "--snapshot", "");

    if (snapshotId.empty()) {
        snapshotId = getArgValue(args, "-s", "");
    }

    if (snapshotId.empty()) {
        return error("Please specify snapshot ID with --snapshot <id>");
    }

    auto diffResult = m_restoreEngine.diff(root.value(), filePath, snapshotId);

    if (diffResult.isError()) {
        return error(diffResult.errorMessage);
    }

    Logger::getInstance().header("Diff: " + filePath.string());
    printDiff(diffResult.value.value());

    return 0;
}

int CLI::cmdStatus() {
    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    // load config
    auto configResult = m_configManager.loadConfig(root.value());
    if (configResult.isError()) {
        return error(configResult.errorMessage);
    }

    Config config = configResult.value.value();

    Logger::getInstance().header("Status");

    // show tracked paths
    LOG_INFO("Tracked paths:");
    for (const auto& path : config.trackedPaths) {
        std::cout << "  - " << path.string() << std::endl;
    }

    // load database and show latest snapshot
    auto dbResult = m_database.load(root.value());
    if (dbResult.isOk()) {
        auto latest = m_database.getLatestSnapshot();

        if (latest.has_value()) {
            std::cout << std::endl;
            LOG_INFO("Latest snapshot:");
            printSnapshot(latest.value(), true);
        }

        // show stats
        auto stats = m_database.getStats();
        std::cout << std::endl;
        printStats(stats);
    }

    return 0;
}

int CLI::cmdInfo(const std::vector<std::string>& args) {
    if (args.empty()) {
        return error("Usage: sentinelfs info <snapshot-id>");
    }

    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    std::string snapshotId = args[0];

    auto loadResult = m_database.load(root.value());
    if (loadResult.isError()) {
        return error(loadResult.errorMessage);
    }

    auto snapshot = m_database.getSnapshot(snapshotId);

    if (!snapshot.has_value()) {
        return error("Snapshot not found: " + snapshotId);
    }

    Logger::getInstance().header("Snapshot Info");
    printSnapshot(snapshot.value(), true);

    std::cout << "\nFiles (" << snapshot.value().files.size() << "):\n";

    for (const auto& file : snapshot.value().files) {
        std::cout << "  " << file.path.string()
                 << " (" << utils::formatBytes(file.size) << ")\n";
    }

    return 0;
}

int CLI::cmdClean(const std::vector<std::string>& args) {
    auto root = findSentinelRoot();
    if (!root.has_value()) {
        return error("Not a SentinelFS repository.");
    }

    size_t keepCount = 10;  // default: keep 10 most recent

    if (!args.empty()) {
        try {
            keepCount = std::stoul(args[0]);
        } catch (...) {
            return error("Invalid number: " + args[0]);
        }
    }

    auto loadResult = m_database.load(root.value());
    if (loadResult.isError()) {
        return error(loadResult.errorMessage);
    }

    auto pruneResult = m_database.pruneOldSnapshots(keepCount);

    if (pruneResult.isError()) {
        return error(pruneResult.errorMessage);
    }

    auto saveResult = m_database.save(root.value());

    if (saveResult.isError()) {
        return error("Failed to save database: " + saveResult.errorMessage);
    }

    return success("Cleaned up old snapshots, kept " + std::to_string(keepCount) + " most recent");
}

int CLI::cmdHelp() {
    printBanner();
    printUsage();
    return 0;
}

int CLI::cmdVersion() {
    std::cout << APP_NAME << " version " << VERSION << std::endl;
    return 0;
}

void CLI::printUsage() {
    std::cout << "\nUsage: sentinelfs <command> [options]\n\n";
    std::cout << "Commands:\n";
    std::cout << "  init                    Initialize SentinelFS in current directory\n";
    std::cout << "  track <path>           Add a directory to track\n";
    std::cout << "  untrack <path>         Stop tracking a directory\n";
    std::cout << "  snapshot               Create a new snapshot\n";
    std::cout << "    -m <msg>             Add a message to the snapshot\n";
    std::cout << "  list                   List all snapshots\n";
    std::cout << "  history <file>         Show version history of a file\n";
    std::cout << "  restore <file>         Restore a file from snapshot\n";
    std::cout << "    --snapshot <id>      Snapshot ID to restore from\n";
    std::cout << "    --no-backup          Don't create backup of current file\n";
    std::cout << "  diff <file>            Show differences between versions\n";
    std::cout << "    --snapshot <id>      Compare with this snapshot\n";
    std::cout << "  status                 Show current status\n";
    std::cout << "  info <snapshot-id>     Show detailed snapshot information\n";
    std::cout << "  clean [keep-count]     Remove old snapshots (default: keep 10)\n";
    std::cout << "  version                Show version information\n";
    std::cout << "  help                   Show this help message\n";
    std::cout << std::endl;
}

void CLI::printBanner() {
    std::cout << "\n";
    std::cout << "  ███████╗███████╗███╗   ██╗████████╗██╗███╗   ██╗███████╗██╗     \n";
    std::cout << "  ██╔════╝██╔════╝████╗  ██║╚══██╔══╝██║████╗  ██║██╔════╝██║     \n";
    std::cout << "  ███████╗█████╗  ██╔██╗ ██║   ██║   ██║██╔██╗ ██║█████╗  ██║     \n";
    std::cout << "  ╚════██║██╔══╝  ██║╚██╗██║   ██║   ██║██║╚██╗██║██╔══╝  ██║     \n";
    std::cout << "  ███████║███████╗██║ ╚████║   ██║   ██║██║ ╚████║███████╗███████╗\n";
    std::cout << "  ╚══════╝╚══════╝╚═╝  ╚═══╝   ╚═╝   ╚═╝╚═╝  ╚═══╝╚══════╝╚══════╝\n";
    std::cout << "                    File Versioning System v" << VERSION << "\n";
    std::cout << "\n";
}

void CLI::printSnapshot(const Snapshot& snapshot, bool detailed) {
    std::cout << "\n";
    std::cout << "  ID: " << snapshot.id << "\n";
    std::cout << "  Time: " << utils::timeToString(snapshot.timestamp) << "\n";
    std::cout << "  Files: " << snapshot.files.size() << "\n";
    std::cout << "  Size: " << utils::formatBytes(snapshot.totalSize) << "\n";

    if (!snapshot.message.empty()) {
        std::cout << "  Message: " << snapshot.message << "\n";
    }

    if (detailed) {
        // could add more details here
    }
}

void CLI::printFileVersion(const RestoreEngine::FileVersion& version) {
    std::cout << "\n";
    std::cout << "  Snapshot: " << version.snapshotId << "\n";
    std::cout << "  Time: " << utils::timeToString(version.timestamp) << "\n";
    std::cout << "  Size: " << utils::formatBytes(version.size) << "\n";
    std::cout << "  Hash: " << version.hash.substr(0, 12) << "...\n";

    if (!version.message.empty()) {
        std::cout << "  Message: " << version.message << "\n";
    }
}

void CLI::printDiff(const std::vector<RestoreEngine::DiffLine>& diffLines) {
    for (const auto& line : diffLines) {
        switch (line.type) {
            case RestoreEngine::DiffLine::Added:
                std::cout << color::GREEN << "+ " << line.content
                         << color::RESET << "\n";
                break;

            case RestoreEngine::DiffLine::Removed:
                std::cout << color::RED << "- " << line.content
                         << color::RESET << "\n";
                break;

            case RestoreEngine::DiffLine::Context:
                std::cout << "  " << line.content << "\n";
                break;
        }
    }
}

void CLI::printFileDiff(const std::vector<FileDiff>& diffs) {
    for (const auto& diff : diffs) {
        switch (diff.changeType) {
            case ChangeType::Added:
                std::cout << color::GREEN << "  [+] " << diff.path.string()
                         << color::RESET << "\n";
                break;

            case ChangeType::Modified:
                std::cout << color::YELLOW << "  [M] " << diff.path.string()
                         << color::RESET << "\n";
                break;

            case ChangeType::Deleted:
                std::cout << color::RED << "  [-] " << diff.path.string()
                         << color::RESET << "\n";
                break;

            case ChangeType::Unchanged:
                // don't show unchanged files
                break;
        }
    }
}

void CLI::printStats(const VersionDatabase::Stats& stats) {
    std::cout << "Statistics:\n";
    std::cout << "  Total snapshots: " << stats.totalSnapshots << "\n";
    std::cout << "  Total files: " << stats.totalFiles << "\n";
    std::cout << "  Unique files: " << stats.uniqueFiles << "\n";
    std::cout << "  Total size: " << utils::formatBytes(stats.totalSize) << "\n";

    if (stats.totalSnapshots > 0) {
        std::cout << "  Oldest: " << utils::timeToString(stats.oldestSnapshot) << "\n";
        std::cout << "  Newest: " << utils::timeToString(stats.newestSnapshot) << "\n";
    }
}

std::string CLI::getArgValue(const std::vector<std::string>& args,
                            const std::string& flag,
                            const std::string& defaultValue)
{
    for (size_t i = 0; i < args.size(); i++) {
        if (args[i] == flag && i + 1 < args.size()) {
            return args[i + 1];
        }
    }
    return defaultValue;
}

bool CLI::hasFlag(const std::vector<std::string>& args, const std::string& flag) {
    return std::find(args.begin(), args.end(), flag) != args.end();
}

int CLI::error(const std::string& message) {
    LOG_ERROR(message);
    return 1;
}

int CLI::success(const std::string& message) {
    LOG_SUCCESS(message);
    return 0;
}

std::optional<fs::path> CLI::findSentinelRoot() {
    fs::path current = m_rootPath;

    // search upwards for .sentinel directory
    while (true) {
        fs::path sentinelDir = current / SENTINEL_DIR;

        if (fs::exists(sentinelDir) && fs::is_directory(sentinelDir)) {
            return current;
        }

        // reached root
        if (current == current.parent_path()) {
            break;
        }

        current = current.parent_path();
    }

    return std::nullopt;
}

} // namespace sentinel
