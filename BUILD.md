# Building SentinelFS

Detailed build instructions for different platforms.

## Prerequisites

- **C++17 compatible compiler**
  - GCC 7.0+
  - Clang 5.0+
  - MSVC 2017+ (Visual Studio 2017 or newer)

- **CMake** 3.15 or higher
- **OpenSSL** (for SHA-256 hashing)
- **zlib** (for compression)
- **nlohmann/json** (automatically fetched by CMake)

---

## Windows (Visual Studio)

### Option 1: Using vcpkg (Recommended)

```powershell
# install vcpkg if you don't have it
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat

# install dependencies
.\vcpkg install openssl:x64-windows zlib:x64-windows

# build sentinelfs
cd path\to\sentinel_fs
mkdir build
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE="C:\path\to\vcpkg\scripts\buildsystems\vcpkg.cmake"
cmake --build . --config Release

# the executable will be in build/Release/sentinelfs.exe
```

### Option 2: Manual installation

1. Download OpenSSL prebuilt binaries from https://slproweb.com/products/Win32OpenSSL.html
2. Download zlib from http://www.zlib.net/
3. Set environment variables:
   ```
   OPENSSL_ROOT_DIR=C:\OpenSSL-Win64
   ZLIB_ROOT=C:\zlib
   ```
4. Build as above (without vcpkg toolchain file)

---

## Linux (Ubuntu/Debian)

```bash
# install dependencies
sudo apt update
sudo apt install build-essential cmake libssl-dev zlib1g-dev git

# clone and build
cd sentinel_fs
mkdir build && cd build
cmake ..
make -j$(nproc)

# install (optional)
sudo make install

# run
./sentinelfs --version
```

---

## Linux (Fedora/CentOS/RHEL)

```bash
# install dependencies
sudo dnf install gcc-c++ cmake openssl-devel zlib-devel git

# build
mkdir build && cd build
cmake ..
make -j$(nproc)
```

---

## macOS

```bash
# install homebrew if needed
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# install dependencies
brew install cmake openssl zlib

# build
mkdir build && cd build
cmake .. -DOPENSSL_ROOT_DIR=/usr/local/opt/openssl
make -j$(sysctl -n hw.ncpu)

# run
./sentinelfs --version
```

---

## Build Options

You can customize the build with CMake options:

```bash
# debug build
cmake .. -DCMAKE_BUILD_TYPE=Debug

# release with debug symbols
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo

# disable compiler warnings as errors
cmake .. -DWARNINGS_AS_ERRORS=OFF

# custom install prefix
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
```

---

## Troubleshooting

### OpenSSL not found

```bash
# linux: ensure pkg-config can find it
export PKG_CONFIG_PATH=/usr/local/lib/pkgconfig:$PKG_CONFIG_PATH

# macos: point cmake to openssl
cmake .. -DOPENSSL_ROOT_DIR=$(brew --prefix openssl)

# windows: set environment variable
set OPENSSL_ROOT_DIR=C:\OpenSSL-Win64
```

### zlib not found

```bash
# linux: install dev package
sudo apt install zlib1g-dev

# macos: usually already installed
# windows: use vcpkg or set ZLIB_ROOT
```

### Compiler doesn't support C++17

Upgrade your compiler:
- Ubuntu: `sudo apt install gcc-9 g++-9`
- Fedora: `sudo dnf install gcc-c++`
- macOS: `brew install gcc`
- Windows: Update Visual Studio to 2017 or later

---

## Development Build

For active development with faster rebuilds:

```bash
mkdir build-dev && cd build-dev
cmake .. -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build . -j

# the compile_commands.json helps with IDE integration
ln -s build-dev/compile_commands.json ../compile_commands.json
```

---

## Cross-Compilation

### Windows on Linux (MinGW)

```bash
sudo apt install mingw-w64
mkdir build-windows && cd build-windows
cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/mingw-toolchain.cmake
make -j$(nproc)
```

### ARM/Raspberry Pi

```bash
# on the pi itself
sudo apt install cmake libssl-dev zlib1g-dev
mkdir build && cd build
cmake ..
make -j4
```

---

## Testing the Build

After building, test that everything works:

```bash
# check version
./sentinelfs version

# init a test repo
mkdir test-sentinel && cd test-sentinel
../sentinelfs init

# create a test file
echo "hello world" > test.txt

# create snapshot
../sentinelfs snapshot -m "test"

# list snapshots
../sentinelfs list

# check status
../sentinelfs status
```

---

## Performance Build (Maximum Optimization)

```bash
mkdir build-release && cd build-release
cmake .. -DCMAKE_BUILD_TYPE=Release \
         -DCMAKE_CXX_FLAGS="-O3 -march=native -flto"
cmake --build . -j
```

This enables:
- `-O3`: Maximum optimization
- `-march=native`: CPU-specific optimizations
- `-flto`: Link-time optimization

---

## Static Linking

For a portable binary with no dependencies:

```bash
cmake .. -DBUILD_SHARED_LIBS=OFF \
         -DOPENSSL_USE_STATIC_LIBS=ON \
         -DZLIB_USE_STATIC_LIBS=ON
```

Note: Static linking increases binary size but eliminates runtime dependencies.

---

## Building Documentation (Future)

```bash
# install doxygen
sudo apt install doxygen graphviz

# generate docs
cd docs
doxygen Doxyfile

# open docs/html/index.html
```

---

## Clean Build

```bash
# remove build directory
rm -rf build/

# start fresh
mkdir build && cd build
cmake ..
cmake --build .
```

---

## IDE Integration

### Visual Studio Code
1. Install CMake Tools extension
2. Open folder in VS Code
3. Select kit (compiler)
4. Click "Build" in status bar

### CLion
1. Open CMakeLists.txt
2. CLion will auto-configure
3. Click Build icon

### Visual Studio 2017+
1. File → Open → CMake
2. Select CMakeLists.txt
3. Build → Build All

---

**Questions?** Open an issue on GitHub!
