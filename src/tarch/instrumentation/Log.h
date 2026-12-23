// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#pragma once

#include "tarch/CompilerSpecificSettings.h"

/**
 * @namespace tarch::instrumentation
 *
 * Contains the log messages and their sinks, the time measurements and the Score-P regions.
 */
namespace tarch::instrumentation {
  class Log;
} // namespace tarch::instrumentation

#define TARCH_LOGGING_FUNCTION_NAME std::string_view(__func__)

#if defined(__GNUC__) or defined(__clang__) or defined(__NVCOMPILER) or defined(__PGI) or defined(__CUDACC__) \
  or defined(__NVCC__)
#define TARCH_LOGGING_FUNCTION_SIGNATURE std::string_view(__PRETTY_FUNCTION__)
#elif defined(_MSC_VER)
#define TARCH_LOGGING_FUNCTION_SIGNATURE std::string_view(__FUNCSIG__)
#else
#define TARCH_LOGGING_FUNCTION_SIGNATURE TARCH_LOGGING_FUNCTION_NAME
#endif

#define TARCH_INSTRUMENTATION_SCOPE_NAME \
  tarch::instrumentation::Log::makeScopeName(TARCH_LOGGING_FUNCTION_SIGNATURE, TARCH_LOGGING_FUNCTION_NAME, __FILE__)

/**
 * Writes the messages of the logging macros to the terminal and to the log file.
 */
class tarch::instrumentation::Log final {
public:
  Log()                      = delete;
  Log(const Log&)            = delete;
  Log& operator=(const Log&) = delete;

  static std::string makeScopeName(
    std::string_view functionSignature,
    std::string_view functionName,
    std::string_view fileName
  );

  template <typename MessageFactory>
  static void debugIfEnabled(
    std::string_view functionSignature,
    std::string_view functionName,
    std::string_view fileName,
    MessageFactory   messageFactory
  ) {
    if (debugMessagesAreConfigured()) {
      const std::string scopeName = makeScopeName(functionSignature, functionName, fileName);
      if (debugMessagesAreEnabled(scopeName)) {
        debugWithScopeName(scopeName, messageFactory());
      }
    }
  }

  static void debugWithScopeName(std::string_view scopeName, std::string_view message);
  static void infoWithScopeName(std::string_view scopeName, std::string_view message);
  static bool isInfoOutputEnabled();
  static bool isWarningOutputEnabled();
  static void warningWithScopeName(std::string_view scopeName, std::string_view message);
  static void errorWithScopeName(std::string_view scopeName, std::string_view message);

  static void setLogTimeStamp(bool value = true);
  static void setLogTimeStampHumanReadable(bool value = true);
  static void setLogMachineName(bool value = true);
  static void setLogThreadName(bool value = true);
  static void setLogMessageType(bool value = true);
  static void setLogScopeName(bool value = true);
  static void setInfoOutputEnabled(bool value = true);
  static void setWarningOutputEnabled(bool value = true);

  static void setOutputFile(const std::string& outputLogFileName);
  static void close();
  static void flushBeforeAssertion();

private:
  enum class ConsoleStream { None, Cout, Cerr };

  static constexpr std::string::size_type NumberOfStandardColumnSpaces{12};
  static constexpr std::string::size_type NumberOfScopeColumnSpaces{55};

  struct Configuration {
    std::string              logColumnSeparator{" "};
    bool                     logTimeStamp{true};
    bool                     logTimeStampHumanReadable{true};
    bool                     logMachineName{true};
    bool                     logThreadName{true};
    bool                     logMessageType{true};
    bool                     logScopeName{true};
    bool                     infoOutputEnabled{true};
    bool                     warningOutputEnabled{true};
    std::string              outputFileName{};
    bool                     debugFilterConfigured{false};
    bool                     debugEnabledByDefault{false};
    std::vector<std::string> debugScopePrefixes{};
  };

  struct Context {
    std::int64_t timestampNanoseconds{0};
    int          rank{-1};
    int          threadId{-1};
  };

  static std::int64_t getTimeStamp();
  static Context createContext();

  static bool isWhitespace(char value) noexcept;
  static std::string_view trimView(std::string_view value) noexcept;
  static std::string trim(std::string_view value);
  static std::string_view getFileNameStem(std::string_view fileName) noexcept;
  static std::string extractQualifiedFunctionName(std::string_view functionSignature);

  static void appendColumn(
    std::string&           result,
    const std::string&     separator,
    std::string::size_type width,
    std::string_view       value
  );

  static void appendMessageColumn(
    std::string&           result,
    const std::string&     separator,
    std::string::size_type width,
    std::string::size_type indent,
    std::string_view       message
  );

  static std::string getTimeStampHumanReadable(std::int64_t timestampNanoseconds);

  static std::string constructMessageString(
    std::string_view     messageType,
    std::int64_t         timestampNanoseconds,
    int                  rank,
    int                  threadId,
    std::string_view     scopeName,
    std::string_view     message,
    const Configuration& configuration
  );

  static void configureDebugFilter();
  static bool debugMessagesAreConfigured();
  static bool debugMessagesAreEnabled(std::string_view scopeName);

  static const Configuration& getConfiguration();
  static void updateConfiguration(const std::function<void(Configuration&)>& update);

  static void writeFormattedLine(
    std::string_view     line,
    ConsoleStream        consoleStream,
    bool                 flushConsole,
    std::string_view     messageType,
    const Configuration& configuration
  );

  static void writeMessage(
    std::string_view messageType,
    std::int64_t     timestampNanoseconds,
    int              rank,
    int              threadId,
    std::string_view scopeName,
    std::string_view message,
    ConsoleStream    consoleStream,
    bool             flushConsole
  );

  static std::chrono::steady_clock::time_point                    _startupTime;
  static const Configuration* const                               _defaultConfiguration;
  static std::vector<std::unique_ptr<const Configuration>>* const _configurationSnapshots;
  static std::atomic<const Configuration*>                        _configuration;
  static std::once_flag                                           _debugFilterEnvironmentOnce;
};
