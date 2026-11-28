#ifndef JERLOGGER_DETAIL_LOGGER_PERFORMANCE_IMPL_H
#define JERLOGGER_DETAIL_LOGGER_PERFORMANCE_IMPL_H

#include "jerlogger/logger_performance.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace jerlogger
{

    struct PerfLogger::Impl {
        using Clock = std::chrono::steady_clock;

        struct Sample {
            std::string label;
            double      durationMs;
        };

        mutable std::mutex mutex;        // guards everything that is not atomic

        std::atomic<bool>          initialized{false};
        std::atomic<std::uint64_t> frameIndex{0};

        bool              writeReportOnShutdown = true;
        std::string       reportPath;
        Clock::time_point frameStart{};
        bool              frameActive = false;

        std::vector<Sample>                        frameSamples;        // this frame only
        std::unordered_map<std::string, PerfStats> stats;               // lifetime totals

        void Reset_Unlocked()
        {
            frameSamples.clear();
            stats.clear();
            frameIndex  = 0;
            frameActive = false;
        }

        void Record_Unlocked(std::string_view label, double durationMs)
        {
            frameSamples.push_back({std::string(label), durationMs});

            PerfStats& s = stats[std::string(label)];
            s.minMs      = s.count == 0 ? durationMs : std::min(s.minMs, durationMs);
            s.maxMs      = s.count == 0 ? durationMs : std::max(s.maxMs, durationMs);
            s.totalMs += durationMs;
            ++s.count;
        }

        // The report as text lines, slowest average first. Used for both the log and the file.
        std::vector<std::string> BuildReport() const
        {
            std::lock_guard lock(mutex);

            std::vector<std::pair<std::string, PerfStats>> sorted(stats.begin(), stats.end());
            std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
                return a.second.AverageMs() > b.second.AverageMs();
            });

            std::vector<std::string> lines;
            lines.push_back("=== Performance Report (" + std::to_string(frameIndex.load()) +
                            " frames) ===");

            std::ostringstream header;
            header << std::left << std::setw(24) << "Label" << std::right << std::setw(10)
                   << "Count" << std::setw(12) << "Avg(ms)" << std::setw(12) << "Min(ms)"
                   << std::setw(12) << "Max(ms)";
            lines.push_back(header.str());

            for (const auto& [label, s] : sorted) {
                std::ostringstream row;
                row << std::fixed << std::setprecision(3) << std::left << std::setw(24) << label
                    << std::right << std::setw(10) << s.count << std::setw(12) << s.AverageMs()
                    << std::setw(12) << s.minMs << std::setw(12) << s.maxMs;
                lines.push_back(row.str());
            }
            return lines;
        }
    };

    PerfLogger& PerfLogger::Get() noexcept
    {
        // Intentionally leaked, like Logger, so timers in static objects stay safe.
        static PerfLogger* instance = new PerfLogger();
        return *instance;
    }

    PerfLogger::PerfLogger()
        : m_impl(new Impl())
    {
    }

    void PerfLogger::Init(bool writeReportOnShutdown, std::string_view reportPath)
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->writeReportOnShutdown = writeReportOnShutdown;
        m_impl->reportPath            = std::string(reportPath);
        m_impl->Reset_Unlocked();
        m_impl->initialized = true;
    }

    void PerfLogger::Reset()
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->Reset_Unlocked();
    }

    void PerfLogger::Shutdown()
    {
        if (!IsInitialized()) return;

        bool        writeReport = false;
        std::string reportPath;
        {
            std::lock_guard lock(m_impl->mutex);
            writeReport = m_impl->writeReportOnShutdown;
            reportPath  = m_impl->reportPath;
        }

        if (writeReport) {
            const std::vector<std::string> lines = m_impl->BuildReport();
            for (const auto& line : lines) Logger::Get().Log(LogLevel::Info, "PerfLogger", line);

            if (!reportPath.empty()) {
                std::ofstream file(reportPath, std::ios::out | std::ios::trunc);
                for (const auto& line : lines) file << line << '\n';
                if (!file) {
                    Logger::Get().LogF(LogLevel::Warning, "PerfLogger",
                                       "Could not write report to %s", reportPath.c_str());
                }
            }
        }

        std::lock_guard lock(m_impl->mutex);
        m_impl->Reset_Unlocked();
        m_impl->initialized = false;
    }

    void PerfLogger::BeginFrame()
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->frameSamples.clear();
        m_impl->frameActive = true;
        m_impl->frameStart  = Impl::Clock::now();
    }

    void PerfLogger::EndFrame(double slowFrameThresholdMs)
    {
        const auto frameEnd = Impl::Clock::now();

        std::string slowFrameMessage;
        {
            std::lock_guard lock(m_impl->mutex);
            if (!IsInitialized() || !m_impl->frameActive) return;

            const double frameMs =
                std::chrono::duration<double, std::milli>(frameEnd - m_impl->frameStart).count();

            if (frameMs > slowFrameThresholdMs) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2) << "SLOW FRAME #"
                    << m_impl->frameIndex.load() << " - " << frameMs << "ms (>"
                    << slowFrameThresholdMs << "ms). Breakdown:";
                for (const auto& s : m_impl->frameSamples) {
                    oss << " [" << s.label << ": " << s.durationMs << "ms]";
                }
                slowFrameMessage = oss.str();
            }

            m_impl->Record_Unlocked("Frame", frameMs);
            m_impl->frameActive = false;
            ++m_impl->frameIndex;
        }

        // Logged outside our lock so a Logger callback can never deadlock with us.
        if (!slowFrameMessage.empty()) {
            Logger::Get().Log(LogLevel::Warning, "PerfLogger", slowFrameMessage);
        }
    }

    void PerfLogger::RecordSample(std::string_view label, double durationMs)
    {
        if (!IsInitialized()) return;
        std::lock_guard lock(m_impl->mutex);
        m_impl->Record_Unlocked(label, durationMs);
    }

    PerfStats PerfLogger::GetStats(std::string_view label) const
    {
        std::lock_guard lock(m_impl->mutex);
        const auto      it = m_impl->stats.find(std::string(label));
        return it != m_impl->stats.end() ? it->second : PerfStats{};
    }

    void PerfLogger::PrintReport() const
    {
        for (const auto& line : m_impl->BuildReport()) {
            Logger::Get().Log(LogLevel::Info, "PerfLogger", line);
        }
    }

    std::uint64_t PerfLogger::CurrentFrame() const noexcept { return m_impl->frameIndex.load(); }

    bool PerfLogger::IsInitialized() const noexcept { return m_impl->initialized.load(); }

}        // namespace jerlogger

#endif        // JERLOGGER_DETAIL_LOGGER_PERFORMANCE_IMPL_H
