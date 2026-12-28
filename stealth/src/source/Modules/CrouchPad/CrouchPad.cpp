// Crouch on the controller's right stick press, in place of centring the view.
//
// Third person cameras centre the view in PolarControlsModifier's input update (0x7D5D90), when their ResetReader (right stick
// press in every camera that has one) returns something. Only that read is replaced. The fight, target lock and helm cameras,
// cutscenes, menus and the cameras below keep centring the view, and so does the keyboard, where C is both the game's own
// "right stick press" and the crouch key of the Cheats module.

#include <CommunityPatches/Module.h>
#include <AC4/Global.h>
#include <AC4/ACHook.h>
#include <AC4/Camera2.h>
#include <AC4/Scimitar/World/World.h>
#include <AC4/Scimitar/Entity/Entity.h>
#include <AC4/Scimitar/Entity/AI/Human.h>
#include <AC4/Scimitar/Entity/AI/AIEntityHelper.h>
#include <Windows.h>

CP_MODULE("CrouchPad", "1.0.0", CP_CATEGORY_OTHER, "Crouch and stand up with the controller's right stick press, instead of centring the view")

namespace
{
	// mov edx, [ecx]; mov eax, [edx+20h]; call eax. ecx = the ResetReader, the value comes back in st0
	constexpr uintptr_t ReadResetAddr = 0x7D5F6B;
	constexpr size_t ReadResetSize = 0x7;
	uintptr_t ReadResetJumpBack = ReadResetAddr + ReadResetSize;

	constexpr uintptr_t WorldGetPlayerFunc = 0x70E810;
	constexpr uintptr_t FreeRoamingCameraVtable = 0x2727BC8;

	// Those functions take the human's interface part, whose table is set at +10Ch
	constexpr size_t InterfaceOffset = 0x10C;

	// The game's own counters behind crouching in bushes, they never go below zero
	constexpr uintptr_t AddStalkingZoneFunc = 0x169AE90;
	constexpr uintptr_t RemoveStalkingZoneFunc = 0x169AEB0;
	constexpr uintptr_t AddStalkingClipFunc = 0x169AEF0;
	constexpr uintptr_t RemoveStalkingClipFunc = 0x169AF20;

	static_assert(offsetof(Human, m_StalkingZoneCount) == InterfaceOffset + 811 * 4);
	static_assert(offsetof(Human, m_StalkingZoneBlendedCount) == InterfaceOffset + 812 * 4);
	static_assert(offsetof(Human, m_StalkingClipCount) == InterfaceOffset + 813 * 4);
	static_assert(offsetof(Human, m_StalkingClipAllowFastStalkingCount) == InterfaceOffset + 815 * 4);

	constexpr WORD RightThumb = 0x0080;

	// Free roaming cameras in which crouching makes no sense
	constexpr uint64_t KeepCentreView[] =
	{
		0x142DE41A4, // leap of faith
		0x15056FA36, 0x916C49F59, 0xB59C75913, 0x60D34AE57, 0xBD44215FE, // underwater, diving bell
		0x2EE9F9C9, 0x359297147, 0x6B3E2E3C, 0x6B5079C60, 0xB3FAC3622, // haystack, well, hiding door, merchant stand
		0x6769F3E7B, // fast travel
		0x68743FB2D, 0x924B8F8F4, 0x981FFD746, // naval mines
		0x7B3801B9A, 0x7BD5DEB8D, 0x804D86BC7, // animal attacks
		0xA6DE054F4, 0xB725FED15, 0xB834AC2E9, 0xB834AC474, 0xBB693F67C, // harpooning
	};

	bool Enabled = true;

	struct PadState
	{
		DWORD Packet;
		WORD Buttons;
		BYTE LeftTrigger, RightTrigger;
		SHORT Sticks[4];
	};

	using XInputGetStateFn = DWORD(WINAPI*)(DWORD, PadState*);
	XInputGetStateFn XInputGetStateFunc = nullptr;

	// The game polls the pad itself with XInput. This tells the controller from the keyboard.
	bool IsRightStickDown()
	{
		if (!XInputGetStateFunc)
		{
			return false;
		}

		for (DWORD i = 0; i < 4; i++)
		{
			PadState state = {};

			if (XInputGetStateFunc(i, &state) == ERROR_SUCCESS && (state.Buttons & RightThumb))
			{
				return true;
			}
		}

		return false;
	}

