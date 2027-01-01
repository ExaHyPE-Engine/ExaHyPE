// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/accelerator/accelerator.h"
#include "tarch/testing/UnitTest.h"

namespace {
  constexpr int NumberOfElements = 1024;
} // namespace

UNIT_TEST("An OpenMP target reduction sums every element of a device array") {
  GIVEN("A device array of 1024 ones on the current device") {
    const std::vector<int> host(NumberOfElements, 1);
    const int              device = tarch::accelerator::getCurrentDevice();

    // Allocates with the device location, so the target region can take the memory of the OpenMP runtime as a device
    // pointer.
    int* const deviceInput = tarch::allocateMemory<int>(NumberOfElements, tarch::MemoryLocation::Device, device);
    tarch::copyTo(deviceInput, host.data(), NumberOfElements, tarch::MemoryLocation::Device, device);

    WHEN("A target region sums the array in a reduction") {
      int deviceSum = 0;
#pragma omp target teams distribute parallel for reduction(+ : deviceSum) device(device) is_device_ptr(deviceInput)
      for (int index = 0; index < NumberOfElements; ++index) {
        deviceSum += deviceInput[index];
      }

      THEN("The sum is 1024") { VALIDATE_EQUALS(deviceSum, NumberOfElements); }
    }
    tarch::freeMemory(deviceInput, tarch::MemoryLocation::Device, device);
  }
}
