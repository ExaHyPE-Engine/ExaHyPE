// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "MemoryUsage.h"

#include "tarch/instrumentation/Error.h"

#if defined(COMPILER_HAS_PROC_STAT)
#include <unistd.h>
#endif
#if defined(COMPILER_HAS_SYSINFO) // Linux
#include <sys/sysinfo.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// Includes psapi.h after windows.h because it needs the declarations of that header.
#include <psapi.h>
#else // macOS
#include <mach/mach.h>
#include <sys/sysctl.h>
#endif

std::string
tarch::toString(const tarch::MemoryUsageFormat format) {
  switch (format) {
  case tarch::MemoryUsageFormat::KiB:
    return "KiB";
  case tarch::MemoryUsageFormat::MiB:
    return "MiB";
  case tarch::MemoryUsageFormat::GiB:
    return "GiB";
  }
  return "<undef>";
}

double
tarch::convertMemorySize(const unsigned long long bytes, const tarch::MemoryUsageFormat format) {
  switch (format) {
  case tarch::MemoryUsageFormat::KiB:
    return static_cast<double>(bytes) / tarch::KiB;
  case tarch::MemoryUsageFormat::MiB:
    return static_cast<double>(bytes) / tarch::MiB;
  case tarch::MemoryUsageFormat::GiB:
    return static_cast<double>(bytes) / tarch::GiB;
  }
  return 0.0;
}

#if defined(COMPILER_HAS_SYSINFO)

std::uint64_t
tarch::getTotalMemoryInBytes() {
  struct sysinfo info;
  sysinfo(&info);
  // Multiplies by the unit size, because the kernel reports memory in multiples of it.
  return static_cast<std::uint64_t>(info.totalram) * info.mem_unit;
}

namespace {
  std::optional<std::uint64_t> readMemoryInformationInKiB(const std::string_view field) {
    std::ifstream memoryInformation("/proc/meminfo");
    std::string   line;
    while (std::getline(memoryInformation, line)) {
      if (line.size() > field.size() and line.starts_with(field) and line[field.size()] == ':') {
        std::istringstream value(line.substr(field.size() + 1));
        std::uint64_t      kibibytes = 0;
        if (value >> kibibytes) {
          return kibibytes;
        }
      }
    }
    return std::nullopt;
  }
} // namespace

std::uint64_t
tarch::getAvailableMemoryInBytes() {
  if (const auto kibibytes = readMemoryInformationInKiB("MemAvailable")) {
    return *kibibytes * static_cast<std::uint64_t>(tarch::KiB);
  }
  struct sysinfo info;
  sysinfo(&info);
  // Multiplies by the unit size, because the kernel reports memory in multiples of it.
  return (static_cast<std::uint64_t>(info.freeram) + info.bufferram) * info.mem_unit;
}

#elif defined(_WIN32)

namespace {
  MEMORYSTATUSEX readMemoryStatus() {
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return status;
  }
} // namespace

std::uint64_t
tarch::getTotalMemoryInBytes() {
  return static_cast<std::uint64_t>(readMemoryStatus().ullTotalPhys);
}

std::uint64_t
tarch::getAvailableMemoryInBytes() {
  return static_cast<std::uint64_t>(readMemoryStatus().ullAvailPhys);
}

#else // macOS

std::uint64_t
tarch::getTotalMemoryInBytes() {
  int          mib[]          = {CTL_HW, HW_MEMSIZE};
  std::int64_t physicalMemory = 0;
  std::size_t  length         = sizeof(physicalMemory);
  sysctl(mib, 2, &physicalMemory, &length, nullptr, 0);
  return static_cast<std::uint64_t>(physicalMemory);
}

std::uint64_t
tarch::getAvailableMemoryInBytes() {
  const mach_port_t      host     = mach_host_self();
  vm_size_t              pageSize = 0;
  vm_statistics64_data_t stats;
  mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;

  const bool ok = host_page_size(host, &pageSize) == KERN_SUCCESS
    and host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&stats), &count) == KERN_SUCCESS;
  mach_port_deallocate(mach_task_self(), host);
  if (not ok) {
    return 0;
  }
  return (static_cast<std::uint64_t>(stats.free_count) + stats.inactive_count) * pageSize;
}

#endif // defined(COMPILER_HAS_SYSINFO)

std::uint64_t
tarch::getMemoryUsageInBytes() {
#if defined(COMPILER_HAS_PROC_STAT)
  std::ifstream statFile("/proc/self/stat");
  std::string   line;
  if (not std::getline(statFile, line)) {
    LOG_ERROR("Cannot read the file '/proc/self/stat'");
    return 0;
  }
  // Starts after the last closing bracket, because field 2 of /proc/self/stat may contain spaces, and reads field 24,
  // the resident set size in pages.
  const auto commandEnd = line.rfind(')');
  if (commandEnd == std::string::npos) {
    LOG_ERROR("Cannot parse the line '" << line << "' of the file '/proc/self/stat'");
    return 0;
  }
  std::istringstream fields(line.substr(commandEnd + 1));
  std::string        skippedField;
  for (int fieldNumber = 3; fieldNumber < 24; fieldNumber++) {
    fields >> skippedField;
  }
  std::uint64_t residentPages = 0;
  if (not(fields >> residentPages)) {
    LOG_ERROR("Cannot read the resident memory from the file '/proc/self/stat'");
    return 0;
  }
  return residentPages * static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE));
#elif defined(__APPLE__)
  mach_task_basic_info_data_t taskInfo;
  mach_msg_type_number_t      count = MACH_TASK_BASIC_INFO_COUNT;
  if (
    task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&taskInfo), &count) == KERN_SUCCESS
  ) {
    return static_cast<std::uint64_t>(taskInfo.resident_size);
  }
  return 0;
#elif defined(_WIN32)
  // Reads the working set, because it consists of the resident pages of the process.
  PROCESS_MEMORY_COUNTERS counters{};
  if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) != 0) {
    return static_cast<std::uint64_t>(counters.WorkingSetSize);
  }
  return 0;
#else
  return 0;
#endif
}
