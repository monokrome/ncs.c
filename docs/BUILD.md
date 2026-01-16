# Building ncs.c

## Quick Start

### Using Make (Simple)

```bash
make
./ncs --help
```

### Using CMake (Recommended for libraries)

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Build Options

### Static Binary (Standalone, no dependencies)

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-static"
cmake --build .
```

This produces a statically-linked `ncs` binary that can be distributed without dependencies.

### Shared Library

```bash
mkdir build && cd build
cmake .. -DBUILD_SHARED_LIBS=ON
cmake --build .
```

This builds both static (`libncs.a`) and shared (`libncs.so`/`libncs.dylib`) libraries.

### Debug Build

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build .
```

Includes debug symbols and disables optimizations.

## Platform-Specific Instructions

### Linux

**Requirements:**
- GCC 7+ or Clang 6+
- CMake 3.10+
- Make

```bash
# Install dependencies (Ubuntu/Debian)
sudo apt-get update
sudo apt-get install build-essential cmake

# Build
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### macOS

**Requirements:**
- Xcode Command Line Tools or GCC
- CMake 3.10+

```bash
# Install dependencies
brew install cmake

# Build
mkdir build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)
```

### Windows

**Requirements:**
- Visual Studio 2019+ or MinGW-w64
- CMake 3.10+

#### Using Visual Studio

```cmd
mkdir build && cd build
cmake .. -G "Visual Studio 16 2019"
cmake --build . --config Release
```

#### Using MinGW

```cmd
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
cmake --build .
```

## Installation

### System-wide installation (Linux/macOS)

```bash
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build .
sudo cmake --install .
```

Installs:
- Binary: `/usr/local/bin/ncs`
- Library: `/usr/local/lib/libncs.a`
- Header: `/usr/local/include/ncs.h`

### User installation

```bash
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build .
cmake --install .
```

Add `$HOME/.local/bin` to your PATH.

## Build Targets

The project includes multiple executables:

- **`ncs`** - Main CLI tool for parsing NCS files
- **`ncs_analyze_dir`** - Batch analysis tool for directories
- **`test_tag_x`** - TAG_X format testing tool
- **`libncs.a`** - Static library for embedding in other projects

Build specific targets:

```bash
cmake --build . --target ncs
cmake --build . --target libncs
```

## Cross-Compilation

### For ARM64 (on x86_64)

```bash
mkdir build && cd build
cmake .. \
  -DCMAKE_SYSTEM_NAME=Linux \
  -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc
cmake --build .
```

### For Windows (from Linux)

```bash
mkdir build && cd build
cmake .. \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc
cmake --build .
```

## Compiler Options

### Performance Optimizations

```bash
cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-O3 -march=native"
```

### Sanitizers (for development)

```bash
# Address sanitizer
cmake .. -DCMAKE_C_FLAGS="-fsanitize=address -g"

# Undefined behavior sanitizer
cmake .. -DCMAKE_C_FLAGS="-fsanitize=undefined -g"
```

## Troubleshooting

### "cmake: command not found"

Install CMake:
- Ubuntu/Debian: `sudo apt-get install cmake`
- macOS: `brew install cmake`
- Windows: Download from https://cmake.org/download/

### "No C compiler found"

Install a C compiler:
- Ubuntu/Debian: `sudo apt-get install build-essential`
- macOS: `xcode-select --install`
- Windows: Install Visual Studio or MinGW-w64

### Static linking fails on Linux

Install static libraries:
```bash
sudo apt-get install libc6-dev-i386  # For 32-bit
```

Or build without static linking:
```bash
cmake .. -DCMAKE_C_FLAGS=""
```

## Verifying the Build

Test the built binary:

```bash
# Check version/help
./ncs --help

# Run on a test file (if you have one)
./ncs /path/to/test.bin

# Check library is built
ls -lh libncs.a
```

## Clean Build

Remove all build artifacts:

```bash
# CMake build
rm -rf build/

# Make build
make clean
```
