// sentinelfs - a lightweight file versioning system
// monitors directories, tracks changes, and enables time-travel restoration
//
// author: your name here
// date: 2024

#include "CLI.h"
#include "Logger.h"
#include <iostream>
#include <exception>

int main(int argc, char* argv[]) {
    try {
        // create and run CLI
        sentinel::CLI cli;
        return cli.run(argc, argv);

    } catch (const std::exception& e) {
        // catch any unhandled exceptions
        sentinel::LOG_ERROR("Fatal error: " + std::string(e.what()));
        return 1;

    } catch (...) {
        // catch absolutely everything
        sentinel::LOG_ERROR("Unknown fatal error occurred");
        return 1;
    }
}
