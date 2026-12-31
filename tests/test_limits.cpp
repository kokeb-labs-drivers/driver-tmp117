// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_limits.cpp
 * @brief Register codes, both sides of the accepted ranges, how long each wait lasts, and that
 * every word is compared in full after it is written or reloaded.
 */
#include <array>
#include <cstddef>
#include <cstdint>

#include "test_support.hpp"
#include "tmp117.hpp"

using tmp117::Averaging;
using tmp117::Config;
using tmp117::CycleTime;
using tmp117::Error;
using tmp117_test::MinimalPort;
using tmp117_test::Rig;
namespace reg = tmp117::reg;

namespace {

// The enumerators are the register codes (Table 7-7 and Table 7-6).
template <typename E>
constexpr uint32_t Code(E e) {
  return static_cast<uint32_t>(e);
}
static_assert(Code(CycleTime::Ms15p5) == 0U && Code(CycleTime::Ms125) == 1U &&
              Code(CycleTime::Ms250) == 2U && Code(CycleTime::Ms500) == 3U &&
              Code(CycleTime::S1) == 4U && Code(CycleTime::S4) == 5U && Code(CycleTime::S8) == 6U &&
              Code(CycleTime::S16) == 7U);
static_assert(Code(Averaging::X1) == 0U && Code(Averaging::X8) == 1U &&
              Code(Averaging::X32) == 2U && Code(Averaging::X64) == 3U);
// NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): not an enumerator, on purpose
static_assert(tmp117::ConversionsPerResult(static_cast<Averaging>(9)) == 64U);

static_assert(Config{}.reset_timeout_ms == 10U && Config{}.eeprom_timeout_ms == 50U);
static_assert(!tmp117::Status{}.high_alert && !tmp117::Status{}.low_alert &&
              !tmp117::Status{}.data_ready && !tmp117::Status{}.eeprom_busy);

// Half a millidegree rounds away from zero: 8 counts are 62.5 m degC.
static_assert(tmp117::CountsToMilliC(8) == 63);
static_assert(tmp117::CountsToMilliC(-8) == -63);

constexpr Error ValidateTimeouts(uint32_t reset_ms, uint32_t eeprom_ms) {
  Config c{};
  c.reset_timeout_ms = reset_ms;
  c.eeprom_timeout_ms = eeprom_ms;
  return tmp117::Validate(c);
}
static_assert(ValidateTimeouts(1U, 1U) == Error::Ok);
static_assert(ValidateTimeouts(tmp117::kMaxTimeoutMs, tmp117::kMaxTimeoutMs) == Error::Ok);
static_assert(ValidateTimeouts(0U, 1U) == Error::InvalidArgument);
static_assert(ValidateTimeouts(1U, 0U) == Error::InvalidArgument);
static_assert(ValidateTimeouts(tmp117::kMaxTimeoutMs + 1U, 1U) == Error::InvalidArgument);
static_assert(ValidateTimeouts(1U, tmp117::kMaxTimeoutMs + 1U) == Error::InvalidArgument);

/// Reads of `pointer` logged from frame `from` on.
int ReadsOf(const Rig<MinimalPort>& rig, uint8_t pointer, std::size_t from = 0U) {
  int n = 0;
  for (std::size_t i = from; i < rig.port.state.frame_count; ++i) {
    const auto& f = rig.port.state.frames[i];
    n += (f.is_read && (f.bytes[0] == pointer)) ? 1 : 0;
  }
  return n;
}

Config Limits() {
  Config c{};
  c.high_limit_mc = 100'000;
  c.low_limit_mc = -40'000;
  c.offset_mc = 1'000;
  return c;
}

} // namespace

TEST_CASE("A new driver has no latched status") {
  const Rig<MinimalPort> rig;
  const tmp117::Status s = rig.sensor.GetLatchedStatus();
  CHECK(!s.high_alert && !s.low_alert && !s.data_ready && !s.eeprom_busy);
}

