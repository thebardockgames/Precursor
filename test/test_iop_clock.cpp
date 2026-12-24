// The sound code of Jak 3 waits for this clock to advance, also after it wraps around. (AI-assisted)
#include "game/system/IOP_Kernel.h"
#include "gtest/gtest.h"

TEST(IopClock, KeepsRunningAfterItWrapsAround) {
  constexpr u64 kSecond = 1000000;
  EXPECT_EQ(iop_clock_low(0), 0u);
  EXPECT_EQ(iop_clock_low(kSecond), 36864000u);
  // The longest wait of BlockUntilVoiceSafe is 0xf00 ticks, 104.2 microseconds.
  for (volatile u64 seconds : {1, 116, 117, 120, 233, 600, 3600, 86400, 864000}) {
    const u64 now = seconds * kSecond;
    EXPECT_GE(iop_clock_low(now + 105) - iop_clock_low(now), 0xf00u) << seconds;
  }
  // wraps, instead of stopping at the largest value
  EXPECT_LT(iop_clock_low(117 * kSecond), iop_clock_low(116 * kSecond));
}
