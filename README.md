# RawBufferProject

[![CI](https://github.com/sakcakoca/RawBufferProject/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/sakcakoca/RawBufferProject/actions/workflows/ci.yml)
[![Quality gate status](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=coverage)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Reliability Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=reliability_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)

RawBufferProject is a small C++23 header-only utility for storing and
combining raw byte data, such as data read from TCP, UDP, serial, CAN, or other
binary interfaces.

## Features

- Construct a buffer from one byte, a byte-sized container, or a C-style array.
- Append bytes, containers, arrays, spans, or another `RawBuffer`.
- Concatenate buffers with `operator+`.
- Inspect contents through iterators or `data()`, query `empty()`, `size()`, and
  `capacity()`, and reserve storage with `reserve()`.
- Compare buffers.
- Print bytes as hexadecimal or convert the buffer to a string.

## Usage

Include `include/` in your compiler's header search path and include
`<rawbuffer/rawbuffer.hpp>`. The `RawBuffer` class is in the global namespace.
The library requires C++23.

```cpp
#include <cstddef>
#include <iostream>
#include <vector>

#include <rawbuffer/rawbuffer.hpp>

int main()
{
    RawBuffer buffer;
    buffer.push_back(std::byte{0xAB});

    const std::vector<unsigned char> data{0x01, 0x02, 0x03};
    buffer += data;

    const unsigned char rawArray[]{0xAA, 0xBB, 0xCC};
    buffer += rawArray;

    std::cout << buffer;
    std::cout << to_string(buffer, "Packet");
}
```

This is a single-header project; copy `include/rawbuffer/rawbuffer.hpp` into
your project or add this repository's `include/` directory to your include
paths.

## Build and test

The project uses CMake 3.25+, Ninja, a C++23-capable compiler and standard
library, and Conan 2.
Conan installs the dependencies declared in `conanfile.txt` when CMake first
configures a build directory. If needed, create a default Conan profile first:

```sh
conan profile detect
```

Choose a configure preset for your platform and compiler with
`cmake --list-presets`. For example, on macOS with Clang:

```sh
cmake --preset macos-clang-debug
cmake --build --preset macos-clang-debug
ctest --preset macos-clang-test
```

The test suite uses GoogleTest and GoogleMock. Doxygen documentation is built
automatically when Doxygen is installed.

## CI reports and artifacts

To download reports, open **Actions → CI → select a run → Artifacts**. Artifacts
are retained for 14 days; download and unzip an HTML artifact, then open its
`index.html`.

| Artifact | Contents |
| --- | --- |
| `coverage-html-linux-gcc-<run number>` | HTML coverage report for public headers |
| `doxygen-html-<run number>` | Generated API documentation |
| `static-analysis-cppcheck-<run number>` | Cppcheck XML, diagnostics, and text report |
| `static-analysis-pvs-<run number>` | PVS-Studio reports, or a note if analysis was skipped |

SonarCloud analysis and coverage are available on the SonarCloud project page,
not as a downloadable CI artifact.

## Static analysis

SonarCloud project settings are in `sonar-project.properties`. The repository
also includes a root `.clang-tidy` configuration; clang-tidy is not run
automatically by CMake. After configuring a build, run it with that build's
compile database, for example:

```sh
clang-tidy -p build/macos-clang-debug test/rawbuffer_test.cpp
```

## Project layout

```text
include/rawbuffer/rawbuffer.hpp  Public RawBuffer header
test/                            GoogleTest/GoogleMock tests
cmake/                           CMake helper modules
conan_profiles/                  Platform-specific Conan profiles
docs/                            Doxygen configuration and main page
```