TEST_CASE("Power-up needs two clear reads, and waits the whole reset timeout for them") {
  Rig<MinimalPort> ready;
  REQUIRE(ready.sensor.EnsureInitialized().ok());
  std::size_t first_write = 0U;
  while (ready.port.state.frames[first_write].is_read) {
    ++first_write;
  }
  int config_reads = 0;
  for (std::size_t i = 0U; i < first_write; ++i) {
    config_reads += ready.port.state.frames[i].bytes[0] == reg::kConfiguration ? 1 : 0;
  }
  CHECK_EQ(config_reads, 2);

  Config c{};
  c.reset_timeout_ms = 5U;
  Rig<MinimalPort> loading(c);
  loading.port.state.chip.por_load_us = 1'000'000U;
  loading.port.state.chip.PowerCycle();
  CHECK_EQ(loading.sensor.EnsureInitialized().error, Error::Timeout);
  // The load time, then one delay after each of the 5 ms / 500 us + 1 polls.
  CHECK_EQ(loading.port.delayed_us, 1500U + (11U * 500U));
}

TEST_CASE("WaitDataReady polls once per millisecond for the whole timeout") {
  Rig<MinimalPort> rig;
  REQUIRE(rig.Start());
  REQUIRE(rig.sensor.SetMode(tmp117::Mode::Shutdown).ok());
  (void)rig.sensor.ReadStatus(); // takes the Data_Ready flag of the last conversion
  const std::size_t from = rig.port.state.frame_count;
  CHECK_EQ(rig.sensor.WaitDataReady(5U).error, Error::Timeout);
  CHECK_EQ(ReadsOf(rig, reg::kConfiguration, from), 6);
}

TEST_CASE("A programming that never ends is polled for the EEPROM timeout") {
  std::array<uint64_t, 2> waited{};
  const std::array<uint32_t, 2> timeout_ms = {20U, 30U};
  for (std::size_t i = 0U; i < waited.size(); ++i) {
    Config c{};
    c.eeprom_timeout_ms = timeout_ms[i];
    Rig<MinimalPort> rig(c);
    REQUIRE(rig.Start());
    rig.port.state.chip.eeprom_stuck_busy = true;
    const uint64_t before = rig.port.delayed_us;
    CHECK_EQ(rig.sensor.ProgramUserWord(0x1234U).error, Error::Timeout);
    waited[i] = rig.port.delayed_us - before;
  }
  // Four waits run to their end, one for the word and one before each of the three lock attempts
  // (the chip ignores the lock while it is busy): each takes 10 ms more.
  CHECK_EQ(waited[1] - waited[0], 4U * 10U * 1000U);
}

TEST_CASE("Start-up compares each limit and the offset with what was written, to the last bit") {
  Rig<MinimalPort> clean(Limits());
  REQUIRE(clean.sensor.EnsureInitialized().ok());
  for (const uint8_t pointer : {reg::kHighLimit, reg::kLowLimit, reg::kTempOffset}) {
    int reads = 0;
    int target = -1;
    for (std::size_t i = 0U; i < clean.port.state.frame_count; ++i) {
      const auto& f = clean.port.state.frames[i];
      if (f.is_read) {
        target = f.bytes[0] == pointer ? reads : target;
        ++reads;
      }
    }
    REQUIRE(target >= 0);
    Rig<MinimalPort> rig(Limits());
    rig.port.state.flip_at = target;
    CHECK_EQ(rig.sensor.EnsureInitialized().error, Error::BadReply);
  }
}

