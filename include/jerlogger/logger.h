/**
 * @file logger.h
 * @brief Declares jerlogger::Logger, a thread-safe logger, and jerlogger::LogLevel.
 *
 * @details
 * Every entry the logger writes has the same shape:
 * @code
 * [14:03:27.512][INFO ][Render] Loaded 12 textures
 *  timestamp     level   system  message
 * @endcode
 *
 * Entries can go to three places at once: the console, a log file and a
 * callback function of your choice. Most code uses the LOG_* macros from
 * logger_macros.h instead of calling Logger directly.
 *
 * @code
 * jerlogger::Logger::Get().Init("game.log");
 * LOG_INFO("Main", "Hello %s", "world");
 * jerlogger::Logger::Get().Shutdown();
 * @endcode
 */

#pragma once

#include "jerlogger/logger_config.h"

#include <functional>
#include <string>
#include <string_view>

namespace jerlogger
{

    /**
     * @brief How important a log entry is, from least to most severe.
     *
     * The logger drops every entry below its minimum level
     * (see Logger::SetMinimumLevel()).
     */
    enum class LogLevel : int {
        Debug = 0,        ///< Detailed information that is only useful while developing.
        Info,             ///< Normal events, such as "level loaded" or "connected to server".
        Warning,          ///< Something unexpected that the program can recover from.
        Error,            ///< Something failed, but the program can keep running.
        Fatal             ///< An unrecoverable error: the entry is written and the program exits.
    };

    /**
     * @brief Thread-safe singleton logger.
     *
     * There is exactly one Logger per program, reached through Logger::Get().
     * Every member function can be called from any thread.
     *
     * @note The logger is never destroyed, so it is safe to log from static
     *       destructors and from threads that are still running at exit.
     */
    class JERLOGGER_API Logger
    {
    public:
        /**
         * @brief Function type used by SetEntryOutput().
         * @param entry The fully formatted entry, without a trailing newline.
         */
        using OutputCallback = std::function<void(const std::string& entry)>;

        /**
         * @brief Returns the one and only Logger.
         * @return A reference to the logger, valid for the whole program.
         */
        static Logger& Get() noexcept;

        Logger(const Logger&)            = delete;
        Logger& operator=(const Logger&) = delete;

        /**
         * @brief Starts the logger. Call it once, near the top of main().
         *
         * Calling Init() again closes the current file and applies the new settings.
         *
         * @param logFilePath  File to write entries to. It is overwritten on every run.
         *                     Pass an empty string to log to the console only.
         * @param minimumLevel Entries below this level are ignored.
         * @return @c false if a file was requested but could not be opened.
         *         The logger still works (console only) in that case.
         */
        bool Init(std::string_view logFilePath = {}, LogLevel minimumLevel = LogLevel::Debug);

        /**
         * @brief Flushes and closes the log file and stops logging.
         *
         * Entries logged after Shutdown() are ignored. Calling it twice is harmless.
         */
        void Shutdown();

        /**
         * @brief Tells whether Init() has been called (and Shutdown() has not).
         * @return @c true while the logger is running.
         */
        [[nodiscard]] bool IsInitialized() const noexcept;

        /**
         * @brief Tells whether an entry at @p level would currently be written.
         *
         * Useful to skip expensive work that only feeds a log message.
         *
         * @param level The level to test.
         * @return @c true if the logger is running and @p level is at or above the minimum.
         */
        [[nodiscard]] bool IsEnabled(LogLevel level) const noexcept;

        /**
         * @brief Changes the minimum level while the program is running.
         * @param level Entries below this level are ignored from now on.
         */
        void SetMinimumLevel(LogLevel level) noexcept;

        /**
         * @brief Returns the current minimum level.
         * @return The level set by Init() or SetMinimumLevel().
         */
        [[nodiscard]] LogLevel GetMinimumLevel() const noexcept;

        /**
         * @brief Writes one entry, exactly as given (no formatting).
         *
         * Use this for text that may contain a @c % character, such as user input.
         *
         * @param level   How important the entry is.
         * @param system  Short name of the part of the program logging, e.g. "Audio".
         * @param message The text to write.
         * @warning LogLevel::Fatal ends the program after writing the entry.
         */
        void Log(LogLevel level, std::string_view system, std::string_view message);

        /**
         * @brief Writes one entry built from a printf-style format string.
         *
         * The LOG_DEBUG, LOG_INFO, LOG_WARNING and LOG_ERROR macros call this.
         *
         * @param level  How important the entry is.
         * @param system Short name of the part of the program logging, e.g. "Audio".
         * @param fmt    printf-style format, e.g. "Loaded %d files". Never pass user
         *               input here; use Log() for that.
         * @param ...    Values for the format.
         * @warning LogLevel::Fatal ends the program after writing the entry.
         */
        void LogF(LogLevel level, std::string_view system, const char* fmt, ...)
            JERLOGGER_PRINTF_FMT(4, 5);

        /**
         * @brief Writes a Fatal entry and ends the program. Never returns.
         *
         * The entry is written to every output and the file is flushed, then the
         * program exits with @c EXIT_FAILURE. The LOG_FATAL macro calls this.
         *
         * @param system Short name of the part of the program logging.
         * @param fmt    printf-style format.
         * @param ...    Values for the format.
         */
        [[noreturn]] void Fatal(std::string_view system, const char* fmt, ...)
            JERLOGGER_PRINTF_FMT(3, 4);

        /**
         * @brief Sends every entry to your own function as well.
         *
         * Use it to show logs in an in-game console, a GUI, or another library's logger.
         *
         * @param func Function called with each entry. Pass @c nullptr to remove it.
         * @warning The function runs while the logger is locked, so it must not log.
         */
        void SetEntryOutput(OutputCallback func);

        /**
         * @brief Turns printing to the console on or off. It is on by default.
         *
         * Debug, Info and Warning go to stdout. Error and Fatal go to stderr.
         *
         * @param enabled @c true to print to the console.
         */
        void SetConsoleOutput(bool enabled) noexcept;

        /**
         * @brief Turns coloured console output on or off. It is off by default.
         *
         * Colours work in Windows Terminal, VS Code and Linux/macOS terminals.
         * Leave them off if the output is redirected to a file, or the file will
         * contain colour codes. The log file itself never contains colour codes.
         *
         * @param enabled @c true to colour each entry by its level.
         */
        void SetColorOutput(bool enabled) noexcept;

        /**
         * @brief Returns the path of the open log file.
         * @return The path given to Init(), or an empty string if no file is open.
         */
        [[nodiscard]] std::string GetLogFilePath() const;

    private:
        Logger();
        ~Logger() = default;

        [[noreturn]] void HandleFatal(std::string_view system, std::string_view message);

        struct Impl;
        Impl* m_impl;
    };

}        // namespace jerlogger

#include "jerlogger/logger_macros.h"
