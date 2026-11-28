/*! \brief JerLogger - the single header to include.
 *
 *      #include <jerlogger/jerlogger.h>
 *
 *  gives you Logger, PerfLogger, ScopedPerfTimer and all LOG_* / PERF_*
 *  macros.
 *
 *  Two ways to use it:
 *   1. Link the compiled library (CMake target JerLogger::JerLogger, static or DLL)
 *      and just include this header.
 *   2. Header-only: in exactly ONE .cpp file of your project write
 *          #define JERLOGGER_IMPLEMENTATION
 *          #include <jerlogger/jerlogger.h>
 *      and include it normally everywhere else. No library needs to be built.
 */

#pragma once

#include "jerlogger/logger.h"
#include "jerlogger/logger_config.h"
#include "jerlogger/logger_macros.h"
#include "jerlogger/logger_performance.h"

#if defined(JERLOGGER_IMPLEMENTATION)
#    include "jerlogger/detail/logger_impl.h"
#    include "jerlogger/detail/logger_performance_impl.h"
#endif
