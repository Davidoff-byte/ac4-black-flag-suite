// Oracle for the composite replacement: run the ORIGINAL DXBC (read from AC4BFSP.exe) and our composite.hlsl in
// Mode 0 on the same random inputs (WARP device), compare every pixel. PASS = max |diff| < 1e-5 on all channels.
// Build: tools\build_oracle.bat. Run: out\oracle_composite.exe <AC4BFSP.exe> <composite.hlsl>
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

static std::vector<char> ReadAll(const char* p) {
    FILE* f = nullptr; fopen_s(&f, p, "rb"); std::vector<char> b; if (!f) return b;
    fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); fread(b.data(), 1, b.size(), f); fclose(f); return b;
}
static size_t VaToOff(const std::vector<char>& d, uint32_t va) {
    auto* dos = (IMAGE_DOS_HEADER*)d.data(); auto* nt = (IMAGE_NT_HEADERS32*)(d.data() + dos->e_lfanew);
    auto* s = IMAGE_FIRST_SECTION(nt); uint32_t rva = va - nt->OptionalHeader.ImageBase;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++)
        if (rva >= s->VirtualAddress && rva < s->VirtualAddress + s->SizeOfRawData) return rva - s->VirtualAddress + s->PointerToRawData;
    return 0;
}
static float frand(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

static ID3D11Device* dev; static ID3D11DeviceContext* ctx;
static ID3D11ShaderResourceView* Tex(int w, int h, const std::vector<float>& rgba) {
    D3D11_TEXTURE2D_DESC td = {}; td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA sd = {rgba.data(), (UINT)(w * 16), 0};
    ID3D11Texture2D* t; dev->CreateTexture2D(&td, &sd, &t);
    ID3D11ShaderResourceView* v; dev->CreateShaderResourceView(t, nullptr, &v); t->Release(); return v;
}

int main(int argc, char** argv) {
    const bool postNeutral = argc > 3 && !strcmp(argv[3], "postneutral");
    if (argc < 3) { printf("usage: oracle_composite <AC4BFSP.exe> <composite.hlsl>\n"); return 2; }
    auto exe = ReadAll(argv[1]); auto src = ReadAll(argv[2]);
    if (exe.empty() || src.empty()) { printf("read failed\n"); return 2; }
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &fl, 1, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) { printf("no WARP\n"); return 2; }

    const char* vsSrc = "void main(uint id:SV_VertexID, out float4 p:SV_Position, out float2 uv:TEXCOORD0)"
                        "{ uv=float2((id<<1)&2, id&2); p=float4(uv*float2(2,-2)+float2(-1,1),0,1); }";
    ID3DBlob *vb = nullptr, *eb = nullptr;
    D3DCompile(vsSrc, strlen(vsSrc), "vs", nullptr, nullptr, "main", "vs_5_0", 0, 0, &vb, &eb);
    ID3D11VertexShader* vs; dev->CreateVertexShader(vb->GetBufferPointer(), vb->GetBufferSize(), nullptr, &vs);

    const int W = 128, H = 128;
    srand(12345);
    std::vector<float> fb(W * H * 4), cbx(W * H * 4);
    for (int i = 0; i < W * H; i++) for (int k = 0; k < 4; k++) { fb[i * 4 + k] = frand(0, 1.6f); cbx[i * 4 + k] = frand(0, 0.5f); }
    auto curve = [](int seed) { std::vector<float> v(256 * 4); srand(seed); float acc = 0;
        for (int i = 0; i < 256; i++) { acc += frand(0, 2.f / 256); for (int k = 0; k < 4; k++) v[i * 4 + k] = acc + 0.01f * k; } return v; };
    ID3D11ShaderResourceView* srv[8] = {};
    srv[0] = Tex(W, H, fb); srv[4] = Tex(W, H, cbx); srv[5] = Tex(256, 1, curve(1)); srv[6] = Tex(256, 1, curve(2)); srv[7] = Tex(256, 1, curve(3));
    D3D11_SAMPLER_DESC sd = {}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11SamplerState* smp; dev->CreateSamplerState(&sd, &smp);
    ID3D11SamplerState* smps[8] = {smp, smp, smp, smp, smp, smp, smp, smp};

    D3D11_TEXTURE2D_DESC rd = {}; rd.Width = W; rd.Height = H; rd.MipLevels = 1; rd.ArraySize = 1;
    rd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; rd.SampleDesc.Count = 1; rd.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D* rt; dev->CreateTexture2D(&rd, nullptr, &rt);
    ID3D11RenderTargetView* rtv; dev->CreateRenderTargetView(rt, nullptr, &rtv);
    rd.BindFlags = 0; rd.Usage = D3D11_USAGE_STAGING; rd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* stg; dev->CreateTexture2D(&rd, nullptr, &stg);
    D3D11_VIEWPORT vp = {0, 0, (float)W, (float)H, 0, 1};

    struct Case { uint32_t va; const char* comb; } cases[] = {{0x1EBD978, "1"}, {0x1EBEEF8, "0"}};
    int fails = 0;
    for (int filt = 0; filt < 2; filt++)
    for (auto& cs : cases) {
        float cb[186 * 4] = {};
        srand(99 + filt);
        for (int k = 0; k < 3; k++) { cb[128 * 4 + k] = frand(0.85f, 1.f); cb[129 * 4 + k] = frand(0, 0.03f); }
        ((uint32_t*)cb)[132 * 4] = filt ? 0xFFFFFFFFu : 0;
        cb[133 * 4] = 0.6f; for (int k = 0; k < 4; k++) cb[134 * 4 + k] = frand(0.3f, 1.f);
        for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) cb[(183 + r) * 4 + k] = (r == k ? 1.f : 0.f) + frand(-0.08f, 0.08f);
        D3D11_BUFFER_DESC bd = {}; bd.ByteWidth = sizeof(cb); bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        D3D11_SUBRESOURCE_DATA bs = {cb}; ID3D11Buffer* cbuf; dev->CreateBuffer(&bd, &bs, &cbuf);

        size_t off = VaToOff(exe, cs.va); uint32_t sz = *(uint32_t*)(exe.data() + off + 24);
        ID3D11PixelShader *po = nullptr, *pn = nullptr;
        HRESULT h1 = dev->CreatePixelShader(exe.data() + off, sz, nullptr, &po);
        D3D_SHADER_MACRO m[] = {{"HAS_COMBINE", cs.comb}, {"TM_Mode", "0"}, {"TM_Exposure", "0"}, {"TM_WhitePoint", "6"},
            {"TM_Contrast", "1"}, {"TM_Saturation", "1"}, {"TM_LutMix", "0"}, {"TM_ColourMix", "1"}, {"TM_Gamma", "2.2"},
            // arg 3 "postneutral": also compile the final-image extras path with every extra at its neutral value
            {postNeutral ? "TM_PostOn" : nullptr, "1"}, {"TM_BloomOn", "1"}, {nullptr, nullptr}};
        ID3DBlob* pb = nullptr; eb = nullptr;
        HRESULT h2 = D3DCompile(src.data(), src.size(), "composite.hlsl", m, nullptr, "main", "ps_5_0", 0, 0, &pb, &eb);
        if (FAILED(h1) || FAILED(h2)) { printf("shader setup failed %08X %08X %s\n", h1, h2, eb ? (char*)eb->GetBufferPointer() : ""); return 2; }
        dev->CreatePixelShader(pb->GetBufferPointer(), pb->GetBufferSize(), nullptr, &pn);

        std::vector<float> out[2];
        ID3D11PixelShader* ps[2] = {po, pn};
        for (int p = 0; p < 2; p++) {
            float clr[4] = {0, 0, 0, 0}; ctx->ClearRenderTargetView(rtv, clr);
            ctx->OMSetRenderTargets(1, &rtv, nullptr); ctx->RSSetViewports(1, &vp);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->IASetInputLayout(nullptr);
            ctx->VSSetShader(vs, nullptr, 0); ctx->PSSetShader(ps[p], nullptr, 0);
            ctx->PSSetShaderResources(0, 8, srv); ctx->PSSetSamplers(0, 8, smps); ctx->PSSetConstantBuffers(0, 1, &cbuf);
            ctx->Draw(3, 0);
            ctx->CopyResource(stg, rt);
            D3D11_MAPPED_SUBRESOURCE ms; ctx->Map(stg, 0, D3D11_MAP_READ, 0, &ms);
            out[p].resize(W * H * 4);
            for (int y = 0; y < H; y++) memcpy(&out[p][y * W * 4], (char*)ms.pData + y * ms.RowPitch, W * 16);
            ctx->Unmap(stg, 0);
        }
        float md = 0; double mean = 0;
        for (size_t i = 0; i < out[0].size(); i++) { float d = fabsf(out[0][i] - out[1][i]); if (d > md) md = d; mean += out[0][i]; }
        bool ok = md < 1e-5f;
        printf("%s VA %08X filter=%d: max|diff| %.6f (mean original %.4f) -> %s\n", ok ? "PASS" : "FAIL", cs.va, filt, md,
               mean / out[0].size(), ok ? "identical" : "DIFFERENT");
        if (!ok) fails++;
        po->Release(); pn->Release(); cbuf->Release();
    }
    printf(fails ? "ORACLE FAIL (%d)\n" : "ORACLE PASS\n", fails);
    return fails ? 1 : 0;
}
