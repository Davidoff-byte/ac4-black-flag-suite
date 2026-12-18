// ZZ_AC4Mods.dll - a Community Patches module (Kamzik123's AC4BFCommunityPatches) that loads our own
// AC4 mods (game\plugins\*.asi) after every Community Patches module has made its patches, and puts their
// menus into the Community Patches window (Insert).
//
// Why: Community Patches and the Ultimate ASI Loader both ship as dinput8.dll. With this module the
// game folder keeps Kamzik's dinput8.dll proxy, and UAL is not needed. The core loads modules in
// alphabetical order (source/Core/Modules.cpp LoadAll, std::sort), "ZZ_" puts this one last, so our
// ASIs see the patches of every Community Patches module and chain through them.
// Load time is the same as UAL's: from the CRT entry point (GetSystemTimeAsFileTime import hook),
// before the game's static constructors and WinMain, outside the loader lock.
//
// Menu (2026-12-14, krys: "merge everything into the com patches insert menu"): the sidebar of the Community
// Patches window gets an "AC4 Mods" group. Graphics / Combat (AC4Main.asi) and Hot-swap (AC4Hotswap.asi) are those
// mods' own panels, drawn by them into this window's ImGui context (ac4mods_host.h); with this module loaded they
// open no window of their own and listen to no panel key. Weapons, Rope and Healing have no panel of their own:
// their pages edit plugins\<mod>.ini (comments kept, WritePrivateProfileString per changed key).
//
// Only include/CommunityPatches/API.h (plain C) and the ImGui that CommunityPatches.dll exports are used (the way
// his own modules draw, build\Module.props); nothing of Kamzik's code is changed.

#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "API.h"
#include "imgui.h"
#include "ac4mods_host.h"

namespace
{
	const CP_ModuleInfo Info =
	{
		CP_API_VERSION,
		"AC4Mods",
		"1.1",
		"Loads krys's AC4 mods (plugins\\*.asi) after the Community Patches modules and lists their settings here.",
		"AC4 Mods",
	};

	const CP_Api* Api = nullptr;
	CP_Module* Self = nullptr;

	std::wstring GameDirectory()
	{
		wchar_t path[MAX_PATH];
		DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring s(path, length);
		return s.substr(0, s.find_last_of(L"\\/") + 1);
	}

	std::string Narrow(const std::wstring& w)
	{
		int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
		std::string s(n > 0 ? n - 1 : 0, '\0');
		if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
		return s;
	}

	std::vector<std::wstring> ListAsi(const std::wstring& folder)
	{
		std::vector<std::wstring> names;
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW((folder + L"*.asi").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return names;
		do
		{
			// FindFirstFile also matches 8.3 short names ("x.asix" -> X~1.ASI): keep only names that really end in .asi
			size_t n = wcslen(fd.cFileName);
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n > 4 && _wcsicmp(fd.cFileName + n - 4, L".asi") == 0)
				names.push_back(fd.cFileName);
		} while (FindNextFileW(h, &fd));
		FindClose(h);
		// Same order every start (UAL loaded a folder in its find order, which is alphabetical on NTFS)
		std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
		return names;
	}

	// ---------------------------------------------------------------- panels drawn by our ASIs
	typedef int(__cdecl* PanelCountFn)(void);
	typedef const char*(__cdecl* PanelTitleFn)(int);
	typedef bool(__cdecl* DrawPanelFn)(int, const AC4ModsUi*);

	struct AsiPanel
	{
		std::string title, owner;
		DrawPanelFn draw;
		int index;
		bool registered, failedLogged;
	};
	std::vector<AsiPanel*> AsiPanels;

	void* HostAlloc(size_t size, void*) { return ImGui::MemAlloc(size); }
	void HostFree(void* p, void*) { ImGui::MemFree(p); }

	bool CallDraw(AsiPanel* p, const AC4ModsUi* ui)
	{
		__try { return p->draw(p->index, ui); }
		__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	}

