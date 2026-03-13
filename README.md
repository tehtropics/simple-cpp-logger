# logging.h

A single-header C++20 logging library. Thread-safe, asynchronous, and zero-dependency.

## Features

- Asynchronous writes via a background thread — calling threads never block on file I/O
- Automatic thread naming via `__func__`
- Log entries include timestamp, level, message, file, line, and thread name
- Console output in debug builds, file-only in release (`-DNDEBUG`)
- Configurable log path, file mode, and timezone

## Requirements

- C++20 or later
- Linux (uses `/proc/self/exe` for executable path detection)

## Usage

Copy `logging.h` into your project and include it.

```cpp
#include "logging.h"

int main() {
    LOG_INFO("server started");
    LOG_WARN("high memory usage");
    LOG_ERROR("connection refused");
}
```

Log files are created automatically in the same directory as the executable, named after the executable and timestamp:

```
myapp_2026-03-13_19-02.log
```

Each entry is formatted as:

```
[INFO] 2026-03-13 19:02: server started - thread ID: main(main.cpp:4)
```

## Configuration

Define any of the following **before** including the header to override defaults:

| Define | Default | Description |
|--------|---------|-------------|
| `LOG_PATH` | executable directory | Directory to write log files to |
| `LOG_MODE` | `std::ofstream::trunc` | File open mode (e.g. `std::ofstream::app` to append) |
| `LOG_TIME` | local time | Define to `std::chrono::system_clock::now()` for UTC |

```cpp
#define LOG_PATH "/var/log/myapp"
#define LOG_MODE std::ofstream::app
#include "logging.h"
```

## Performance

Benchmarked on Linux with `-O2 -DNDEBUG`, 10,000 messages per thread:

| Threads | Messages | Time | Throughput |
|---------|----------|------|------------|
| 1 | 10,000 | 34ms | 294,117 msg/s |
| 2 | 20,000 | 50ms | 400,000 msg/s |
| 4 | 40,000 | 49ms | 816,326 msg/s |
| 8 | 80,000 | 55ms | 1,454,545 msg/s |
| 16 | 160,000 | 73ms | 2,191,780 msg/s |

Throughput scales with thread count because calling threads only push to an in-memory queue — all file I/O is handled by a dedicated background thread.

## Notes

- Force-killing the process (`SIGKILL`, `Ctrl+C`) may cause buffered messages to be lost. Graceful shutdown flushes all pending messages.
- `LOG_FILE` and `LOG_LINE` are captured at the call site via macros — they always point to the user's code, not the library.
