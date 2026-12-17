// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host fixture for Sm8650Watchdog.h. No hardware, no XNU:
//
//   c++ -std=c++17 -Wall -Wextra -Werror kits/Sm8650Platform/tests/Sm8650Watchdog.cpp
//       -o out/Sm8650Watchdog && out/Sm8650Watchdog
//
// The model below behaves like the Gunyah side: the timeout window has to be
// programmed before the control call, a refresh is only accepted while armed,
// and the status word mirrors the vendor layout.
#include "../Sm8650Watchdog.h"

#include <cassert>
#include <cstdio>
#include <cstring>

namespace wd = sm8650_wdt;

enum : unsigned { kEnableTag = 103, kDisableTag = 102 };

struct Model {
	unsigned window, maxWindow, programmed;
	int armed;
	unsigned setTime, control, status, ping;
	unsigned controlEnable, controlDisable;
	int failFunction;
	unsigned order[16];
	unsigned orderCount;

	void push(unsigned tag)
	{
		if (orderCount < 16) order[orderCount++] = tag;
	}
};

static Model gModel;

static int32_t smc(uint64_t function, uint64_t arg, uint64_t arg2, uint64_t *state)
{
	switch (function) {
	case wd::kSetTime:
		++gModel.setTime;
		gModel.window = unsigned(arg);
		gModel.programmed = unsigned(arg);
		gModel.maxWindow = unsigned(arg2);
		gModel.push(unsigned(wd::kSetTime));
		return gModel.failFunction == int(wd::kSetTime) ? -1 : 0;
	case wd::kControl:
		++gModel.control;
		if (unsigned(arg) == wd::kControlEnable) {
			++gModel.controlEnable;
			if (!gModel.window) return -2;
			gModel.armed = 1;
			gModel.push(kEnableTag);
		} else if (unsigned(arg) == wd::kControlDisable) {
			++gModel.controlDisable;
			gModel.armed = 0;
			gModel.push(kDisableTag);
		} else {
			return -3;
		}
		gModel.window = 0;
		return gModel.failFunction == int(wd::kControl) ? -1 : 0;
	case wd::kStatus:
		++gModel.status;
		if (state) *state = gModel.armed ? (wd::kStatusArmed | wd::kStatusEnable) : 0;
		return 0;
	case wd::kPing:
		++gModel.ping;
		if (state) *state = 0;
		return (gModel.armed && gModel.failFunction != int(wd::kPing)) ? 0 : -4;
	default:
		return -5;
	}
}

static void reset()
{
	std::memset(&gModel, 0, sizeof(gModel));
}

int main()
{
	const wd::Smc call = {smc};

	// No entry point: every operation reports Unavailable and touches nothing.
	{
		reset();
		const wd::Smc none = {nullptr};
		wd::Sequence unused = {&none, 0, false, 0, 0, 0, 0};
		assert(unused.arm() == wd::Unavailable);
		assert(unused.refresh() == wd::Unavailable);
		assert(unused.disarm() == wd::Unavailable);
		bool armed = true;
		assert(wd::state(none, &armed) == wd::Unavailable && !armed);
		assert(gModel.setTime == 0 && gModel.control == 0 && gModel.ping == 0);
	}

	// The window bounds are enforced before any SMC reaches the hypervisor.
	{
		reset();
		assert(wd::setWindow(call, 0) == wd::BadWindow);
		assert(wd::setWindow(call, wd::kMinWindowMs - 1) == wd::BadWindow);
		assert(wd::setWindow(call, wd::kMaxWindowMs + 1) == wd::BadWindow);
		assert(gModel.setTime == 0);
		assert(wd::setWindow(call, wd::kMinWindowMs) == wd::Ok);
		assert(wd::setWindow(call, wd::kMaxWindowMs) == wd::Ok);
		assert(gModel.setTime == 2 && gModel.maxWindow == wd::kMaxWindowMs);
	}

	// Arm programs the window first, then enables; refresh only while armed.
	{
		reset();
		wd::Sequence s = {&call, wd::kDefaultWindowMs, false, 0, 0, 0, 0};
		assert(s.arm() == wd::Ok);
		assert(gModel.setTime == 1 && gModel.programmed == wd::kDefaultWindowMs);
		assert(gModel.controlEnable == 1 && gModel.armed);
		assert(gModel.orderCount == 2 && gModel.order[0] == unsigned(wd::kSetTime) &&
		       gModel.order[1] == kEnableTag);
		assert(s.arms == 1 && s.armed);
		bool armed = false;
		assert(wd::state(call, &armed) == wd::Ok && armed);
		assert(s.refresh() == wd::Ok && gModel.ping == 1 && s.refreshes == 1);
		assert(s.arm() == wd::AlreadyArmed && gModel.controlEnable == 1);
		assert(s.disarm() == wd::Ok && !gModel.armed && s.disarms == 1);
		assert(s.refresh() == wd::NotArmed && gModel.ping == 1);
		assert(s.disarm() == wd::NotArmed && s.disarms == 1);
		assert(s.refusals == 2);
	}

	// A refused window leaves the watchdog unarmed and the enable call unused.
	{
		reset();
		gModel.failFunction = int(wd::kSetTime);
		wd::Sequence s = {&call, wd::kDefaultWindowMs, false, 0, 0, 0, 0};
		assert(s.arm() == wd::Refused);
		assert(gModel.controlEnable == 0 && !s.armed && s.arms == 0 && s.refusals == 1);
	}

	// A refused enable is reported and does not claim an armed state.
	{
		reset();
		gModel.failFunction = int(wd::kControl);
		wd::Sequence s = {&call, wd::kDefaultWindowMs, false, 0, 0, 0, 0};
		assert(s.arm() == wd::Refused);
		assert(!s.armed && s.arms == 0 && s.refusals == 1);
	}

	// A refused refresh is counted, and the sequence stays armed for a retry.
	{
		reset();
		wd::Sequence s = {&call, 0, false, 0, 0, 0, 0};
		assert(s.arm() == wd::Ok && gModel.programmed == wd::kDefaultWindowMs);
		gModel.failFunction = int(wd::kPing);
		assert(s.refresh() == wd::Refused);
		assert(s.armed && s.refreshes == 0 && s.refusals == 1);
		assert(s.disarm() == wd::Ok);
	}

	std::puts("PASS SM8650 Gunyah watchdog window, ordering, refresh and refusal paths");
	return 0;
}
