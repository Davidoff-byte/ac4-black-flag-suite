#pragma once
// The parts of the wait that need no game: the sums, and putting a hook at a function's start. Tested by D:\AC4-WAIT\test\test_core.cpp.
#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace WaitCore
{
	inline float Wrap(double hour)
	{
		double wrapped = std::fmod(hour, 24.0);
		float value = static_cast<float>(wrapped < 0.0 ? wrapped + 24.0 : wrapped);

		return value >= 24.0f ? 0.0f : value;
	}

	// Distance between two times of day the short way round, in hours
	inline float Apart(float a, float b)
	{
		float d = std::fabs(Wrap(a) - Wrap(b));

		return d > 12.0f ? 24.0f - d : d;
	}

	inline float Duration(int hours, float hoursPerSecond)
	{
		float seconds = hours / (hoursPerSecond > 0.1f ? hoursPerSecond : 0.1f);

		return seconds < 1.5f ? 1.5f : seconds > 6.0f ? 6.0f : seconds;
	}

	// Hour after the given seconds: starts and ends gently, lands on start + hours exactly
	inline float HourAt(float start, int hours, float seconds, float duration)
	{
		double t = duration > 0.0f ? seconds / duration : 1.0;
		t = t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t;

		return Wrap(start + hours * (t * t * (3.0 - 2.0 * t)));
	}

	// "ac4wait_go_8" -> 8, 0 for anything but 1 to 24
	inline int ParseGo(const wchar_t* id)
	{
		if (wcsncmp(id, L"ac4wait_go_", 11))
		{
			return 0;
		}

		int value = 0;
		const wchar_t* p = id + 11;

		for (; *p >= L'0' && *p <= L'9' && value < 100; p++)
		{
			value = value * 10 + (*p - L'0');
		}

		return *p == 0 && value >= 1 && value <= 24 ? value : 0;
	}

	inline int32_t Rel(uintptr_t at, uintptr_t to)
	{
		return static_cast<int32_t>(to - (at + 5));
	}

	enum HookResult { HookRefused = 0, HookFresh = 1, HookChained = 2 };

	// Hooks the function at address, whose first six bytes are three whole instructions without relative operands (prologue).
	// If another mod already put a jump there, ours goes in front and calls that mod's next. The eight bytes change in one step.
	inline HookResult Install(uintptr_t address, const uint8_t (&prologue)[6], void* hook, void** original)
	{
		uint8_t* code = reinterpret_cast<uint8_t*>(address);
		LONG64 before = 0;

		if (address & 7)
		{
			return HookRefused;
		}

		memcpy(&before, code, 8);
		uint8_t next[8];
		memcpy(next, code, 8);
		HookResult result = HookRefused;

		if (code[0] == 0xE9)
		{
			int32_t rel;
			memcpy(&rel, code + 1, 4);
			*original = reinterpret_cast<void*>(address + 5 + rel);
			result = HookChained;
		}
		else if (!memcmp(code, prologue, 6))
		{
			uint8_t* stub = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));

			if (!stub)
			{
				return HookRefused;
			}

			memcpy(stub, code, 6);
			stub[6] = 0xE9;
			int32_t back = Rel(reinterpret_cast<uintptr_t>(stub) + 6, address + 6);
			memcpy(stub + 7, &back, 4);
			*original = stub;
			next[5] = 0x90;
			result = HookFresh;
		}
		else
		{
			return HookRefused;
		}

		next[0] = 0xE9;
		int32_t rel = Rel(address, reinterpret_cast<uintptr_t>(hook));
		memcpy(next + 1, &rel, 4);
		LONG64 after;
		memcpy(&after, next, 8);
		DWORD old;

		if (!VirtualProtect(code, 8, PAGE_EXECUTE_READWRITE, &old))
		{
			return HookRefused;
		}

		bool written = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(code), after, before) == before;
		VirtualProtect(code, 8, old, &old);
		FlushInstructionCache(GetCurrentProcess(), code, 8);

		return written ? result : HookRefused;
	}
}
