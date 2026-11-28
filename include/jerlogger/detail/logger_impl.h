#ifndef JERLOGGER_DETAIL_LOGGER_IMPL_H
#define JERLOGGER_DETAIL_LOGGER_IMPL_H

#include "jerlogger/logger.h"

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace jerlogger
{
    namespace detail
    {

        // Indexed by LogLevel.
        inline constexpr const char* kLevelNames[]  = {"DEBUG", "INFO ", "WARN ", "ERROR", "FATAL"};
        inline constexpr const char* kLevelColors[] = {"\033[36m", "\033[37m", "\033[33m",
                                                       "\033[31m", "\033[35m"};
        inline constexpr const char* kColorReset    = "\033[0m";

        inline std::size_t Index(LogLevel level) noexcept
        {
            return static_cast<std::size_t>(level);
        }

        inline std::string Timestamp()
        {
            using namespace std::chrono;
            const auto now = system_clock::now();
            const auto t   = system_clock::to_time_t(now);
            const auto ms  = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;

            // std::localtime may return a shared static buffer, so copy it out under a
            // lock. (localtime_s / localtime_r would avoid this but are not standard C++.)
            std::tm timeBuf{};
            {
                static std::mutex timeMutex;
                std::lock_guard   lock(timeMutex);
#if defined(_MSC_VER)
#    pragma warning(push)
#    pragma warning(disable : 4996)        // "localtime may be unsafe": guarded above
#endif
                const std::tm* local = std::localtime(&t);
#if defined(_MSC_VER)
#    pragma warning(pop)
#endif
                if (local == nullptr) return "??:??:??.???";
                timeBuf = *local;
            }

            std::ostringstream oss;
            oss << std::put_time(&timeBuf, "%H:%M:%S") << '.' << std::setfill('0') << std::setw(3)
                << ms.count();
            return oss.str();
        }

        inline std::string FormatV(const char* fmt, va_list args)
        {
            if (fmt == nullptr) return {};

            // First pass measures, second pass writes straight into the string.
            va_list argsCopy;
            va_copy(argsCopy, args);
            const int size = std::vsnprintf(nullptr, 0, fmt, argsCopy);
            va_end(argsCopy);

            if (size < 0) return std::string("[format error] ") + fmt;

            std::string result(static_cast<std::size_t>(size) + 1, '\0');
            std::vsnprintf(result.data(), result.size(), fmt, args);
            result.resize(static_cast<std::size_t>(size));
            return result;
        }

        inline std::string BuildEntry(LogLevel level, std::string_view system,
                                      std::string_view message)
        {
            std::string entry;
            entry.reserve(32 + system.size() + message.size());
            entry.append("[").append(Timestamp()).append("][").append(kLevelNames[Index(level)]);
            entry.append("][").append(system).append("] ").append(message);
            return entry;
        }

    }        // namespace detail

    struct Logger::Impl {
        mutable std::mutex mutex;        // guards file, filePath and output
        std::ofstream      file;
        std::string        filePath;
        OutputCallback     output;

        std::atomic<int>  minLevel{static_cast<int>(LogLevel::Debug)};
        std::atomic<bool> initialized{false};
        std::atomic<bool> fatalOccurred{false};
        std::atomic<bool> consoleOutput{true};
        std::atomic<bool> colorOutput{false};

        // Sends one entry to the console, the file and the callback. Caller holds the mutex.
        void Write_Unlocked(LogLevel level, const std::string& entry)
        {
            if (consoleOutput.load(std::memory_order_relaxed)) {
                std::FILE* stream = level >= LogLevel::Error ? stderr : stdout;
                if (colorOutput.load(std::memory_order_relaxed)) {
                    std::fprintf(stream, "%s%s%s\n", detail::kLevelColors[detail::Index(level)],
                                 entry.c_str(), detail::kColorReset);
                } else {
                    std::fprintf(stream, "%s\n", entry.c_str());
                }
                if (level >= LogLevel::Warning) std::fflush(stream);
            }
            if (file.is_open()) file << entry << std::endl;
            if (output) output(entry);
        }
    };

    Logger& Logger::Get() noexcept
    {
        // Intentionally leaked so it outlives every static object and thread.
        static Logger* instance = new Logger();
        return *instance;
    }

    Logger::Logger()
        : m_impl(new Impl())
    {
    }

    bool Logger::Init(std::string_view logFilePath, LogLevel minimumLevel)
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->minLevel.store(static_cast<int>(minimumLevel));
        if (m_impl->file.is_open()) m_impl->file.close();
        m_impl->filePath.clear();

        bool ok = true;
        if (!logFilePath.empty()) {
            m_impl->filePath = std::string(logFilePath);
            m_impl->file.open(m_impl->filePath, std::ios::out | std::ios::trunc);
            if (!m_impl->file.is_open()) {
                ok = false;
                std::fprintf(stderr, "[Logger] Could not open log file: %s\n",
                             m_impl->filePath.c_str());
                m_impl->filePath.clear();
            }
        }

        m_impl->initialized.store(true);
        return ok;
    }

    void Logger::Shutdown()
    {
        if (m_impl->fatalOccurred.load()) return;

        std::lock_guard lock(m_impl->mutex);
        if (m_impl->file.is_open()) m_impl->file.close();
        m_impl->filePath.clear();
        m_impl->initialized.store(false);
    }

    bool Logger::IsInitialized() const noexcept { return m_impl->initialized.load(); }

    bool Logger::IsEnabled(LogLevel level) const noexcept
    {
        return IsInitialized() && !m_impl->fatalOccurred.load() &&
               static_cast<int>(level) >= m_impl->minLevel.load();
    }

    void Logger::SetMinimumLevel(LogLevel level) noexcept
    {
        m_impl->minLevel.store(static_cast<int>(level));
    }

    LogLevel Logger::GetMinimumLevel() const noexcept
    {
        return static_cast<LogLevel>(m_impl->minLevel.load());
    }

    void Logger::Log(LogLevel level, std::string_view system, std::string_view message)
    {
        if (level == LogLevel::Fatal) HandleFatal(system, message);
        if (!IsEnabled(level)) return;

        const std::string entry = detail::BuildEntry(level, system, message);

        std::lock_guard lock(m_impl->mutex);
        if (m_impl->initialized.load())
            m_impl->Write_Unlocked(level, entry);        // may race Shutdown
    }

    void Logger::LogF(LogLevel level, std::string_view system, const char* fmt, ...)
    {
        if (level != LogLevel::Fatal && !IsEnabled(level))
            return;        // skip the formatting cost

        va_list args;
        va_start(args, fmt);
        const std::string message = detail::FormatV(fmt, args);
        va_end(args);
        Log(level, system, message);
    }

    void Logger::Fatal(std::string_view system, const char* fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        const std::string message = detail::FormatV(fmt, args);
        va_end(args);
        HandleFatal(system, message);
    }

    void Logger::HandleFatal(std::string_view system, std::string_view message)
    {
        bool expected = false;
        if (!m_impl->fatalOccurred.compare_exchange_strong(expected, true)) {
            // Another thread is already ending the program: park this one so it
            // cannot carry on past an unrecoverable error.
            for (;;) std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        const std::string entry = detail::BuildEntry(LogLevel::Fatal, system, message);
        {
            std::lock_guard lock(m_impl->mutex);
            if (m_impl->file.is_open()) {
                m_impl->file << "\n========================================\n"
                             << "FATAL ERROR - PROGRAM WILL NOW TERMINATE\n"
                             << "========================================\n";
            }
            try {
                m_impl->Write_Unlocked(LogLevel::Fatal, entry);
            } catch (...) {
                // A throwing callback must not stop us from exiting.
            }
            if (m_impl->file.is_open()) m_impl->file.close();
        }

        std::fflush(nullptr);
        // _Exit skips static destructors so nothing is torn down under other threads.
        std::_Exit(EXIT_FAILURE);
    }

    void Logger::SetEntryOutput(OutputCallback func)
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->output = std::move(func);
    }

    void Logger::SetConsoleOutput(bool enabled) noexcept { m_impl->consoleOutput.store(enabled); }

    void Logger::SetColorOutput(bool enabled) noexcept { m_impl->colorOutput.store(enabled); }

    std::string Logger::GetLogFilePath() const
    {
        std::lock_guard lock(m_impl->mutex);
        return m_impl->filePath;
    }

}        // namespace jerlogger

#endif        // JERLOGGER_DETAIL_LOGGER_IMPL_H
