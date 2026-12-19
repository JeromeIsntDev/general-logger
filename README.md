# general-logger (JerLogger)

JerLogger is a small C++ library that does two jobs:

1. **Logging.** It writes messages about what your program is doing ("level loaded", "file not found") to the console, to a file, or both. Each message is stamped with the time.
2. **Profiling.** It measures how long parts of your program take ("rendering took 4.2 ms") and tells you which part is slow.

It is written in plain standard C++17 and has **no dependencies**, so it works in games, tools, servers and school projects alike.

```
[14:03:27.512][INFO ][Render] Loaded 12 textures in 4.21ms
 └ time         └ level └ system └ your message
```

---

## Contents

1. [Features](#features)
2. [Adding JerLogger to your project](#adding-jerlogger-to-your-project)
3. [Your first program](#your-first-program)
4. [Writing log messages](#writing-log-messages)
5. [Where the messages go](#where-the-messages-go)
6. [Choosing which messages appear](#choosing-which-messages-appear)
7. [Measuring performance](#measuring-performance)
8. [Ending the program on a fatal error](#ending-the-program-on-a-fatal-error)
9. [Reference](#reference)
10. [Common mistakes](#common-mistakes)
11. [Building and testing this repository](#building-and-testing-this-repository)

---

## Features

- **One header.** `#include <jerlogger/jerlogger.h>` gives you everything.
- **Five log levels:** Debug, Info, Warning, Error and Fatal.
- **printf-style messages**, such as `LOG_INFO("Net", "Ping %d ms", ping)`. The compiler checks that the values match the format.
- **Three outputs at once:** the console, a log file, and your own function (for an in-game console, say).
- **Safe for crashes.** The log file is flushed after every message, so nothing is lost if the program crashes.
- **Safe for threads.** Any thread can log at any time.
- **Built-in profiler.** Per-frame and per-block timings, slow-frame warnings and a report at the end.
- **Your choice of build:** a static library, a shared library (DLL), or header-only with nothing to build.
- **C++17 or newer**, on MSVC (Visual Studio), GCC and Clang. It asks for C++17 and nothing more, so it never holds your project back.

Everything lives in the `jerlogger` namespace, for example `jerlogger::Logger`. The only names outside it are the `LOG_*` and `PERF_*` macros.

---

## Adding JerLogger to your project

Pick **one** of the three options below. If you are not sure, use **Option A** if your project uses CMake, and **Option C** if it does not.

### Option A: CMake, building the library with your project (recommended)

1. Copy this repository into your project, for example into `external/general-logger`. You can also add it as a git submodule.
2. Add two lines to your `CMakeLists.txt`:

```cmake
add_subdirectory(external/general-logger)
target_link_libraries(MyGame PRIVATE JerLogger::JerLogger)   # MyGame = your executable target
```

To skip copying the files, CMake can download them for you instead:

```cmake
include(FetchContent)
FetchContent_Declare(jerlogger
    GIT_REPOSITORY https://github.com/JeromeIsntDev/general-logger.git
    GIT_TAG        main)
FetchContent_MakeAvailable(jerlogger)

target_link_libraries(MyGame PRIVATE JerLogger::JerLogger)
```

That's it. Write `#include <jerlogger/jerlogger.h>` in your code.

#### Static library or DLL?

- A **static library** (the default) is copied into your `.exe` when it is built. There is nothing extra to ship. Use it for one self-contained program.
- A **shared library / DLL** (`jerlogger.dll` on Windows, `libjerlogger.so` on Linux) is a separate file your program loads at start-up. Use it when several programs or plugins should share one copy of the logger.

To build the DLL, set this **before** `add_subdirectory` / `FetchContent_MakeAvailable`:

```cmake
set(JERLOGGER_BUILD_SHARED ON CACHE BOOL "" FORCE)
```

You never define the import/export macros yourself; CMake does it for you. On Windows the DLL must sit next to your `.exe` when you run it (with MinGW it is called `libjerlogger.dll`).

### Option B: CMake, using an installed copy

Build and install JerLogger once:

```powershell
cmake -S . -B build
cmake --build build --config Release
cmake --install build --config Release --prefix C:/libs/jerlogger
```

Then, in your project:

```cmake
find_package(JerLogger REQUIRED)      # run CMake with -DCMAKE_PREFIX_PATH=C:/libs/jerlogger
target_link_libraries(MyGame PRIVATE JerLogger::JerLogger)
```

### Option C: header-only (no CMake and no build step)

1. Copy the `include/jerlogger` folder into your project.
2. Add the folder that *contains* `jerlogger` to your compiler's include paths.
3. In **exactly one** `.cpp` file (for example `main.cpp`), write these two lines:

```cpp
#define JERLOGGER_IMPLEMENTATION
#include <jerlogger/jerlogger.h>
```

4. In every other file, just `#include <jerlogger/jerlogger.h>`.

- The `#define` tells that one file to also compile the logger's code. In two files you get "multiple definition" errors; in none you get "undefined reference" errors.
- Do **not** define `JERLOGGER_SHARED` here — that macro belongs to the compiled library only.
- With CMake, link `JerLogger::HeaderOnly` instead of `JerLogger::JerLogger`; it adds the include folder and `-pthread` for you.

---

## Your first program

```cpp
#include <jerlogger/jerlogger.h>

int main()
{
    // 1. Start the logger. Messages go to the console and to game.log.
    jerlogger::Logger::Get().Init("game.log");

    // 2. Log things.
    LOG_INFO("Main", "Hello from JerLogger!");
    LOG_WARNING("Main", "Only %d lives left", 1);

    // 3. Stop the logger before the program ends.
    jerlogger::Logger::Get().Shutdown();
}
```

Output, both in the console and in `game.log`:

```
[14:03:27.512][INFO ][Main] Hello from JerLogger!
[14:03:27.512][WARN ][Main] Only 1 lives left
```

`Logger::Get()` always returns the same logger. You never create one yourself, and you can call it from any file.

[`examples/basic.cpp`](examples/basic.cpp) walks through **every** feature with comments explaining when to use each one. Start there once you have this working.

---

## Writing log messages

### The four everyday macros

```cpp
LOG_DEBUG  ("Physics", "Body %d at (%.1f, %.1f)", id, x, y);
LOG_INFO   ("Level",   "Loaded %s", levelName.c_str());
LOG_WARNING("Audio",   "Sound '%s' missing, using default", file.c_str());
LOG_ERROR  ("Save",    "Could not write %s", path.c_str());
```

- **First argument, the "system":** a short name for the part of your program that is talking. Pick your own names, such as "Audio", "AI" or "Save". They let you search the log later.
- **Second argument, the format:** the message text, with placeholders for values.
- **The rest:** the values for the placeholders, in order.

### Which level should I use?

| Level | Use it for | Example |
|---|---|---|
| `LOG_DEBUG` | Details you only need while developing | "Player at (10, 4)" |
| `LOG_INFO` | Normal, expected milestones | "Connected to server" |
| `LOG_WARNING` | Something unexpected that you handled | "Config missing, using defaults" |
| `LOG_ERROR` | Something failed, but the program keeps going | "Could not save the game" |
| `LOG_FATAL` | The program cannot continue (it **exits**) | "Required file data.pak not found" |

### Placeholder cheat sheet

| Placeholder | Type | Example call | Prints |
|---|---|---|---|
| `%d` | `int` | `LOG_INFO("A", "%d", 42)` | `42` |
| `%u` | `unsigned int` | `LOG_INFO("A", "%u", 7u)` | `7` |
| `%lld` / `%llu` | `long long` / `unsigned long long` | `LOG_INFO("A", "%llu", 5ull)` | `5` |
| `%zu` | `size_t` (e.g. `vector.size()`) | `LOG_INFO("A", "%zu", v.size())` | `3` |
| `%f` / `%.2f` | `double` / `float` | `LOG_INFO("A", "%.2f", 3.14159)` | `3.14` |
| `%s` | C string (`const char*`) | `LOG_INFO("A", "%s", name.c_str())` | `Alex` |
| `%%` | a literal `%` sign | `LOG_INFO("A", "100%%")` | `100%` |

> **`std::string` needs `.c_str()`** when used with `%s`. GCC and Clang warn you if a placeholder doesn't match its value.

### Text that might contain `%`

Never pass text you did not write yourself (player names, chat, file contents) as the format. A `%` inside it would be read as a placeholder. Use `Log()`, which writes the text exactly as it is:

```cpp
jerlogger::Logger::Get().Log(jerlogger::LogLevel::Info, "Chat", playerMessage);
```

### Choosing the level at run time

The macros fix the level when you write the code. When the level comes from data (a script, a server), use `LogF`:

```cpp
jerlogger::Logger::Get().LogF(severityFromServer, "Server", "Code %d", code);
```

---

## Where the messages go

| Output | On by default? | How to change it |
|---|---|---|
| Console | Yes | `SetConsoleOutput(false)` turns it off |
| Log file | When you pass a file name to `Init` | `Init("")` gives console only |
| Your own function | No | `SetEntryOutput(...)` |

Debug, Info and Warning go to `stdout`. Error and Fatal go to `stderr`. The log file is emptied each time the program starts.

### Coloured console output

```cpp
jerlogger::Logger::Get().SetColorOutput(true);
```

Each level gets its own colour: Debug cyan, Info white, Warning yellow, Error red, Fatal magenta. This works in Windows Terminal, VS Code and Linux/macOS terminals. Colours are off by default, because if the output is redirected to a file the colour codes end up in it as junk characters. The log file never contains colour codes.

### Sending messages to your own function

This is useful for an in-game console, an editor window, or another library such as SDL:

```cpp
jerlogger::Logger::Get().SetEntryOutput([](const std::string& entry) {
    myConsole.AddLine(entry);        // entry = "[14:03:27.512][INFO ][Main] Hello"
});

jerlogger::Logger::Get().SetEntryOutput(nullptr);   // stop sending
```

> Your function **must not log** itself. It runs while the logger is busy writing, so logging from inside it would freeze the program.

---

## Choosing which messages appear

### While the program runs

Pass a minimum level to `Init`, or change it at any time. Anything below it is ignored:

```cpp
jerlogger::Logger::Get().Init("game.log", jerlogger::LogLevel::Warning);  // only Warning, Error, Fatal
jerlogger::Logger::Get().SetMinimumLevel(jerlogger::LogLevel::Debug);      // show everything again
```

A common setup shows everything while developing and only problems in the released game:

```cpp
#ifdef NDEBUG   // defined by Release builds
    jerlogger::Logger::Get().Init("game.log", jerlogger::LogLevel::Warning);
#else
    jerlogger::Logger::Get().Init("game.log");
#endif
```

### Removing messages from the program entirely (advanced)

Define `JERLOGGER_ACTIVE_LEVEL` for your whole project. Lower-level macros then disappear from the compiled program, and so does any work done in their arguments:

```cmake
target_compile_definitions(MyGame PRIVATE JERLOGGER_ACTIVE_LEVEL=2)   # keep Warning and above
```

| Value | Kept macros |
|---|---|
| `0` (default) | all |
| `1` | `LOG_INFO` and above |
| `2` | `LOG_WARNING` and above |
| `3` | `LOG_ERROR` and `LOG_FATAL` |
| `4` | `LOG_FATAL` only (it is never removed) |

---

## Measuring performance

The profiler answers the question "which part of my program is slow?"

### Step by step

```cpp
jerlogger::Logger::Get().Init("game.log");      // 1. start the Logger first
jerlogger::PerfLogger::Get().Init();            // 2. then the profiler

while (running) {
    PERF_BEGIN();                               // 3. top of the loop: a frame starts

    {
        PERF_SCOPE("Update");                   // 4. time a block of code
        UpdateGame();
    }                                           //    (the timer stops at this brace)
    {
        PERF_SCOPE("Render");
        DrawEverything();
    }

    PERF_END();                                 // 5. bottom of the loop: the frame ends
}

jerlogger::PerfLogger::Get().Shutdown();        // 6. profiler first: writes the report
jerlogger::Logger::Get().Shutdown();            // 7. then the Logger
```

### What you get

**Slow-frame warnings.** When a frame takes longer than 33.3 ms (below 30 FPS), you get a breakdown of where the time went:

```
[WARN ][PerfLogger] SLOW FRAME #3 - 43.01ms (>33.30ms). Breakdown: [Update: 2.00ms] [Render: 40.00ms]
```

For a 60 FPS target, call `jerlogger::PerfLogger::Get().EndFrame(16.6);` instead of `PERF_END();`.

**A report at shutdown.** It is logged, and also saved to `perf_report.txt` (or the file you pass to `Init`). The slowest parts are listed first:

```
=== Performance Report (300 frames) ===
Label                        Count     Avg(ms)     Min(ms)     Max(ms)
Frame                          300      16.412      15.980      43.012
Render                         300      10.120       9.870      40.003
Update                         300       2.004       1.998       2.120
```

### More profiler tools

| You want to... | Use |
|---|---|
| Time a block with a label built at run time | `jerlogger::ScopedPerfTimer timer(labelString);` |
| Add a time you measured yourself (e.g. GPU) | `jerlogger::PerfLogger::Get().RecordSample("GPU", ms);` |
| Show live numbers, e.g. in a debug overlay | `jerlogger::PerfStats s = jerlogger::PerfLogger::Get().GetStats("Render");` then `s.AverageMs()`, `s.minMs`, `s.maxMs`, `s.count` |
| Print the report now | `jerlogger::PerfLogger::Get().PrintReport();` |
| Start counting from zero (e.g. per level) | `jerlogger::PerfLogger::Get().Reset();` |
| Remove all profiling from a build | add the definition `JERLOGGER_ENABLE_PERF=0` |

---

## Ending the program on a fatal error

```cpp
if (!LoadCoreAssets()) {
    LOG_FATAL("Startup", "Could not load core assets from %s", dir.c_str());
}
```

`LOG_FATAL` writes the message, saves the log file and **ends the program** with exit code `EXIT_FAILURE`. The exit is immediate, so static destructors do not run. Use it only when continuing makes no sense; if the program can carry on, use `LOG_ERROR` instead.

---

## Reference

### `jerlogger::Logger` (get it with `jerlogger::Logger::Get()`)

| Function | What it does |
|---|---|
| `Init(file = "", level = Debug)` | Starts logging. Returns `false` if the file could not be opened (the console still works). |
| `Shutdown()` | Saves and closes the file. Messages after this are ignored. |
| `Log(level, system, text)` | Logs text exactly as given, with no placeholders. |
| `LogF(level, system, format, ...)` | Logs with placeholders and a level chosen at run time. |
| `Fatal(system, format, ...)` | Logs and ends the program (what `LOG_FATAL` calls). |
| `SetMinimumLevel(level)` / `GetMinimumLevel()` | Changes or reads which levels are shown. |
| `IsEnabled(level)` | `true` if a message at that level would be written. |
| `IsInitialized()` | `true` between `Init()` and `Shutdown()`. |
| `SetConsoleOutput(bool)` | Console printing on/off (default on). |
| `SetColorOutput(bool)` | Console colours on/off (default off). |
| `SetEntryOutput(function)` | Also sends every message to your function (`nullptr` to stop). |
| `GetLogFilePath()` | The open log file's path, or `""`. |

### `jerlogger::PerfLogger` (get it with `jerlogger::PerfLogger::Get()`)

| Function | What it does |
|---|---|
| `Init(writeReport = true, file = "perf_report.txt")` | Starts profiling. |
| `Shutdown()` | Writes the report (if enabled) and stops. |
| `BeginFrame()` / `EndFrame(slowMs = 33.3)` | Marks the start and end of a frame (`PERF_BEGIN` / `PERF_END`). |
| `RecordSample(label, ms)` | Adds a timing by hand. |
| `GetStats(label)` | Returns a `PerfStats` with `minMs`, `maxMs`, `totalMs`, `count`, `AverageMs()`. |
| `PrintReport()` | Logs the report now. |
| `CurrentFrame()` | Number of frames finished. |
| `Reset()` | Clears all results. |
| `IsInitialized()` | `true` between `Init()` and `Shutdown()`. |

### Macros

| Macro | Same as |
|---|---|
| `LOG_DEBUG(system, format, ...)` | `Logger::Get().LogF(LogLevel::Debug, ...)` |
| `LOG_INFO(system, format, ...)` | `Logger::Get().LogF(LogLevel::Info, ...)` |
| `LOG_WARNING(system, format, ...)` | `Logger::Get().LogF(LogLevel::Warning, ...)` |
| `LOG_ERROR(system, format, ...)` | `Logger::Get().LogF(LogLevel::Error, ...)` |
| `LOG_FATAL(system, format, ...)` | `Logger::Get().Fatal(...)` |
| `PERF_SCOPE(label)` | `ScopedPerfTimer` with a hidden variable name |
| `PERF_BEGIN()` / `PERF_END()` | `PerfLogger::Get().BeginFrame()` / `EndFrame()` |

### CMake options

| Option | Default | Meaning |
|---|---|---|
| `JERLOGGER_BUILD_SHARED` | follows `BUILD_SHARED_LIBS`, else `OFF` | Build a DLL / shared library instead of a static library |
| `JERLOGGER_BUILD_EXAMPLES` | `ON` only when built on its own | Build `examples/basic.cpp` |
| `JERLOGGER_BUILD_TESTS` | `ON` only when built on its own | Build the tests, run them with `ctest` |
| `JERLOGGER_INSTALL` | `ON` only when built on its own | Enable `cmake --install` and `find_package` |

Your own project only needs to compile with **C++17 or newer**. JerLogger asks for C++17 at most, so a C++20, 23 or 26 project can use it unchanged.

---

## Common mistakes

| Symptom | Cause and fix |
|---|---|
| Nothing is logged | `Init()` was not called, or the level is below the minimum. Call `Init()` first. |
| `ScopedPerfTimer` always reads 0 | It was written as `jerlogger::ScopedPerfTimer("x");` without a variable name. Write `jerlogger::ScopedPerfTimer t("x");` or use `PERF_SCOPE("x");`. |
| Garbage or a crash with `%s` | A `std::string` was passed. Use `name.c_str()`. |
| The perf report is missing from the log | `Logger::Shutdown()` ran before `PerfLogger::Shutdown()`. Shut the profiler down first. |
| "multiple definition" errors (header-only) | `JERLOGGER_IMPLEMENTATION` is defined in more than one `.cpp`. Keep it in exactly one. |
| "undefined reference to jerlogger::Logger" | Header-only: no `.cpp` defines `JERLOGGER_IMPLEMENTATION`. CMake: `target_link_libraries(... JerLogger::JerLogger)` is missing. |
| The program won't start on Windows (DLL build) | `jerlogger.dll` is not next to the `.exe`. Copy it there. |
| Strange characters like `[33m` in the output | Colours are on while the output is redirected. Call `SetColorOutput(false)`. |
| The program freezes when logging | Your `SetEntryOutput` function logs. It must not. |

---

## Building and testing this repository

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Add `-DJERLOGGER_BUILD_SHARED=ON` to build the DLL instead of a static library. The example program ends up in `build/bin/`.

### Folder layout

```
include/jerlogger/
  jerlogger.h              <- the one header you include
  logger.h                 jerlogger::Logger and jerlogger::LogLevel
  logger_performance.h     jerlogger::PerfLogger, ScopedPerfTimer, PerfStats
  logger_macros.h          LOG_* and PERF_* macros
  logger_config.h          compiler and DLL settings (internal)
  detail/                  the implementation (internal)
src/jerlogger.cpp          compiles the library
examples/basic.cpp         a commented tour of every feature
tests/                     automated tests
```

## License

See [LICENSE](LICENSE).
