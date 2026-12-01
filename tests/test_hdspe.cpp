/*! \file tests/test_hdspe.cpp
 *! \brief Unit tests for hdspeconf code that does not need an RME card.
 *
 * Build and run with "make test". Covers the sample rate / pitch helpers
 * and card enumeration on a system without HDSPe card. */

#include <cmath>
#include <iostream>
#include <string>

#include "HDSPeCard.h"

static int failures = 0;

static void check(bool ok, const std::string& what)
{
  std::cout << (ok ? "ok   " : "FAIL ") << what << "\n";
  if (!ok)
    failures++;
}

static bool near(double a, double b, double eps = 1e-9)
{
  return std::fabs(a - b) <= eps;
}

int main()
{
  // freqRate(): frequency class -> rate, 0 for invalid classes.
  check(HDSPeCard::freqRate(0) == 0, "freqRate(0) == 0 (no lock)");
  check(HDSPeCard::freqRate(3) == 48000, "freqRate(3) == 48000");
  check(HDSPeCard::freqRate(9) == 192000, "freqRate(9) == 192000");
  check(HDSPeCard::freqRate(10) == 0, "freqRate(10) == 0 (out of range)");

  // Standard rates.
  check(HDSPeCard::nearestStandardSampleRate(96010) == 96000, "nearest(96010) == 96000");
  check(HDSPeCard::nearestStandardSampleRate(44000) == 44100, "nearest(44000) == 44100");
  check(HDSPeCard::nearestStandardSampleRate(176000) == 176400, "nearest(176000) == 176400");
  check(HDSPeCard::isStandardSampleRate(44100.5), "44100.5 Hz is standard (< 100 PPM)");
  check(!HDSPeCard::isStandardSampleRate(44200.0), "44200 Hz is not standard");
  check(near(HDSPeCard::singleSpeedRate(192000.), 48000.), "singleSpeedRate(192000) == 48000");

  // Pitch: no inf/NaN without reference (used to reach the pitch slider).
  double p = HDSPeCard::getPitch(48000., 0.);
  check(std::isfinite(p) && p == 0.0, "getPitch(48000, 0) == 0 (no reference)");
  check(near(HDSPeCard::getPitch(48048., 48000.), 0.001), "getPitch(48048, 48000) == 0.001");
  check(near(HDSPeCard::getPitch(0., 48000.), -1.0), "getPitch(0, 48000) == -1");
  check(near(HDSPeCard::getPitch(96096., 48000.), 0.001), "getPitch() compares single speed rates");

  // Deviation: 0 means "unknown", never a deviation.
  check(!HDSPeCard::sampleRateDeviates(0., 48000.), "rate 0 does not deviate");
  check(!HDSPeCard::sampleRateDeviates(48000., 0.), "ref 0 does not deviate");
  check(HDSPeCard::sampleRateDeviates(48010., 48000.), "48010 vs 48000 deviates (> 100 PPM)");
  check(!HDSPeCard::sampleRateDeviates(48004., 48000.), "48004 vs 48000 does not deviate");

  // Enumeration on a machine without HDSPe card (CI, container): no crash,
  // no card, and getCard() bounds (getCard(size()) used to index past the end).
  {
    HDSPeCardEnumerator e;
    int n = e.getCount();
    std::cout << "info HDSPe cards found: " << n << "\n";
    check(e.getCard(n) == nullptr, "getCard(getCount()) == nullptr");
    check(e.getCard(-1) == nullptr, "getCard(-1) == nullptr");
  }

  std::cout << (failures ? "FAILED: " : "PASSED: ") << failures << " failure(s)\n";
  return failures ? 1 : 0;
}