	void __cdecl RenderAsiPanel(void* user)
	{
		AsiPanel* p = static_cast<AsiPanel*>(user);
		AC4ModsUi ui{};
		ui.size = sizeof ui;
		ui.imguiVersion = IMGUI_VERSION;
		ui.context = ImGui::GetCurrentContext();
		ui.alloc = &HostAlloc;
		ui.free = &HostFree;
		ui.sizeIO = sizeof(ImGuiIO);
		ui.sizeStyle = sizeof(ImGuiStyle);
		ui.sizeVec2 = sizeof(ImVec2);
		ui.sizeVec4 = sizeof(ImVec4);
		ui.sizeDrawVert = sizeof(ImDrawVert);
		ui.sizeDrawIdx = sizeof(ImDrawIdx);
		const bool ok = CallDraw(p, &ui);
		if (!ok)
		{
			ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s could not draw this page (another ImGui version, or an error).", p->owner.c_str());
			ImGui::TextDisabled("See CommunityPatches.log and the mod's own log.");
			if (!p->failedLogged)
			{
				p->failedLogged = true;
				Api->Log(Self, CP_LOG_ERROR, "%s: page '%s' did not draw", p->owner.c_str(), p->title.c_str());
			}
		}
	}

	void CollectPanels(HMODULE h, const std::string& owner)
	{
		auto count = reinterpret_cast<PanelCountFn>(GetProcAddress(h, "AC4Mods_PanelCount"));
		auto title = reinterpret_cast<PanelTitleFn>(GetProcAddress(h, "AC4Mods_PanelTitle"));
		auto draw = reinterpret_cast<DrawPanelFn>(GetProcAddress(h, "AC4Mods_DrawPanel"));
		if (!count || !title || !draw) return;
		const int n = count();
		for (int i = 0; i < n && i < 16; i++)
		{
			const char* t = title(i);
			AsiPanels.push_back(new AsiPanel{ t ? t : owner, owner, draw, i, false, false });
		}
	}

	// ---------------------------------------------------------------- ini pages (Weapons, Rope, Healing)
	struct IniKey
	{
		std::string section, key, value, saved, help;
		char buf[256];
	};
	struct IniPage
	{
		const char* title;
		const char* asi;
		const char* ini;
		const char* applies;
		std::string path;
		bool loaded = false, exists = false;
		std::vector<IniKey> keys;
		std::string note;
		DWORD noteAt = 0;
	};
	IniPage IniPages[] =
	{
		{ "Weapons", "AC4Weapons.asi", "AC4Weapons.ini", "It reads its ini when the game starts: saved changes apply at the next start." },
		{ "Rope", "AC4Rope.asi", "AC4Rope.ini", "It reads its ini when the game starts: saved changes apply at the next start." },
		{ "Healing", "AC4Healing.asi", "AC4Healing.ini", "It re-reads its ini while the game runs: saved changes apply within a second." },
	};

	std::string Trim(const std::string& s)
	{
		size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
		return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
	}

	void LoadIniPage(IniPage& p)
	{
		p.keys.clear();
		p.loaded = true;
		FILE* f = nullptr;
		p.exists = fopen_s(&f, p.path.c_str(), "rb") == 0 && f;
		if (!p.exists) return;
		std::string section, help;
		char line[1024];
		while (fgets(line, sizeof line, f))
		{
			std::string t = Trim(line);
			if (t.empty()) { help.clear(); continue; }
			if (t[0] == ';' || t[0] == '#')
			{
				if (!help.empty()) help += "\n";
				help += Trim(t.substr(1));
				continue;
			}
			if (t[0] == '[')
			{
				size_t e = t.find(']');
				section = t.substr(1, e == std::string::npos ? std::string::npos : e - 1);
				help.clear();
				continue;
			}
			size_t eq = t.find('=');
			if (eq == std::string::npos) continue;
			IniKey k;
			k.section = section;
			k.key = Trim(t.substr(0, eq));
			k.value = k.saved = Trim(t.substr(eq + 1));
			k.help = help;
			strncpy_s(k.buf, k.value.c_str(), _TRUNCATE);
			p.keys.push_back(k);
			help.clear();
		}
		fclose(f);
	}