TEST_CASE("A reloaded limit that differs in one bit is EepromVerifyFailed") {
  for (const uint8_t pointer : {reg::kHighLimit, reg::kLowLimit, reg::kTempOffset}) {
    for (const uint16_t bit : {uint16_t{0x0001U}, uint16_t{0x8000U}}) {
      // The verification read is the first read of the register after the reset.
      Rig<MinimalPort> clean;
      REQUIRE(clean.Start());
      REQUIRE(clean.sensor.ProgramPowerOnDefaults(Limits()).ok());
      int reads = 0;
      int target = -1;
      bool reset_seen = false;
      for (std::size_t i = 0U; i < clean.port.state.frame_count; ++i) {
        const auto& f = clean.port.state.frames[i];
        reset_seen = reset_seen || (!f.is_read && (f.bytes[0] == reg::kConfiguration) &&
                                    ((f.bytes[2] & 0x02U) != 0U)); // Soft_Reset
        if (f.is_read) {
          target = (reset_seen && (target < 0) && (f.bytes[0] == pointer)) ? reads : target;
          ++reads;
        }
      }
      Rig<MinimalPort> rig;
      REQUIRE(rig.Start());
      REQUIRE(target >= 0);
      rig.port.state.flip_at = target;
      rig.port.state.flip_mask = bit;
      CHECK_EQ(rig.sensor.ProgramPowerOnDefaults(Limits()).error, Error::EepromVerifyFailed);
    }
  }
}

TEST_CASE("The longest wait for data is accepted") {
  Rig<MinimalPort> rig;
  REQUIRE(rig.Start());
  CHECK_EQ(rig.sensor.WaitDataReady(tmp117::kMaxWaitMs).error, Error::Ok);
}

TEST_CASE("A lost Configuration write is settled from the chip, not taken for a reset") {
  Rig<MinimalPort> clean;
  REQUIRE(clean.Start());
  const std::size_t from = clean.port.state.frame_count;
  REQUIRE(clean.sensor.SetAveraging(Averaging::X32).ok());
  std::size_t write = from;
  while (clean.port.state.frames[write].is_read) {
    ++write;
  }
  Rig<MinimalPort> rig;
  REQUIRE(rig.Start());
  rig.port.state.fail_transfer = rig.Transfers() + static_cast<int>(write - from);
  CHECK(!rig.sensor.SetAveraging(Averaging::X32).ok());
  CHECK_EQ(rig.sensor.SetAveraging(Averaging::X32).error, Error::Ok);
  CHECK(rig.sensor.IsInitialized());
}

TEST_CASE("A chip that does not come back from the reset after programming is a Timeout") {
  Rig<MinimalPort> clean;
  REQUIRE(clean.Start());
  const std::size_t from = clean.port.state.frame_count;
  REQUIRE(clean.sensor.ProgramUserWord(0x1234U).ok());
  std::size_t reset = from;
  while (clean.port.state.frames[reset].is_read ||
         (clean.port.state.frames[reset].bytes[0] != reg::kConfiguration) ||
         ((clean.port.state.frames[reset].bytes[2] & 0x02U) == 0U)) { // Soft_Reset
    ++reset;
  }
  Rig<MinimalPort> rig;
  REQUIRE(rig.Start());
  // From the first read after the reset on, the chip is in a power-up load that never ends.
  rig.port.state.chip.por_load_us = 1'000'000'000U;
  rig.port.state.reset_at_transfer = rig.Transfers() + static_cast<int>(reset - from) + 1;
  CHECK_EQ(rig.sensor.ProgramUserWord(0x1234U).error, Error::Timeout);
}

TEST_CASE("A traceability word that changes over the programming is EepromVerifyFailed") {
  for (const uint8_t pointer : {reg::kEeprom1, reg::kEeprom3}) {
    Rig<MinimalPort> clean;
    REQUIRE(clean.Start());
    const std::size_t from = clean.port.state.frame_count;
    REQUIRE(clean.sensor.ProgramUserWord(0x1234U).ok());
    int reads = 0;
    int target = -1;
    for (std::size_t i = 0U; i < clean.port.state.frame_count; ++i) {
      const auto& f = clean.port.state.frames[i];
      if (f.is_read) {
        target = ((i >= from) && (f.bytes[0] == pointer)) ? reads : target; // the last one
        ++reads;
      }
    }
    REQUIRE(target >= 0);
    Rig<MinimalPort> rig;
    REQUIRE(rig.Start());
    rig.port.state.flip_at = target;
    CHECK_EQ(rig.sensor.ProgramUserWord(0x1234U).error, Error::EepromVerifyFailed);
  }
}
