/*! \brief Build configuration for JerLogger: symbol export, compiler helpers
 *         and the C++17 requirement check.
 *
 *  You normally never include this file directly; <jerlogger/jerlogger.h> does.
 *
 *  Macros you may define before including JerLogger:
 *    JERLOGGER_SHARED            Set automatically by CMake when linking the DLL.
 *    JERLOGGER_IMPLEMENTATION    Header-only mode: define in exactly ONE .cpp.
 *    JERLOGGER_ACTIVE_LEVEL      Compile out LOG_* macros below this level (0-4).
 *    JERLOGGER_ENABLE_PERF       0 compiles PERF_* macros out (default 1).
 */

#pragma once

#if defined(_MSVC_LANG)
#    define JERLOGGER_CPLUSPLUS _MSVC_LANG
#else
#    define JERLOGGER_CPLUSPLUS __cplusplus
#endif

#if JERLOGGER_CPLUSPLUS < 201703L
#    error "JerLogger requires C++17 or newer"
#endif

// -----------------------------------------------------------------------------
// Symbol visibility (static / shared / header-only)
// -----------------------------------------------------------------------------
#if defined(JERLOGGER_SHARED)
#    if defined(_WIN32) || defined(__CYGWIN__)
#        if defined(JERLOGGER_BUILDING)
#            define JERLOGGER_API __declspec(dllexport)
#        else
#            define JERLOGGER_API __declspec(dllimport)
#        endif
#    elif defined(__GNUC__) || defined(__clang__)
#        define JERLOGGER_API __attribute__((visibility("default")))
#    else
#        define JERLOGGER_API
#    endif
#else
#    define JERLOGGER_API
#endif

#if defined(JERLOGGER_IMPLEMENTATION) && defined(JERLOGGER_SHARED) && !defined(JERLOGGER_BUILDING)
#    error "JERLOGGER_IMPLEMENTATION must not be defined when linking against the JerLogger DLL"
#endif

// -----------------------------------------------------------------------------
// printf-style format checking (catches e.g. "%d" given a 64-bit integer)
// Indices are 1-based and count the implicit `this` of member functions.
// -----------------------------------------------------------------------------
#if defined(__MINGW32__) && !defined(__clang__)
#    define JERLOGGER_PRINTF_FMT(fmtIndex, argIndex)                                               \
        __attribute__((format(gnu_printf, fmtIndex, argIndex)))
#elif defined(__GNUC__) || defined(__clang__)
#    define JERLOGGER_PRINTF_FMT(fmtIndex, argIndex)                                               \
        __attribute__((format(printf, fmtIndex, argIndex)))
#else
#    define JERLOGGER_PRINTF_FMT(fmtIndex, argIndex)
#endif

// -----------------------------------------------------------------------------
// Misc helpers
// -----------------------------------------------------------------------------
#define JERLOGGER_CONCAT_INNER(a, b) a##b
#define JERLOGGER_CONCAT(a, b) JERLOGGER_CONCAT_INNER(a, b)

#ifndef JERLOGGER_ENABLE_PERF
#    define JERLOGGER_ENABLE_PERF 1
#endif