	// "0x4F" -> "O", "116" -> "F5"; empty if the value is not a key code
	std::string KeyName(const std::string& v)
	{
		char* end = nullptr;
		long vk = strtol(v.c_str(), &end, 0);
		if (!end || end == v.c_str() || !Trim(end).empty() || vk <= 0 || vk > 0xFE) return {};
		if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
		UINT sc = MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
		switch (vk)
		{
		case VK_PRIOR: case VK_NEXT: case VK_END: case VK_HOME: case VK_INSERT: case VK_DELETE:
		case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: sc |= 0x100; break;
		}
		char b[64] = "";
		return GetKeyNameTextA(static_cast<LONG>(sc << 16), b, sizeof b) > 0 ? std::string(b) : std::string();
	}

	void Help(const std::string& text)
	{
		if (text.empty()) return;
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", text.c_str());
	}

	void __cdecl RenderIniPage(void* user)
	{
		IniPage& p = *static_cast<IniPage*>(user);
		if (!p.loaded) LoadIniPage(p);
		const bool running = GetModuleHandleA(p.asi) != nullptr;
		if (!p.exists)
		{
			ImGui::TextDisabled("%s is not in this game's plugins folder (%s).", p.ini, running ? "the mod is loaded with its defaults" : "the mod is not installed");
			if (ImGui::Button("Look again")) p.loaded = false;
			return;
		}
		ImGui::TextDisabled("%s %s. %s", p.asi, running ? "is loaded" : "is NOT loaded", p.applies);
		bool dirty = false;
		for (const IniKey& k : p.keys)
			if (k.value != k.saved) dirty = true;
		if (ImGui::Button("Save"))
		{
			int n = 0;
			for (IniKey& k : p.keys)
				if (k.value != k.saved && WritePrivateProfileStringA(k.section.c_str(), k.key.c_str(), k.value.c_str(), p.path.c_str()))
				{
					k.saved = k.value;
					n++;
				}
			p.note = "Saved " + std::to_string(n) + " value(s) to " + p.ini;
			p.noteAt = GetTickCount();
			Api->Log(Self, CP_LOG_INFO, "%s: %s", p.title, p.note.c_str());
		}
		ImGui::SameLine();
		if (ImGui::Button("Revert"))
			for (IniKey& k : p.keys)
			{
				k.value = k.saved;
				strncpy_s(k.buf, k.value.c_str(), _TRUNCATE);
			}
		ImGui::SameLine();
		if (ImGui::Button("Reload from file"))
		{
			p.loaded = false;
			return;
		}
		if (dirty)
		{
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1), "*unsaved*");
		}
		if (!p.note.empty() && GetTickCount() - p.noteAt < 4000) ImGui::TextColored(ImVec4(0.5f, 1, 0.6f, 1), "%s", p.note.c_str());
		ImGui::Separator();

		std::string section = "\x01";
		bool open = false;
		for (size_t i = 0; i < p.keys.size(); i++)
		{
			IniKey& k = p.keys[i];
			if (k.section != section)
			{
				section = k.section;
				open = ImGui::CollapsingHeader(section.empty() ? "(no section)" : section.c_str(), i == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0);
			}
			if (!open) continue;
			ImGui::PushID(static_cast<int>(i));
			const bool changed = k.value != k.saved;
			if (changed) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.85f, 0.4f, 1));
			ImGui::SetNextItemWidth(220);
			if (ImGui::InputText("##v", k.buf, sizeof k.buf)) k.value = Trim(k.buf);
			ImGui::SameLine();
			ImGui::TextUnformatted(k.key.c_str());
			if (changed) ImGui::PopStyleColor();
			if (k.section == "Keys" || k.key.find("Key") != std::string::npos)
			{
				std::string kn = KeyName(k.value);
				if (!kn.empty())
				{
					ImGui::SameLine();
					ImGui::TextDisabled("= %s", kn.c_str());
				}
			}
			Help(k.help);
			ImGui::PopID();
		}
	}
}

