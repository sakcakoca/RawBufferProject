# RawBufferProject

[![CI](https://github.com/sakcakoca/RawBufferProject/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/sakcakoca/RawBufferProject/actions/workflows/ci.yml)
[![Quality gate status](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=coverage)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Reliability Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=reliability_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Security Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=security_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)
[![Maintainability Rating](https://sonarcloud.io/api/project_badges/measure?project=sakcakoca_RawBufferProject&metric=sqale_rating)](https://sonarcloud.io/summary/new_code?id=sakcakoca_RawBufferProject)

**RawBuffer** is a small, header-only C++23 class for working with raw binary
data: building messages to send and collecting bytes received from TCP, UDP,
serial, CAN, or any other binary interface.

It wraps a `std::vector<std::byte>`, so the bytes are always contiguous and can
be passed directly to I/O functions (`data()`, `size()`) or viewed as a
`std::span<const std::byte>`. On top of that it adds what byte-level code needs
every day: appending any byte-sized data, writing integers in a chosen byte
order, consuming parsed frames, and printing hex dumps.

## Highlights

- **One header, no dependencies** – copy `include/rawbuffer/rawbuffer.hpp` or
  add `include/` to your include path.
- **Accepts any byte-sized data** – `std::byte`, `char`, `unsigned char`,
  `signed char`, and `char8_t`, as single values or as ranges (arrays, C arrays,
  vectors, spans, `std::string_view`, ranges views).
- **Endian-aware integers** – `append_value(value, std::endian::big)` for
  network byte order.
- **Stream friendly** – append incoming chunks, inspect with `[]`, `front()`,
  `at()`, and drop complete frames with `consume(n)`.
- **Readable output** – `std::format`, `std::print`, `operator<<`, and
  `to_string` print bytes as hex, e.g. `0x7E 0x01 0xFF` (tab-separated).
- **Standard look and feel** – iterators, `std::ranges` support, comparison
  operators, and `constexpr` almost everywhere.

## Examples

### Building a message

```cpp
#include <bit>
#include <cstdint>
#include <print>
#include <string_view>

#include <rawbuffer/rawbuffer.hpp>

// Message layout: [0x7E][id: 2 bytes][length: 2 bytes][text]
RawBuffer make_message(std::uint16_t id, std::string_view text)
{
    RawBuffer message;
    message.push_back(std::byte{0x7E});
    message.append_value(id, std::endian::big);
    message.append_value(static_cast<std::uint16_t>(text.size()), std::endian::big);
    message += text;
    return message;
}

int main()
{
    const RawBuffer message = make_message(0x0102, "hi");

    std::println("{}", message);  // 0x7E 0x01 0x02 0x00 0x02 0x68 0x69 (tab-separated)
    // send(socket, message.data(), message.size(), 0);
}
```

### Parsing frames from a byte stream

Stream data arrives in arbitrary chunks. Keep the unparsed bytes in a buffer,
handle every complete frame, and keep the incomplete rest for the next chunk:

```cpp
#include <cstddef>
#include <print>
#include <span>

#include <rawbuffer/rawbuffer.hpp>

// Frame layout: [length: 1 byte][payload: length bytes]
void on_receive(RawBuffer& pending, std::span<const std::byte> chunk)
{
    pending += chunk;

    while (!pending.empty()) {
        const auto length = std::to_integer<std::size_t>(pending.front());
        if (pending.size() < 1 + length) {
            return;  // wait for the rest of the frame
        }

        const RawBuffer payload(std::span(pending).subspan(1, length));
        std::println("payload: {}", payload);

        pending.consume(1 + length);  // the next frame moves to the front
    }
}
```

`consume()` keeps the allocated capacity, so a long-lived `pending` buffer
stops allocating after the first few messages.

### Printing

```cpp
std::cout << message;                         // hex bytes followed by a newline
std::string dump = to_string(message, "Tx");  // "Tx:\n0x7E\t0x01\t...\n"
std::string line = std::format("[{}]", message);
```

> **Note:** a string literal is a `char` array that includes its terminating
> NUL, so `buffer += "hi"` appends three bytes. Use `std::string_view{"hi"}`
> to append only the text.

## API overview

| Task | Members |
| --- | --- |
| Create | `RawBuffer()`, `RawBuffer(byte)`, `RawBuffer(range)`, `RawBuffer(std::from_range, range)`, `std::ranges::to<RawBuffer>(bytes)` |
| Append | `push_back(byte)`, `append_range(range)`, `+=` (byte or range), `append_value(integer, std::endian)` |
| Combine | `a + b` (chains like `a + b + c` reuse one buffer) |
| Access | `[]`, `at()`, `front()`, `back()`, `data()`, `begin()`/`end()`, implicit `std::span<const std::byte>` |
| Remove and resize | `erase(pos)`, `erase(first, last)`, `consume(n)`, `resize(n)`, `clear()` |
| Size | `size()`, `empty()`, `capacity()`, `reserve(n)` |
| Compare | `==`, `!=`, `<`, `<=>` (lexicographic, bytes compare as unsigned) |
| Output | `std::format`/`std::print`, `operator<<`, `to_string(buffer, header)` |

## Requirements

- A C++23 compiler and standard library, e.g. GCC 14+, Clang 18+, or
  MSVC 17.7+ (Visual Studio 2022).
- 8-bit bytes (checked at compile time).

## Development

The tests use GoogleTest. Building them needs CMake 4.0+, Ninja, and Conan 2;
each preset configures, builds, and runs the tests in one step:

```sh
cmake --workflow --list-presets          # show available configurations
cmake --workflow --preset linux-gcc-debug
```

Code style is defined in `.clang-format` and `.editorconfig`; CI also runs
sanitizers, coverage, and static analysis on pushes to `master` and on pull
requests.

## CI reports and documentation

Each CI run publishes its reports as downloadable artifacts. Open
[**Actions → CI**](https://github.com/sakcakoca/RawBufferProject/actions/workflows/ci.yml),
select a run, and download from the **Artifacts** section at the bottom of the
page. Unzip an HTML artifact and open its `index.html`. Artifacts are kept for
14 days.

| Artifact | Contents |
| --- | --- |
| `doxygen-html-<run>` | API documentation (HTML) |
| `coverage-html-linux-gcc-<run>` | Test coverage report for the header (HTML) |
| `static-analysis-cppcheck-<run>` | cppcheck results |
| `static-analysis-pvs-<run>` | PVS-Studio results (only when a licence is configured) |
| `static-analysis-sonar-<run>` | Link to the SonarCloud analysis |

The latest SonarCloud results are also available through the badges at the top
of this page.
