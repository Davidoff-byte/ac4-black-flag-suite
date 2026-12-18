// ac4mods_host.h - our ASIs draw their panels inside Kamzik123's Community Patches window (Insert).
//
// ZZ_AC4Mods.dll (a Community Patches module, this folder) loads the ASIs and registers a panel in the CP window
// for every panel an ASI exports. When CP draws that panel, ZZ_AC4Mods calls the ASI with CP's ImGui context and
// allocator; the ASI's ImGui copy (the same version, 1.92.6, copied from CP's external/imgui, default imconfig)
// draws into that context. ImGui supports this across DLLs: same version and layout, SetCurrentContext and
// SetAllocatorFunctions (imgui.h, "Context creation and access" / "Memory Allocators").
//
// Master copy: bf-kamzik-compat/loader/ac4mods_host.h. Copies: bf-gfx/src, AC4Coop-sail hotswap/,
// D:\AC4-MAIN\src\main. Keep them identical (plain C ABI, only appended to).
//
// ASI exports (all optional):
//   int         __cdecl AC4Mods_PanelCount(void);
//   const char* __cdecl AC4Mods_PanelTitle(int index);
//   bool        __cdecl AC4Mods_DrawPanel(int index, const AC4ModsUi* ui);   // false: nothing drawn
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string.h>

#define AC4MODS_HOST_VERSION 1

struct AC4ModsUi
{
    uint32_t size;                       // sizeof(AC4ModsUi) of the host
    const char* imguiVersion;            // the host's IMGUI_VERSION
    void* context;                       // the host's ImGuiContext*
    void* (*alloc)(size_t, void*);       // the host's ImGui allocator
    void (*free)(void*, void*);
    void* allocUser;
    uint32_t sizeIO, sizeStyle, sizeVec2, sizeVec4, sizeDrawVert, sizeDrawIdx;   // layout check
};

// True when ZZ_AC4Mods.dll is loaded: Community Patches draws our panels; an ASI then opens no window of its own
// and listens to no panel key.
inline bool AC4Mods_Hosted()
{
    static int v = -1;
    if (v < 0)
    {
        HMODULE h = GetModuleHandleA("ZZ_AC4Mods.dll");
        v = (h && GetProcAddress(h, "AC4Mods_HostVersion")) ? 1 : 0;
    }
    return v == 1;
}

#ifdef IMGUI_VERSION
// Runs draw() in the host's ImGui context and gives ours back after it. Nothing is drawn if the layout differs.
template <class F> inline bool AC4Mods_InHost(const AC4ModsUi* ui, F draw)
{
    if (!ui || ui->size < sizeof(AC4ModsUi) || !ui->context || !ui->imguiVersion || strcmp(ui->imguiVersion, IMGUI_VERSION) != 0 ||
        ui->sizeIO != sizeof(ImGuiIO) || ui->sizeStyle != sizeof(ImGuiStyle) || ui->sizeVec2 != sizeof(ImVec2) ||
        ui->sizeVec4 != sizeof(ImVec4) || ui->sizeDrawVert != sizeof(ImDrawVert) || ui->sizeDrawIdx != sizeof(ImDrawIdx))
        return false;
    ImGuiContext* prev = ImGui::GetCurrentContext();
    ImGuiMemAllocFunc pa; ImGuiMemFreeFunc pf; void* pu;
    ImGui::GetAllocatorFunctions(&pa, &pf, &pu);
    ImGui::SetAllocatorFunctions(ui->alloc, ui->free, ui->allocUser);
    ImGui::SetCurrentContext((ImGuiContext*)ui->context);
    draw();
    ImGui::SetCurrentContext(prev);
    ImGui::SetAllocatorFunctions(pa, pf, pu);
    return true;
}
#endif
