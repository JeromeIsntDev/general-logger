// =============================================================================
//  JerLogger example: a tour of every feature, using a fake game loop.
//
//  Build it with CMake (it is built by default when this repo is the top-level
//  project) and run `jerlogger_example`. Pass `--fatal` to see LOG_FATAL.
//
//  It creates two files next to where it runs:
//    example.log        every log entry
//    example_perf.txt   the performance report written at shutdown
// =============================================================================

// The only header you ever need. It brings in jerlogger::Logger,
// jerlogger::PerfLogger, jerlogger::ScopedPerfTimer and every LOG_* / PERF_* macro.
#include <jerlogger/jerlogger.h>

#include <chrono>
#include <string>
#include <vector>

namespace {

// Stands in for real work so the profiler has something to measure.
// (It spins instead of sleeping because sleeps are rounded up to ~15 ms on Windows.)
void FakeWork(int milliseconds)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < end) {
    }
}

// One pass of a game loop, timed with every profiling tool.
void RunFrame(int frame)
{
    // -------------------------------------------------------------------------
    // 9. Time whole frames: PERF_BEGIN() / PERF_END()
    //
    //    Put them at the top and bottom of the main loop. Frames slower than
    //    33.3 ms (under 30 FPS) log a warning listing every timed scope, so you
    //    can see what made that frame slow. For a different limit, call
    //    jerlogger::PerfLogger::Get().EndFrame(16.6) instead of PERF_END() (60 FPS).
    // -------------------------------------------------------------------------
    PERF_BEGIN();

    // -------------------------------------------------------------------------
    // 10. Time a block of code: PERF_SCOPE("Label")
    //
    //     It measures from this line to the closing brace of the block.
    //     Wrap each big system (update, physics, render, audio) in one.
    // -------------------------------------------------------------------------
    {
        PERF_SCOPE("Update");
        FakeWork(2);
    }
    {
        PERF_SCOPE("Render");
        FakeWork(frame == 3 ? 40 : 3); // frame 3 is deliberately slow
    }

    // -------------------------------------------------------------------------
    // 11. The same without a macro: jerlogger::ScopedPerfTimer
    //
    //     Use it when the label is built at run time. It must be a named
    //     variable, otherwise it stops immediately and measures nothing.
    // -------------------------------------------------------------------------
    {
        jerlogger::ScopedPerfTimer timer("Audio");
        FakeWork(1);
    }

    PERF_END();
}

} // namespace

