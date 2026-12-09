// This file is part of the Peano project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "tarch/Simd.h"

#include "tarch/testing/UnitTest.h"

#include <cstdint>

// The rules only depend on the vector width and on the size of the element type, so the tests pass
// the vector width explicitly and cover 16, 32 and 64 bytes on every machine. std::int16_t stands in
// for half precision, which not every compiler offers.

UNIT_TEST("A vector holds its width in bytes divided by the size of the element type") {
  GIVEN("Vectors of 16, 32 and 64 bytes") {
    THEN("They hold 2, 4 and 8 doubles") {
      VALIDATE_EQUALS((tarch::simd::lanesOf<16, double>()), 2);
      VALIDATE_EQUALS((tarch::simd::lanesOf<32, double>()), 4);
      VALIDATE_EQUALS((tarch::simd::lanesOf<64, double>()), 8);
    }

    THEN("They hold 4, 8 and 16 floats") {
      VALIDATE_EQUALS((tarch::simd::lanesOf<16, float>()), 4);
      VALIDATE_EQUALS((tarch::simd::lanesOf<32, float>()), 8);
      VALIDATE_EQUALS((tarch::simd::lanesOf<64, float>()), 16);
    }

    THEN("They hold 8, 16 and 32 two-byte values") {
      VALIDATE_EQUALS((tarch::simd::lanesOf<16, std::int16_t>()), 8);
      VALIDATE_EQUALS((tarch::simd::lanesOf<32, std::int16_t>()), 16);
      VALIDATE_EQUALS((tarch::simd::lanesOf<64, std::int16_t>()), 32);
    }
  }
}

UNIT_TEST("Padding rounds up to whole vectors") {
  GIVEN("A 64-byte vector of eight doubles") {
    THEN("Every count rounds up to a multiple of eight, also below one vector") {
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, double>(1)), 8);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, double>(5)), 8);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, double>(8)), 8);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, double>(9)), 16);
    }

    THEN("Zero stays zero") { VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, double>(0)), 0); }
  }

  GIVEN("A 16-byte vector of two doubles") {
    THEN("Counts round up to a multiple of two") {
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, double>(1)), 2);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, double>(5)), 6);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, double>(9)), 10);
    }
  }

  GIVEN("Vectors of floats and of two-byte values") {
    THEN("The same rule applies with their own number of lanes") {
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, float>(5)), 8);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, float>(5)), 16);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<64, float>(17)), 32);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, std::int16_t>(3)), 8);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<16, std::int16_t>(9)), 16);
    }
  }

  GIVEN("A vector of one value, the padding of a build with a GPU backend") {
    THEN("No count is padded") {
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<8, double>(5)), 5);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<4, float>(9)), 9);
      VALIDATE_EQUALS((tarch::simd::paddedCountOf<2, std::int16_t>(3)), 3);
    }
  }

  GIVEN("The padding of the target") {
    THEN("It uses the SIMD vectors without a GPU backend and pads nothing with one") {
#if defined(PEANO_WITH_GPU_BACKEND)
      VALIDATE_EQUALS(tarch::getPaddedCountOf<double>(5), 5);
      VALIDATE((tarch::isPaddedForSimd<double>(5)));
#else
      VALIDATE_EQUALS(tarch::getPaddedCountOf<double>(5), (tarch::simd::paddedCountOf<PEANO_VECTOR_BYTES, double>(5)));
#endif
    }
  }
}

namespace {
  // Every padded count is at least the count and fills whole vectors, so a padded loop never has a
  // remainder.
  template <int VectorBytes, typename T>
  bool everyPaddedCountFitsTheLanes() {
    constexpr int Lanes = tarch::simd::lanesOf<VectorBytes, T>();
    for (int count = 1; count <= 4 * Lanes; count++) {
      const int padded = tarch::simd::paddedCountOf<VectorBytes, T>(count);
      if (padded < count or not tarch::simd::fitsTheLanes<VectorBytes, T>(padded)) {
        return false;
      }
    }
    return true;
  }
} // namespace

UNIT_TEST("A padded count fills whole vectors") {
  GIVEN("A 64-byte vector of eight doubles") {
    THEN("Multiples of eight fit, other counts do not") {
      VALIDATE((tarch::simd::fitsTheLanes<64, double>(8)));
      VALIDATE((tarch::simd::fitsTheLanes<64, double>(16)));
      VALIDATE(not(tarch::simd::fitsTheLanes<64, double>(4)));
      VALIDATE(not(tarch::simd::fitsTheLanes<64, double>(12)));
      VALIDATE(not(tarch::simd::fitsTheLanes<64, double>(0)));
    }
  }

  GIVEN("Every count up to four vectors, for every vector width and element type") {
    THEN("Its padded count fits the lanes") {
      VALIDATE((everyPaddedCountFitsTheLanes<16, double>()));
      VALIDATE((everyPaddedCountFitsTheLanes<32, double>()));
      VALIDATE((everyPaddedCountFitsTheLanes<64, double>()));
      VALIDATE((everyPaddedCountFitsTheLanes<16, float>()));
      VALIDATE((everyPaddedCountFitsTheLanes<64, float>()));
      VALIDATE((everyPaddedCountFitsTheLanes<16, std::int16_t>()));
      VALIDATE((everyPaddedCountFitsTheLanes<64, std::int16_t>()));
    }
  }
}

