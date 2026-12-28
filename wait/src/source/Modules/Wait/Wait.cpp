// Wait: pass hours of the day from the pause menu.
//
// The menu entry and its page are data (Mods\EditorMenuUI). The page can only send words, so this module listens for its three
// (ac4wait_open, ac4wait_go_<hours>, ac4wait_close) and answers one question (AC4WAIT_STATE). Everything else goes on untouched.
// Moving the time is what the game's own story action does (ActionTimeOfDay, 0x1002C90): write the hour of the world's clock.

#include <CommunityPatches/Module.h>
#include "WaitCore.h"
#include <cstdio>

CP_MODULE("Wait", "1.0.0", CP_CATEGORY_OTHER, "Wait: pass hours of the day from the pause menu")

namespace
{
	constexpr uintptr_t MenuSendFunc = 0x803E50;
	constexpr uintptr_t MenuGetFunc = 0x807140;
	constexpr uintptr_t GetCurrentWorldFunc = 0x54D4D0;
	constexpr uint8_t MenuSendStart[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x7C };
	constexpr uint8_t MenuGetStart[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18 };

	// The world's clock
	volatile float* const Hour = reinterpret_cast<volatile float*>(0x27485B8);
	volatile int* const PauseCount = reinterpret_cast<volatile int*>(0x27485C0);
	volatile uint8_t* const StopsAtHour = reinterpret_cast<volatile uint8_t*>(0x27485C4);
	volatile uint8_t* const HeldByStory = reinterpret_cast<volatile uint8_t*>(0x2748610);

	using MenuFn = int*(__fastcall*)(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* last);
	MenuFn SendNext = nullptr;
	MenuFn GetNext = nullptr;
	bool GetTried = false;

	enum class Step { Idle, Closing, Passing, Settling };

	SRWLOCK Lock = SRWLOCK_INIT;
	Step Now = Step::Idle;
	int Hours = 0;
	float Start = 0.0f, Seconds = 0.0f, Shown = 0.0f;
	void* StartWorld = nullptr;
	ULONGLONG StepAt = 0;
	bool PageOpen = false;
	int SettleTries = 0;

	// What the overlay says after a wait that didn't happen
	const char* Notice = nullptr;
	ULONGLONG NoticeUntil = 0;

	int LastHours = 8;
	float HoursPerSecond = 4.0f;
	bool ShowClock = true;

	struct Locked
	{
		Locked() { AcquireSRWLockExclusive(&Lock); }
		~Locked() { ReleaseSRWLockExclusive(&Lock); }
	};

	void* CurrentWorld()
	{
		return reinterpret_cast<void*(__cdecl*)()>(GetCurrentWorldFunc)();
	}

	const char* HeldReason()
	{
		return *HeldByStory || *StopsAtHour ? "this memory holds the time" : nullptr;
	}

	void LogClock(const char* what)
	{
		cp::Log("%s: hour %.3f, pause count %d, stops at hour %d, held by story %d", what, *Hour, *PauseCount, *StopsAtHour, *HeldByStory);
	}

	void Refuse(const char* why, ULONGLONG now)
	{
		Now = Step::Idle;
		Notice = why;
		NoticeUntil = now + 4000;
		LogClock(why);
	}

	void OnOpen()
	{
		Locked lock;
		PageOpen = true;

		// Paused again before the hours were over: let them be over, so the page shows the right time
		if (Now == Step::Passing)
		{
			*Hour = WaitCore::Wrap(Start + Hours);
		}

		Now = Step::Idle;
		LogClock("Page opened");
	}

	void OnGo(int hours)
	{
		Locked lock;

		if (HeldReason())
		{
			Refuse(HeldReason(), GetTickCount64());
			return;
		}

		Hours = hours;
		Start = *Hour;
		StartWorld = CurrentWorld();
		StepAt = GetTickCount64();
		Now = Step::Closing;

		if (LastHours != hours)
		{
			LastHours = hours;
			cp::Config::SetInt("Wait", "Hours", hours);
		}

		cp::Log("Wait %d hours from %.3f", hours, Start);
	}

	void OnClose()
	{
		Locked lock;
		PageOpen = false;

		if (Now == Step::Closing)
		{
			StepAt = GetTickCount64();
		}
	}

	int* __fastcall MenuGet(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* result);

	// The page's question is only answered from the first time it is opened: Living Caribbean wants to be the first to hook this one
	void HookGet()
	{
		if (GetTried)
		{
			return;
		}

		GetTried = true;
		WaitCore::HookResult result = WaitCore::Install(MenuGetFunc, MenuGetStart, reinterpret_cast<void*>(&MenuGet), reinterpret_cast<void**>(&GetNext));
		cp::Log("Menu question hook: %s", result == WaitCore::HookFresh ? "first" : result == WaitCore::HookChained ? "in front of another mod's" : "REFUSED");
	}

	bool OnWord(const wchar_t* id)
	{
		if (!wcscmp(id, L"ac4wait_open"))
		{
			HookGet();
			OnOpen();
		}
		else if (!wcscmp(id, L"ac4wait_close"))
		{
			OnClose();
		}
		else if (int hours = WaitCore::ParseGo(id))
		{
			OnGo(hours);
		}
		else
		{
			return false;
		}

		return true;
	}

	const wchar_t* FirstWord(int count, wchar_t** args)
	{
		return static_cast<uint16_t>(count) && args ? args[0] : nullptr;
	}

	int* __fastcall MenuSend(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* last)
	{
		const wchar_t* id = FirstWord(count, args);

		if (id && !wcsncmp(id, L"ac4wait_", 8) && OnWord(id))
		{
			if (out)
			{
				*out = 0;
			}

			return out;
		}

		return SendNext(self, edx, out, a3, count, args, last);
	}

