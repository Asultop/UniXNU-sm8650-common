// SPDX-License-Identifier: BSD-2-Clause-Patent
// SM8650 Gunyah hypervisor watchdog.
//
// The four SMC function identifiers and the call order come from a board port
// that drives them on hardware (the OPD2404 macOS bring-up): 0x86000008
// programs the vendor timeout window, 0x86000005 with 3 arms and 2 disarms,
// 0x86000006 reports state through x1, and 0x86000007 refreshes. The same four
// values appear as BR_WDT_* in the NX769J board's BootResetCore.h, where they
// were never called.
//
// Only the hardware contract lives here: no boot arguments, no IOKit, no board
// policy. The SMC entry point is injected, so a host fixture can drive the
// whole sequence against a model and a board driver only has to supply the
// inline assembly and its own gating.
//
// Nothing arms the watchdog by itself. An armed watchdog that stops being
// refreshed resets the SoC, so arming stays a caller decision.
#ifndef SM8650_WATCHDOG_H
#define SM8650_WATCHDOG_H

#include <stdint.h>

namespace sm8650_wdt {

enum : uint64_t {
	kSetTime = 0x86000008ULL,
	kControl = 0x86000005ULL,
	kStatus = 0x86000006ULL,
	kPing = 0x86000007ULL,
	kControlEnable = 3,
	kControlDisable = 2,
	// The window the vendor firmware uses during its own handoff.
	kMinWindowMs = 28000,
	kMaxWindowMs = 32000,
	kDefaultWindowMs = 30000,
	// Status bit 31 is the armed flag, bit 0 the enable request.
	kStatusArmed = 1ULL << 31,
	kStatusEnable = 1ULL,
};

struct Smc {
	// Returns the x0 status of the call and, when state is not null, its x1.
	// A null call pointer means the platform has no Gunyah watchdog.
	int32_t (*call)(uint64_t function, uint64_t arg, uint64_t arg2, uint64_t *state);
};

enum Result : int32_t {
	Ok = 0,
	Refused = 1,      // the hypervisor returned a non-zero status
	Unavailable = 2,  // no SMC entry point
	BadWindow = 3,    // outside the vendor window
	NotArmed = 4,     // refresh or disarm without a prior arm
	AlreadyArmed = 5, // a second arm without a disarm
};

// Reports whether the watchdog is armed. Both the armed flag and the enable bit
// must be set: neither alone proves the watchdog will fire.
inline Result state(const Smc &smc, bool *armed)
{
	if (armed) *armed = false;
	if (!smc.call) return Unavailable;
	uint64_t word = 0;
	if (smc.call(kStatus, 0, 0, &word) != 0) return Refused;
	const bool on = (word & (kStatusArmed | kStatusEnable)) == (kStatusArmed | kStatusEnable);
	if (armed) *armed = on;
	return Ok;
}

// Programs the timeout window. Returns BadWindow before any SMC when the
// requested window is outside the range the vendor firmware uses.
inline Result setWindow(const Smc &smc, unsigned ms)
{
	if (!smc.call) return Unavailable;
	if (ms < kMinWindowMs || ms > kMaxWindowMs) return BadWindow;
	return smc.call(kSetTime, ms, kMaxWindowMs, nullptr) == 0 ? Ok : Refused;
}

// One watchdog user: arm once, refresh while running, disarm on the way out.
// The counters let a console line or a host test tell a refusal apart from a
// refresh that never happened.
struct Sequence {
	const Smc *smc;
	unsigned windowMs;
	bool armed;
	unsigned arms, refreshes, disarms, refusals;

	Result arm()
	{
		if (!smc || !smc->call) return Unavailable;
		if (armed) return AlreadyArmed;
		const Result set = setWindow(*smc, windowMs ? windowMs : unsigned(kDefaultWindowMs));
		if (set != Ok) {
			++refusals;
			return set;
		}
		// The window has to be programmed before the control call; the vendor
		// firmware refuses an enable with no window.
		if (smc->call(kControl, kControlEnable, 0, nullptr) != 0) {
			++refusals;
			return Refused;
		}
		armed = true;
		++arms;
		return Ok;
	}

	Result refresh()
	{
		if (!smc || !smc->call) return Unavailable;
		if (!armed) {
			++refusals;
			return NotArmed;
		}
		if (smc->call(kPing, 0, 0, nullptr) != 0) {
			++refusals;
			return Refused;
		}
		++refreshes;
		return Ok;
	}

	Result disarm()
	{
		if (!smc || !smc->call) return Unavailable;
		if (!armed) {
			++refusals;
			return NotArmed;
		}
		if (smc->call(kControl, kControlDisable, 0, nullptr) != 0) {
			++refusals;
			return Refused;
		}
		armed = false;
		++disarms;
		return Ok;
	}
};

} // namespace sm8650_wdt

#endif