UNIT_TEST("The simdlen of a loop is the largest power of two up to the lanes and the trip count") {
  GIVEN("A 64-byte vector of eight doubles") {
    THEN("Loops of at least eight iterations use all eight lanes") {
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 16>()), 8);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 9>()), 8);
    }

    THEN("Shorter loops use the largest power of two not above their trip count") {
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 5>()), 4);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 4>()), 4);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 3>()), 2);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 1>()), 1);
    }

    THEN("An empty loop still gets a valid simdlen of one") {
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, double, 0>()), 1);
    }
  }

  GIVEN("Vectors of two doubles, eight floats and eight two-byte values") {
    THEN("Long loops use all of their lanes") {
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<16, double, 5>()), 2);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<64, float, 9>()), 8);
      VALIDATE_EQUALS((tarch::simd::simdLengthOf<16, std::int16_t, 40>()), 8);
    }
  }
}

UNIT_TEST("Short loops unroll completely, longer loops by their vector iterations with 16-byte vectors only") {
  GIVEN("A 64-byte vector of eight doubles") {
    THEN("Loops shorter than eight iterations unroll by their trip count") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 5>()), 5);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 4>()), 4);
    }

    THEN("Loops of one or zero iterations unroll by two, the smallest count the pragma accepts") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 1>()), 2);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 0>()), 2);
    }

    THEN("Loops of eight or more iterations do not unroll") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 8>()), 1);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, double, 16>()), 1);
    }
  }

  GIVEN("A 32-byte vector of four doubles") {
    THEN("Loops of four or more iterations do not unroll") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<32, double, 3>()), 3);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<32, double, 4>()), 1);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<32, double, 9>()), 1);
    }
  }

  GIVEN("A 16-byte vector of two doubles") {
    THEN("A loop of two iterations unrolls completely, longer loops by their number of vectors") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, double, 2>()), 2);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, double, 4>()), 2);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, double, 5>()), 3);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, double, 10>()), 5);
    }
  }

  GIVEN("A 16-byte vector of four floats") {
    THEN("Shorter loops unroll completely, longer loops by their number of vectors") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, float, 3>()), 3);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, float, 4>()), 1);
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<16, float, 9>()), 3);
    }
  }

  GIVEN("A 64-byte vector of sixteen floats") {
    THEN("A loop of nine iterations unrolls by nine") {
      VALIDATE_EQUALS((tarch::simd::unrollCountIfShortOf<64, float, 9>()), 9);
    }
  }
}

namespace {
  // Applies both macros, with and without further clauses, to one loop each: out = (out + in) * in,
  // and returns the sum of out.
  template <typename T, int TripCount>
  T runAnnotatedLoops(T* NOALIAS const out, const T* NOALIAS const in) {
    SIMD_FOR(T, TripCount)
    for (int i = 0; i < TripCount; i++) {
      out[i] += in[i];
    }

    SIMD_FOR_UNROLL_IF_SHORT(T, TripCount)
    for (int i = 0; i < TripCount; i++) {
      out[i] *= in[i];
    }

    T sum = static_cast<T>(0);
    SIMD_FOR_UNROLL_IF_SHORT(T, TripCount, reduction(+ : sum))
    for (int i = 0; i < TripCount; i++) {
      sum += out[i];
    }
    return sum;
  }

  // Starts from out = 1 and in = 2, so every entry ends as (1 + 2) * 2 = 6.
  template <typename T, int TripCount>
  bool annotatedLoopsComputeSixPerEntry() {
    T out[TripCount];
    T in[TripCount];
    for (int i = 0; i < TripCount; i++) {
      out[i] = static_cast<T>(1);
      in[i]  = static_cast<T>(2);
    }
    const T sum = runAnnotatedLoops<T, TripCount>(out, in);
    for (int i = 0; i < TripCount; i++) {
      if (out[i] != static_cast<T>(6)) {
        return false;
      }
    }
    return sum == static_cast<T>(6 * TripCount);
  }
} // namespace

UNIT_TEST("SIMD_FOR and SIMD_FOR_UNROLL_IF_SHORT compile and keep the result of the loop") {
  GIVEN("Loops shorter and longer than one vector, in double and float precision") {
    THEN("Every loop computes the same result as without the annotations") {
      VALIDATE((annotatedLoopsComputeSixPerEntry<double, 1>()));
      VALIDATE((annotatedLoopsComputeSixPerEntry<double, 5>()));
      VALIDATE((annotatedLoopsComputeSixPerEntry<double, 16>()));
      VALIDATE((annotatedLoopsComputeSixPerEntry<float, 3>()));
      VALIDATE((annotatedLoopsComputeSixPerEntry<float, 40>()));
    }
  }
}