	int* __fastcall MenuGet(void* self, void* edx, int* out, int a3, int count, wchar_t** args, void* result)
	{
		const wchar_t* id = FirstWord(count, args);

		if (!id || !result || wcscmp(id, L"AC4WAIT_STATE"))
		{
			return GetNext(self, edx, out, a3, count, args, result);
		}

		const char* reason = HeldReason();
		wchar_t text[128];
		swprintf_s(text, L"wait|%.4f|%d|%hs", *Hour, LastHours, reason ? reason : "");
		(*reinterpret_cast<void(__thiscall***)(void*, const wchar_t*)>(result))[1](result, text);

		if (out)
		{
			*out = 0;
		}

		return out;
	}

	void __cdecl OnPresent(void*, void*, CP_PresentPhase phase, int32_t)
	{
		if (phase != CP_PRESENT_BEFORE || Now == Step::Idle)
		{
			return;
		}

		Locked lock;
		ULONGLONG now = GetTickCount64();

		if (Now != Step::Idle && CurrentWorld() != StartWorld)
		{
			Refuse("the wait was called off", now);
			return;
		}

		if (Now == Step::Closing)
		{
			ULONGLONG since = now - StepAt;

			if (PageOpen || since < 700)
			{
				return;
			}

			// The clock moving by itself means the game is running again
			bool running = *Hour != Start;

			if (!running && since < 3000)
			{
				return;
			}

			if (HeldReason() || (!running && *PauseCount > 0))
			{
				Refuse("this memory holds the time", now);
				return;
			}

			LogClock(running ? "Game running, hours pass" : "Clock not seen moving, hours pass");
			Start = Shown = *Hour;
			Seconds = WaitCore::Duration(Hours, HoursPerSecond);
			StepAt = now;
			Now = Step::Passing;
		}

		if (Now == Step::Passing)
		{
			if (HeldReason())
			{
				Refuse("the wait was called off", now);
				return;
			}

			float passed = (now - StepAt) / 1000.0f;
			*Hour = Shown = WaitCore::HourAt(Start, Hours, passed, Seconds);

			if (passed >= Seconds)
			{
				Now = Step::Settling;
				SettleTries = 0;
				StepAt = now;
			}
		}
		else if (Now == Step::Settling && now - StepAt >= 250)
		{
			// The game adds to the hour on its own thread, so its last sum may have been written over ours
			float end = WaitCore::Wrap(Start + Hours);

			if (WaitCore::Apart(*Hour, end) > 0.25f && SettleTries++ < 3)
			{
				*Hour = end;
				StepAt = now;
				return;
			}

			LogClock("Wait over");
			Now = Step::Idle;
			NoticeUntil = 0;
		}
	}

	void Centered(ImDrawList* draw, float y, float size, ImU32 color, const char* text)
	{
		ImFont* font = ImGui::GetFont();
		float x = (ImGui::GetIO().DisplaySize.x - font->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x) * 0.5f;
		draw->AddText(font, size, ImVec2(x + 2.0f, y + 2.0f), IM_COL32(0, 0, 0, 170), text);
		draw->AddText(font, size, ImVec2(x, y), color, text);
	}

	void __cdecl RenderOverlay(void*)
	{
		Locked lock;
		float height = ImGui::GetIO().DisplaySize.y;

		if (ShowClock && (Now == Step::Passing || Now == Step::Settling))
		{
			char text[16];
			int minutes = static_cast<int>(Shown * 60.0f) % 1440;
			sprintf_s(text, "%02d:%02d", minutes / 60, minutes % 60);
			Centered(ImGui::GetForegroundDrawList(), height * 0.10f, height * 0.06f, IM_COL32(240, 240, 235, 255), text);
		}
		else if (Now == Step::Idle && Notice && GetTickCount64() < NoticeUntil)
		{
			Centered(ImGui::GetForegroundDrawList(), height * 0.10f, height * 0.03f, IM_COL32(240, 240, 235, 255), Notice);
		}
	}

	void __cdecl RenderPanel(void*)
	{
		if (ImGui::Checkbox("Show the time while the hours pass", &ShowClock))
		{
			cp::Config::SetBool("Wait", "ShowClock", ShowClock);
		}

		if (ImGui::SliderFloat("Hours per second", &HoursPerSecond, 1.0f, 12.0f, "%.0f"))
		{
			cp::Config::SetFloat("Wait", "HoursPerSecond", HoursPerSecond);
		}

		cp::Gui::Tooltip("A wait always takes between 1.5 and 6 seconds.");
	}
}

bool ModuleLoad()
{
	LastHours = cp::Config::GetInt("Wait", "Hours", 8);
	LastHours = LastHours < 1 ? 1 : LastHours > 24 ? 24 : LastHours;
	HoursPerSecond = cp::Config::GetFloat("Wait", "HoursPerSecond", 4.0f);
	ShowClock = cp::Config::GetBool("Wait", "ShowClock", true);

	// The file is named ZZ_Wait so that the map creator, which only hooks an untouched function, has gone first
	WaitCore::HookResult result = WaitCore::Install(MenuSendFunc, MenuSendStart, reinterpret_cast<void*>(&MenuSend), reinterpret_cast<void**>(&SendNext));

	if (result == WaitCore::HookRefused)
	{
		cp::LogError("The menu's command function is not the one of game version 1.08");

		return false;
	}

	cp::Log("Menu command hook: %s", result == WaitCore::HookFresh ? "first" : "in front of another mod's");
	cp::Gui::AddPresentCallback(OnPresent);
	cp::Gui::AddOverlay(RenderOverlay);
	cp::Gui::AddPanel("Wait", RenderPanel);

	return true;
}
