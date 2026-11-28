/*! \brief Convenience macros for Logger and PerfLogger.
 *
 *  LOG_DEBUG / LOG_INFO / LOG_WARNING / LOG_ERROR / LOG_FATAL (system, fmt, ...)
 *
 *  Compile-time stripping: define JERLOGGER_ACTIVE_LEVEL before including JerLogger
 *  (or via -D) to remove lower levels entirely, e.g. for release builds:
 *      0 = everything (default), 1 = Info+, 2 = Warning+, 3 = Error+, 4 = Fatal only
 *  Arguments of a stripped macro are not evaluated. LOG_FATAL is never stripped.
 *
 *  PERF_SCOPE(label), PERF_BEGIN(), PERF_END() and friends are compiled out when
 *  JERLOGGER_ENABLE_PERF is defined to 0.
 *
 *  The macros only use standard __VA_ARGS__, so they work on MSVC (both
 *  preprocessors), GCC and Clang without the GNU ", ##__VA_ARGS__" extension.
 */

#pragma once

#include "jerlogger/logger_config.h"

#define JERLOGGER_LEVEL_DEBUG 0
#define JERLOGGER_LEVEL_INFO 1
#define JERLOGGER_LEVEL_WARNING 2
#define JERLOGGER_LEVEL_ERROR 3
#define JERLOGGER_LEVEL_FATAL 4

#ifndef JERLOGGER_ACTIVE_LEVEL
#    define JERLOGGER_ACTIVE_LEVEL JERLOGGER_LEVEL_DEBUG
#endif

// -----------------------------------------------------------------------------
// Logging
// -----------------------------------------------------------------------------
#if JERLOGGER_ACTIVE_LEVEL <= JERLOGGER_LEVEL_DEBUG
#    define LOG_DEBUG(system, ...)                                                                 \
        ::jerlogger::Logger::Get().LogF(::jerlogger::LogLevel::Debug, system, __VA_ARGS__)
#else
#    define LOG_DEBUG(system, ...) ((void)0)
#endif

#if JERLOGGER_ACTIVE_LEVEL <= JERLOGGER_LEVEL_INFO
#    define LOG_INFO(system, ...)                                                                  \
        ::jerlogger::Logger::Get().LogF(::jerlogger::LogLevel::Info, system, __VA_ARGS__)
#else
#    define LOG_INFO(system, ...) ((void)0)
#endif

#if JERLOGGER_ACTIVE_LEVEL <= JERLOGGER_LEVEL_WARNING
#    define LOG_WARNING(system, ...)                                                               \
        ::jerlogger::Logger::Get().LogF(::jerlogger::LogLevel::Warning, system, __VA_ARGS__)
#else
#    define LOG_WARNING(system, ...) ((void)0)
#endif

#if JERLOGGER_ACTIVE_LEVEL <= JERLOGGER_LEVEL_ERROR
#    define LOG_ERROR(system, ...)                                                                 \
        ::jerlogger::Logger::Get().LogF(::jerlogger::LogLevel::Error, system, __VA_ARGS__)
#else
#    define LOG_ERROR(system, ...) ((void)0)
#endif

#define LOG_FATAL(system, ...) ::jerlogger::Logger::Get().Fatal(system, __VA_ARGS__)

// -----------------------------------------------------------------------------
// Performance
// -----------------------------------------------------------------------------
#if JERLOGGER_ENABLE_PERF
//! Times the enclosing scope. Several PERF_SCOPEs may share a scope (on different lines).
#    define PERF_SCOPE(label)                                                                      \
        ::jerlogger::ScopedPerfTimer JERLOGGER_CONCAT(jerlogger_perf_timer_, __LINE__)(label)
#    define PERF_BEGIN() ::jerlogger::PerfLogger::Get().BeginFrame()
#    define PERF_END() ::jerlogger::PerfLogger::Get().EndFrame()
#else
#    define PERF_SCOPE(label) ((void)0)
#    define PERF_BEGIN() ((void)0)
#    define PERF_END() ((void)0)
#endif
