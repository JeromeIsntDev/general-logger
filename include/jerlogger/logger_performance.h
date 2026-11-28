/**
 * @file logger_performance.h
 * @brief Declares jerlogger::PerfLogger, a frame and scope profiler, and its helpers.
 *
 * @details
 * PerfLogger measures how long things take. It records:
 * - **frames**: the time between BeginFrame() and EndFrame(), stored under the label "Frame";
 * - **scopes**: any block of code wrapped in a ScopedPerfTimer or PERF_SCOPE().
 *
 * For every label it keeps the minimum, maximum and average time. It warns
 * about slow frames and prints a report when it shuts down. Results are
 * written through jerlogger::Logger, so start the Logger first.
 *
 * @code
 * jerlogger::Logger::Get().Init("game.log");
 * jerlogger::PerfLogger::Get().Init();
 *
 * while (running) {
 *     PERF_BEGIN();
 *     {
 *         PERF_SCOPE("Physics");
 *         UpdatePhysics();
 *     }
 *     PERF_END();
 * }
 *
 * jerlogger::PerfLogger::Get().Shutdown();
 * jerlogger::Logger::Get().Shutdown();
 * @endcode
 */

#pragma once

#include "jerlogger/logger.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace jerlogger
{

    /**
     * @brief Timing totals for one label, collected since PerfLogger::Init().
     *
     * All times are in milliseconds. Every field is zero if the label was never recorded.
     */
    struct PerfStats {
        double        minMs   = 0.0;        ///< Fastest recorded time.
        double        maxMs   = 0.0;        ///< Slowest recorded time.
        double        totalMs = 0.0;        ///< Sum of every recorded time.
        std::uint64_t count   = 0;          ///< How many times the label was recorded.

        /**
         * @brief Average time per recording.
         * @return totalMs / count, or 0 if nothing was recorded.
         */
        [[nodiscard]] double AverageMs() const noexcept
        {
            return count > 0 ? totalMs / static_cast<double>(count) : 0.0;
        }
    };

    /**
     * @brief Thread-safe singleton profiler.
     *
     * There is exactly one PerfLogger per program, reached through PerfLogger::Get().
     * It does nothing until Init() is called, so timers left in the code cost
     * almost nothing when profiling is not started.
     */
    class JERLOGGER_API PerfLogger
    {
    public:
        /**
         * @brief Returns the one and only PerfLogger.
         * @return A reference to the profiler, valid for the whole program.
         */
        static PerfLogger& Get() noexcept;

        PerfLogger(const PerfLogger&)            = delete;
        PerfLogger& operator=(const PerfLogger&) = delete;

        /**
         * @brief Starts profiling and clears any previous results.
         *
         * Call it after jerlogger::Logger::Init().
         *
         * @param writeReportOnShutdown @c true to log the report and save it to
         *                              @p reportPath when Shutdown() is called.
         * @param reportPath            File for the report. Pass an empty string to
         *                              only log it.
         */
        void Init(bool             writeReportOnShutdown = true,
                  std::string_view reportPath            = "perf_report.txt");

        /**
         * @brief Stops profiling, writes the report (if enabled in Init()) and clears the results.
         *
         * Call it before jerlogger::Logger::Shutdown() so the report can still be logged.
         */
        void Shutdown();

        /**
         * @brief Marks the start of a frame. Call it at the top of your main loop.
         */
        void BeginFrame();

        /**
         * @brief Marks the end of a frame. Call it at the bottom of your main loop.
         *
         * Records the frame time under the label "Frame". If the frame was slower
         * than @p slowFrameThresholdMs, it logs a warning listing every scope timed
         * during that frame. Does nothing if BeginFrame() was not called first.
         *
         * @param slowFrameThresholdMs Frames slower than this many milliseconds are
         *                             reported. 33.3 ms is just under 30 frames per second.
         */
        void EndFrame(double slowFrameThresholdMs = 33.3);

        /**
         * @brief Adds one timing by hand.
         *
         * ScopedPerfTimer calls this for you. Call it yourself if you measured
         * the time some other way (for example a GPU timer).
         *
         * @param label      Name to store the timing under, e.g. "Render".
         * @param durationMs The time in milliseconds.
         */
        void RecordSample(std::string_view label, double durationMs);

        /**
         * @brief Returns the timing totals for one label.
         * @param label The name used with PERF_SCOPE(), ScopedPerfTimer or RecordSample().
         * @return The totals, or all zeros if the label is unknown.
         */
        [[nodiscard]] PerfStats GetStats(std::string_view label) const;

        /**
         * @brief Logs the report now, slowest average first.
         *
         * Shutdown() does this automatically. Call it yourself to see results while
         * the program is running, for example when a debug key is pressed.
         */
        void PrintReport() const;

        /**
         * @brief Returns how many frames have finished since Init() or Reset().
         * @return The number of completed BeginFrame()/EndFrame() pairs.
         */
        [[nodiscard]] std::uint64_t CurrentFrame() const noexcept;

        /**
         * @brief Tells whether Init() has been called (and Shutdown() has not).
         * @return @c true while profiling.
         */
        [[nodiscard]] bool IsInitialized() const noexcept;

        /**
         * @brief Clears all results and the frame count but keeps profiling.
         *
         * Useful to measure one part of the program on its own, such as a single level.
         */
        void Reset();

    private:
        PerfLogger();
        ~PerfLogger() = default;

        struct Impl;
        Impl* m_impl;
    };

    /**
     * @brief Times the block of code it lives in.
     *
     * The timer starts when it is created and records the time when it goes out
     * of scope (at the closing brace). PERF_SCOPE() creates one for you.
     *
     * @code
     * {
     *     jerlogger::ScopedPerfTimer timer("LoadLevel");
     *     LoadLevel();
     * } // the time is recorded here
     * @endcode
     *
     * @warning Always give the timer a name. Writing @c ScopedPerfTimer("x"); without
     *          a variable name destroys it straight away and measures nothing.
     */
    class ScopedPerfTimer
    {
    public:
        /**
         * @brief Starts the timer.
         * @param label Name to store the timing under.
         */
        explicit ScopedPerfTimer(std::string label)
            : m_label(std::move(label)),
              m_start(std::chrono::steady_clock::now())
        {
        }

        /**
         * @brief Stops the timer and records the time with PerfLogger::RecordSample().
         */
        ~ScopedPerfTimer()
        {
            const auto elapsed = std::chrono::steady_clock::now() - m_start;
            PerfLogger::Get().RecordSample(
                m_label, std::chrono::duration<double, std::milli>(elapsed).count());
        }

        ScopedPerfTimer(const ScopedPerfTimer&)            = delete;
        ScopedPerfTimer& operator=(const ScopedPerfTimer&) = delete;

    private:
        std::string                           m_label;
        std::chrono::steady_clock::time_point m_start;
    };

}        // namespace jerlogger
