p='hud.cpp'; s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert a in s, a[:60]; s=s.replace(a,b,1)
rep('static void SafeOnPresent(','''// test aid: if plugins\\AC4Healing.grab exists, the next frame (after the HUD) is saved to plugins\\AC4Healing_shot.bmp (half size)
static void Grab(IDXGISwapChain* sc) {
    static DWORD lastCheck = 0; const DWORD now = GetTickCount();
    if (now - lastCheck < 500) return; lastCheck = now;
    char dir[MAX_PATH]; HMODULE me = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&Grab, &me);
    GetModuleFileNameA(me, dir, MAX_PATH); if (char* e = strrchr(dir, '\\\\')) e[1] = 0;
    char flag[MAX_PATH], out[MAX_PATH]; wsprintfA(flag, "%sAC4Healing.grab", dir); wsprintfA(out, "%sAC4Healing_shot.bmp", dir);
    if (GetFileAttributesA(flag) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileA(flag);
    ID3D11Texture2D *bb = nullptr, *st = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return;
    D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d);
    D3D11_TEXTURE2D_DESC sd = d; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0;
    sd.SampleDesc.Count = 1; sd.SampleDesc.Quality = 0; sd.MipLevels = 1; sd.ArraySize = 1;
    if (SUCCEEDED(g_dev->CreateTexture2D(&sd, nullptr, &st)) && st) {
        if (d.SampleDesc.Count > 1) g_ctx->ResolveSubresource(st, 0, bb, 0, d.Format); else g_ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            const int w = (int)d.Width / 2, h = (int)d.Height / 2, row = (w * 3 + 3) & ~3;
            const bool bgra = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            uint8_t* px = (uint8_t*)malloc((size_t)row * h);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const uint8_t* s4 = (const uint8_t*)m.pData + (size_t)(y * 2) * m.RowPitch + (size_t)(x * 2) * 4;
                uint8_t* o = px + (size_t)(h - 1 - y) * row + x * 3;
                if (bgra) { o[0] = s4[0]; o[1] = s4[1]; o[2] = s4[2]; } else { o[0] = s4[2]; o[1] = s4[1]; o[2] = s4[0]; }
            }
            g_ctx->Unmap(st, 0);
            BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{};
            ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 24; ih.biSizeImage = row * h;
            fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + ih.biSizeImage;
            HANDLE f = CreateFileA(out, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(f, &fh, sizeof fh, &wr, 0); WriteFile(f, &ih, sizeof ih, &wr, 0); WriteFile(f, px, ih.biSizeImage, &wr, 0); CloseHandle(f); }
            free(px); Log("hud: frame saved %dx%d (format %d)", w, h, (int)d.Format);
        }
        st->Release();
    }
    bb->Release();
}
static void SafeOnPresent(''')
rep('    rtv->Release();\n}','    rtv->Release();\n    Grab(sc);\n}')
s=s.replace('#include <string.h>','#include <string.h>\n#include <stdlib.h>',1)
open(p,'w',encoding='utf-8').write(s)