int main(int argc, char** argv)
{
    jerlogger::Logger& logger = jerlogger::Logger::Get();

    // -------------------------------------------------------------------------
    // 1. Start the logger: Logger::Init(file, minimumLevel)
    //
    //    Call it once, at the very top of main(), before anything logs.
    //    - The file is created (or emptied) every run. Pass "" for console only.
    //    - The level is the least important entry you want to see. A common
    //      pattern is everything while developing and Warning+ in release:
    //          #ifdef NDEBUG
    //              logger.Init("game.log", jerlogger::LogLevel::Warning);
    //          #else
    //              logger.Init("game.log");
    //          #endif
    //    - It returns false if the file could not be opened (for example the
    //      folder does not exist). Logging still works on the console.
    // -------------------------------------------------------------------------
    if (!logger.Init("example.log", jerlogger::LogLevel::Debug)) {
        LOG_WARNING("Main", "Could not open example.log, logging to the console only");
    }

    // -------------------------------------------------------------------------
    // 2. Optional console settings
    //
    //    SetColorOutput(true)   colours each level in the terminal. Use it when you
    //                           read logs live; leave it off when the output is
    //                           piped into a file or a CI system.
    //    SetConsoleOutput(false) stops printing to the terminal. Use it when a GUI
    //                           or in-game console (see step 3) shows the logs.
    // -------------------------------------------------------------------------
    logger.SetColorOutput(true);

    // -------------------------------------------------------------------------
    // 3. Send entries somewhere else too: Logger::SetEntryOutput(function)
    //
    //    Use case: an in-game console, an editor's log window, or forwarding to
    //    another library's logger (SDL_Log, Android logcat, ...).
    //    The function must not log, because it runs while the logger is locked.
    //    Pass nullptr to remove it again.
    // -------------------------------------------------------------------------
    std::vector<std::string> inGameConsole;
    logger.SetEntryOutput([&inGameConsole](const std::string& entry) {
        inGameConsole.push_back(entry);
    });

    // -------------------------------------------------------------------------
    // 4. Log with the macros: LOG_DEBUG / LOG_INFO / LOG_WARNING / LOG_ERROR
    //
    //    The first argument names the part of the program that is logging
    //    ("Audio", "Render", "Save"...), so you can search the log for it.
    //    The rest works exactly like printf: %d int, %s C string, %.2f float,
    //    %llu unsigned long long. The compiler warns if they do not match.
    //
    //    Which level to choose:
    //      DEBUG    details you only want while developing ("player at x,y")
    //      INFO     normal milestones ("level loaded", "connected")
    //      WARNING  something odd that you recovered from ("missing sound, using default")
    //      ERROR    something failed but the program can continue ("save failed")
    // -------------------------------------------------------------------------
    LOG_INFO("Main", "JerLogger example starting (%d arguments)", argc);
    LOG_DEBUG("Config", "Window size %dx%d", 1280, 720);
    LOG_WARNING("Audio", "Device '%s' not found, using the default device", "Speakers");
    LOG_ERROR("Save", "Could not write save slot %d", 2);

    // -------------------------------------------------------------------------
    // 5. Log without formatting: Logger::Log(level, system, text)
    //
    //    Use it for text you did not write yourself (player names, chat, file
    //    contents). A '%' in such text would confuse the printf-style macros,
    //    but Log() writes it exactly as it is.
    // -------------------------------------------------------------------------
    const std::string playerName = "100%_Speedrunner";
    logger.Log(jerlogger::LogLevel::Info, "Lobby", "Player joined: " + playerName);

    // -------------------------------------------------------------------------
    // 6. Log with a level chosen at run time: Logger::LogF(level, system, fmt, ...)
    //
    //    The macros fix the level in the code. LogF lets you pick it from data,
    //    for example a severity received from a server or a script.
    // -------------------------------------------------------------------------
    const jerlogger::LogLevel scriptSeverity = jerlogger::LogLevel::Warning;
    logger.LogF(scriptSeverity, "Script", "Script reported issue #%d", 7);

    // -------------------------------------------------------------------------
    // 7. Change or query the level while running
    //
    //    SetMinimumLevel()  e.g. a "verbose logging" toggle in a debug menu.
    //    IsEnabled(level)   skip expensive work that only feeds a log message.
    // -------------------------------------------------------------------------
    logger.SetMinimumLevel(jerlogger::LogLevel::Info);
    LOG_DEBUG("Main", "You will not see this, Debug is now below the minimum");

    if (logger.IsEnabled(jerlogger::LogLevel::Debug)) {
        // Building a big debug dump here would be wasted work while Debug is off.
    }
    logger.SetMinimumLevel(jerlogger::LogLevel::Debug);

    // -------------------------------------------------------------------------
    // 8. Start the profiler: PerfLogger::Init(writeReportOnShutdown, reportPath)
    //
    //    Use case: finding out which part of a frame is slow, or checking that
    //    an optimisation actually helped. Start it after the Logger, because
    //    it reports through the Logger.
    // -------------------------------------------------------------------------
    jerlogger::PerfLogger& perf = jerlogger::PerfLogger::Get();
    perf.Init(true, "example_perf.txt");

    for (int frame = 0; frame < 5; ++frame) RunFrame(frame); // steps 9 to 11 are in RunFrame()

    // -------------------------------------------------------------------------
    // 12. Add a timing you measured yourself: PerfLogger::RecordSample(label, ms)
    //
    //     Use case: times that are not a C++ scope, such as a GPU timer or a
    //     duration reported by another library.
    // -------------------------------------------------------------------------
    perf.RecordSample("GPU", 4.2);

    // -------------------------------------------------------------------------
    // 13. Read results while running: GetStats(label), CurrentFrame(), PrintReport()
    //
    //     GetStats   show live numbers in a debug overlay.
    //     PrintReport log the whole table now, e.g. when a debug key is pressed.
    // -------------------------------------------------------------------------
    const jerlogger::PerfStats render = perf.GetStats("Render");
    LOG_INFO("Perf", "Render: avg %.2fms, worst %.2fms over %llu frames", render.AverageMs(),
             render.maxMs, static_cast<unsigned long long>(perf.CurrentFrame()));
    perf.PrintReport();

    // -------------------------------------------------------------------------
    // 14. Start measuring again from zero: PerfLogger::Reset()
    //
    //     Use case: measure each level or menu separately. Here the first
    //     "level" is finished, so the report at shutdown only covers the second.
    // -------------------------------------------------------------------------
    perf.Reset();
    LOG_INFO("Main", "Loading the second level");
    for (int frame = 0; frame < 3; ++frame) RunFrame(frame);

    // -------------------------------------------------------------------------
    // 15. Unrecoverable errors: LOG_FATAL(system, fmt, ...)
    //
    //     Writes the entry, flushes the file and ends the program with
    //     EXIT_FAILURE. Use it only when continuing makes no sense (missing core
    //     assets, out of memory). Run this example with --fatal to try it.
    // -------------------------------------------------------------------------
    if (argc > 1 && std::string(argv[1]) == "--fatal") {
        LOG_FATAL("Main", "Fatal requested from the command line");
    }

    LOG_INFO("Main", "The in-game console received %zu entries", inGameConsole.size());

    // -------------------------------------------------------------------------
    // 16. Shut down, profiler first: PerfLogger::Shutdown(), then Logger::Shutdown()
    //
    //     The profiler logs its final report through the Logger, so the Logger
    //     must still be running. Logger::Shutdown() flushes and closes the file.
    // -------------------------------------------------------------------------
    logger.SetEntryOutput(nullptr); // inGameConsole is about to go out of scope
    perf.Shutdown();
    logger.Shutdown();
    return 0;
}
