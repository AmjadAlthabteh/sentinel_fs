cmake_minimum_required(VERSION 3.15)
project(SentinelFS VERSION 1.0.0 LANGUAGES CXX)

# modern c++ please
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# compiler warnings cranked up (we're professionals here)
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# external libs we need
find_package(OpenSSL REQUIRED)

# third-party json library (nlohmann/json)
include(FetchContent)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.2
)
FetchContent_MakeAvailable(json)

# gather all our source files
set(SOURCES
    src/main.cpp
    src/CLI.cpp
    src/FileScanner.cpp
    src/Hasher.cpp
    src/SnapshotManager.cpp
    src/VersionDatabase.cpp
    src/RestoreEngine.cpp
    src/ConfigManager.cpp
    src/Logger.cpp
)

set(HEADERS
    include/CLI.h
    include/FileScanner.h
    include/Hasher.h
    include/SnapshotManager.h
    include/VersionDatabase.h
    include/RestoreEngine.h
    include/ConfigManager.h
    include/Logger.h
    include/utils/helpers.h
    include/utils/types.h
    include/utils/constants.h
)

# build the executable
add_executable(sentinelfs ${SOURCES} ${HEADERS})

# include directories
target_include_directories(sentinelfs PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${OPENSSL_INCLUDE_DIR}
)

# link against what we need
target_link_libraries(sentinelfs PRIVATE
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
)

# make sure data directories exist
file(MAKE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/data/snapshots)

# installation (optional but looks pro)
install(TARGETS sentinelfs DESTINATION bin)
