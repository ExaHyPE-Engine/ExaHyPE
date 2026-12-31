// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "CompilerSpecificSettings.h"

#if defined(__APPLE__)
#include <Availability.h>
#endif

// clang-format off
// Reads the language level from _MSVC_LANG, because the Microsoft compiler keeps __cplusplus at 199711L without
// /Zc:__cplusplus.
#if defined(_MSVC_LANG)
#define PEANO_CPLUSPLUS _MSVC_LANG
#else
#define PEANO_CPLUSPLUS __cplusplus
#endif
#if PEANO_CPLUSPLUS < 202002L
#error "Expected C++20 or newer"
#endif
#undef PEANO_CPLUSPLUS

#if not defined(__cpp_lib_filesystem) or __cpp_lib_filesystem < 201703L
#error "Expected a standard library that provides the filesystem library: libstdc++ 12 or newer, or libc++ 9 or newer"
#endif
#if not defined(__cpp_lib_source_location) or __cpp_lib_source_location < 201907L
#error "Expected a standard library that provides source locations: libstdc++ 11 or newer, or libc++ 16 or newer"
#endif
#if not defined(__cpp_lib_ranges) or __cpp_lib_ranges < 201911L
#error "Expected a standard library that provides the C++20 ranges library"
#endif

#if defined(_GLIBCXX_RELEASE) and _GLIBCXX_RELEASE < 12
#error "Expected libstdc++ 12 or newer. Load GCC 12 or newer before you build with Clang or Intel"
#endif

// Rejects a macOS deployment target below 10.15, because the <filesystem> headers exist there without their symbols.
#if defined(__APPLE__) and defined(__MAC_OS_X_VERSION_MIN_REQUIRED) and __MAC_OS_X_VERSION_MIN_REQUIRED < 101500
#error "Expected a macOS deployment target of 10.15 or newer. Set CMAKE_OSX_DEPLOYMENT_TARGET to at least 10.15"
#endif
// clang-format on

static_assert(sizeof(void*) == 8, "Expected a 64-bit platform");
static_assert(std::numeric_limits<float>::is_iec559, "Expected IEEE 754 single-precision numbers");
static_assert(std::numeric_limits<double>::is_iec559, "Expected IEEE 754 double-precision numbers");
static_assert(CHAR_BIT == 8, "Expected 8-bit bytes");
static_assert(sizeof(char) == 1, "Expected 1-byte characters");
static_assert(sizeof(short) == 2, "Expected 2-byte short integers");
static_assert(sizeof(int) == 4, "Expected 4-byte integers");
static_assert(sizeof(long long) == 8, "Expected 8-byte long long integers");
static_assert('A' == 65, "Expected the ASCII character set");