extern "C" __declspec(dllexport) const CP_ModuleInfo* __cdecl CP_GetModuleInfo()
{
	return &Info;
}

// Our ASIs ask for this to know that Community Patches draws their panels (ac4mods_host.h AC4Mods_Hosted)
extern "C" __declspec(dllexport) int __cdecl AC4Mods_HostVersion()
{
	return AC4MODS_HOST_VERSION;
}

extern "C" __declspec(dllexport) bool __cdecl CP_ModuleLoad(CP_Module* module, const CP_Api* api)
{
	Api = api;
	Self = module;

	// If the Ultimate ASI Loader is still in the folder under another name it would load the same ASIs a second time
	for (const wchar_t* proxy : { L"winmm.dll", L"version.dll", L"dsound.dll", L"d3d9.dll", L"wininet.dll", L"xinput1_3.dll" })
	{
		HMODULE m = GetModuleHandleW(proxy);
		if (m && GetProcAddress(m, "IsUltimateASILoader"))
		{
			api->Log(module, CP_LOG_WARNING, "Ultimate ASI Loader is loaded as %ls, it loads the ASIs itself: not loading them a second time", proxy);
			return true;
		}
	}

	std::wstring root = GameDirectory();
	int loaded = 0, failed = 0;

	for (const wchar_t* sub : { L"", L"plugins\\", L"scripts\\" })
	{
		std::wstring folder = root + sub;
		for (const std::wstring& name : ListAsi(folder))
		{
			std::wstring path = folder + name;
			// Same flags UAL used, so an ASI's own imports resolve next to it first
			HMODULE h = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (h)
			{
				api->Log(module, CP_LOG_INFO, "Loaded %s%s at %p", Narrow(sub).c_str(), Narrow(name).c_str(), h);
				loaded++;
				CollectPanels(h, Narrow(name));
			}
			else
			{
				api->Log(module, CP_LOG_ERROR, "Failed to load %s%s (error %lu)", Narrow(sub).c_str(), Narrow(name).c_str(), GetLastError());
				failed++;
			}
		}
	}

	api->Log(module, CP_LOG_INFO, "%d ASI loaded, %d failed", loaded, failed);

	// The "AC4 Mods" pages in this order; a page an ASI adds that is not listed here comes after them
	const std::string plugins = Narrow(root) + "plugins\\";
	for (IniPage& p : IniPages) p.path = plugins + p.ini;
	int pages = 0;
	auto addAsi = [&](const char* title)
	{
		for (AsiPanel* p : AsiPanels)
			if (!p->registered && p->title == title)
			{
				api->AddPanel(module, p->title.c_str(), &RenderAsiPanel, p);
				p->registered = true;
				pages++;
				api->Log(module, CP_LOG_INFO, "AC4 Mods page '%s' from %s", p->title.c_str(), p->owner.c_str());
			}
	};
	auto addIni = [&](const char* title)
	{
		for (IniPage& p : IniPages)
			if (strcmp(p.title, title) == 0)
			{
				api->AddPanel(module, p.title, &RenderIniPage, &p);
				pages++;
			}
	};
	addAsi("Graphics");
	addAsi("Combat");
	addIni("Weapons");
	addIni("Rope");
	addAsi("Hot-swap");
	addIni("Healing");
	for (AsiPanel* p : AsiPanels) addAsi(p->title.c_str());
	api->Log(module, CP_LOG_INFO, "AC4 Mods menu: %d page(s)", pages);

	// Always stay loaded: this module made no patches, and unloading would not unload the ASIs
	return true;
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, void*)
{
	if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module);
	return TRUE;
}