	bool CanCrouch(Camera2* camera)
	{
		if (!camera || *reinterpret_cast<uintptr_t*>(camera) != FreeRoamingCameraVtable || camera->m_CameraFlags.m_CinematicMode || camera->m_CameraFlags.m_IsMenuCamera)
		{
			return false;
		}

		uint64_t id = camera->GetObjectID();

		for (uint64_t entry : KeepCentreView)
		{
			if (id == entry)
			{
				return false;
			}
		}

		return true;
	}

	Human* GetPlayerHuman()
	{
		World* world = World::GetCurrentWorld();
		int player = world ? Hook::CallClassMethod<int, World*>(WorldGetPlayerFunc, world) : 0;

		return player ? reinterpret_cast<Human*>(AIEntityHelper::GetHuman(player)) : nullptr;
	}

	// Adds or takes away one crouch of our own, so what a bush has counted stays as it is. Also ends a crouch made with the C key.
	void ToggleCrouch(Human* human)
	{
		bool crouched = human->m_StalkingZoneCount > human->m_StalkingZoneBlendedCount && human->m_StalkingClipCount > 0 && human->m_StalkingClipAllowFastStalkingCount > 0;

		void* counters = reinterpret_cast<uint8_t*>(human) + InterfaceOffset;

		if (crouched)
		{
			Hook::CallClassMethod<int, void*, char>(RemoveStalkingZoneFunc, counters, 0);
			Hook::CallClassMethod<int, void*, char, char>(RemoveStalkingClipFunc, counters, 0, 1);
		}
		else
		{
			Hook::CallClassMethod<int, void*, char>(AddStalkingZoneFunc, counters, 0);
			Hook::CallClassMethod<int, void*, char, char>(AddStalkingClipFunc, counters, 0, 1);
		}

		cp::Log("%s (camera %llX)", crouched ? "Stand up" : "Crouch", Camera2::GetCurrentCamera()->GetObjectID());
	}

	float __fastcall ReadReset(void* reader)
	{
		using ReadFn = float(__thiscall*)(void*);
		float value = (*reinterpret_cast<ReadFn**>(reader))[8](reader);

		if (value == 0.0f || !Enabled || !IsRightStickDown() || !CanCrouch(Camera2::GetCurrentCamera()))
		{
			return value;
		}

		Human* human = GetPlayerHuman();

		if (!human)
		{
			return value;
		}

		// Two cameras can read the same press while one blends into the other
		static ULONGLONG lastToggle = 0;
		ULONGLONG now = GetTickCount64();

		if (now - lastToggle >= 150)
		{
			lastToggle = now;
			ToggleCrouch(human);
		}

		return 0.0f;
	}

	void __declspec(naked) ReadResetStub()
	{
		__asm
		{
			call ReadReset
			jmp ReadResetJumpBack
		}
	}

	void __cdecl RenderPanel(void*)
	{
		if (ImGui::Checkbox("Crouch with the right stick press", &Enabled))
		{
			cp::Config::SetBool("CrouchPad", "Enabled", Enabled);
		}

		cp::Gui::Tooltip("On foot, pressing the controller's right stick crouches or stands up instead of centring the view.");
	}
}

bool ModuleLoad()
{
	Enabled = cp::Config::GetBool("CrouchPad", "Enabled", true);

	for (const char* name : { "xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll" })
	{
		HMODULE module = GetModuleHandleA(name);

		if (module && (XInputGetStateFunc = reinterpret_cast<XInputGetStateFn>(GetProcAddress(module, "XInputGetState"))))
		{
			break;
		}
	}

	if (!XInputGetStateFunc)
	{
		cp::LogError("XInput is not loaded");

		return false;
	}

	if (!cp::Patch::Jump(ReadResetAddr, ReadResetSize, &ReadResetStub, { 0x8B, 0x11, 0x8B, 0x42, 0x20, 0xFF, 0xD0 }))
	{
		return false;
	}

	cp::Gui::AddPanel("Crouch button", RenderPanel);

	return true;
}
