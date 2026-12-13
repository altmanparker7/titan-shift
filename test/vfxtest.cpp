// Draws the transformation light (vfx.inc) outside the game: a picture as background, a made-up camera, chosen moments. vfxtest <background 1920x1080 BGRA raw> <out prefix> <type> <body 0|1> <nuke 0|1> <times...>
#include <windows.h>
#include <dxgi1_4.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>
static void Log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }
#include "../src/vfx.inc"
static double g_tt = 100.0; static double TestClock() { return g_tt; }
static void Cam(float* b, V3 eye, V3 at, float fov) {
    memset(b, 0, 0x140); const V3 f = VNorm(at - eye), r = VNorm(VCross({ 0, 1, 0 }, f)), u = VCross(f, r); float* v = b + 12; const V3 ax[3] = { r, u, f }; for (int c = 0; c < 3; c++) { v[c] = ax[c].x; v[4 + c] = ax[c].y; v[8 + c] = ax[c].z; v[12 + c] = -VDot(eye, ax[c]); } v[15] = 1;
    float* P = b + 0xb0 / 4; const float k = 1.f / tanf(fov * 0.00872665f); P[0] = k * 9.f / 16.f; P[5] = k; P[10] = 1.f; P[11] = 1.f; P[14] = -10.f; float* M = b + 0xf0 / 4; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) for (int m = 0; m < 4; m++) M[i * 4 + j] += v[i * 4 + m] * P[m * 4 + j];
    memcpy(b, &eye, 12); memcpy(b + 4, &at, 12);
}
int main(int n, char** a) {
    if (n < 7) return 1; const UINT W = 1920, H = 1080; const int type = atoi(a[3]), body = atoi(a[4]), nuke = atoi(a[5]); std::vector<uint8_t> bg(W * H * 4); FILE* f = nullptr; fopen_s(&f, a[1], "rb"); if (!f) return 2; fread(bg.data(), 1, bg.size(), f); fclose(f);
    ID3D12Debug* dbg = nullptr; const bool layer = SUCCEEDED(D3D12GetDebugInterface(__uuidof(ID3D12Debug), (void**)&dbg)); if (layer) dbg->EnableDebugLayer(); ID3D12Device* d = nullptr; if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), (void**)&d))) return 3;
    ID3D12InfoQueue* iq = nullptr; d->QueryInterface(__uuidof(ID3D12InfoQueue), (void**)&iq); D3D12_COMMAND_QUEUE_DESC qd = {}; ID3D12CommandQueue* q = nullptr; d->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), (void**)&q);
    D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; D3D12_RESOURCE_DESC rd = {}; rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; rd.Width = W; rd.Height = H; rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; rd.SampleDesc.Count = 1; rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET; ID3D12Resource* bb = nullptr; d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PRESENT, nullptr, __uuidof(ID3D12Resource), (void**)&bb);
    const UINT pitch = W * 4; D3D12_RESOURCE_DESC bd = {}; bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; bd.Width = pitch * H; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1; bd.SampleDesc.Count = 1; bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; ID3D12Resource *up = nullptr, *rb = nullptr; hp.Type = D3D12_HEAP_TYPE_UPLOAD; d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), (void**)&up); hp.Type = D3D12_HEAP_TYPE_READBACK; d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), (void**)&rb);
    void* m; up->Map(0, nullptr, &m); memcpy(m, bg.data(), bg.size()); up->Unmap(0, nullptr); ID3D12CommandAllocator* al; ID3D12GraphicsCommandList* c; d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void**)&al); d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, al, nullptr, __uuidof(ID3D12GraphicsCommandList), (void**)&c); c->Close(); ID3D12Fence* fe; d->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), (void**)&fe); UINT64 fv = 0; HANDLE ev = CreateEventA(nullptr, 0, 0, nullptr);
    auto Run = [&]() { c->Close(); ID3D12CommandList* l[1] = { c }; q->ExecuteCommandLists(1, l); q->Signal(fe, ++fv); fe->SetEventOnCompletion(fv, ev); WaitForSingleObject(ev, 5000); };
    auto Copy = [&](bool in) { al->Reset(); c->Reset(al, nullptr); const D3D12_RESOURCE_STATES s = in ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COPY_SOURCE; D3D12_RESOURCE_BARRIER b = VBar(bb, D3D12_RESOURCE_STATE_PRESENT, s); c->ResourceBarrier(1, &b); D3D12_TEXTURE_COPY_LOCATION t = {}, e = {}; t.pResource = bb; t.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; e.pResource = in ? up : rb; e.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; e.PlacedFootprint.Footprint = { DXGI_FORMAT_B8G8R8A8_UNORM, W, H, 1, pitch }; c->CopyTextureRegion(in ? &t : &e, 0, 0, 0, in ? &e : &t, nullptr); b = VBar(bb, s, D3D12_RESOURCE_STATE_PRESENT); c->ResourceBarrier(1, &b); Run(); };
    g_vfxClock = &TestClock; const float tall = type == 700 ? 6100.f : 1500.f; float block[0x140 / 4], pos[3] = { 120000.f, 10000.f, 450000.f }; const V3 p = { pos[0], pos[1], pos[2] };
    if (!body) Cam(block, p + V3{ 120.f, 45.f, -940.f }, p + V3{ 0, 165.f, 0 }, 50.f); else if (nuke != 1) Cam(block, p + V3{ 0, tall * 0.92f, -tall * 2.02f }, p + V3{ 0, tall * 0.62f, 0 }, 50.f); else Cam(block, p + V3{ tall * 0.5f, tall * 0.12f, -tall * 4.7f }, p + V3{ 0, tall * 1.02f, 0 }, 50.f);
    LARGE_INTEGER qf; QueryPerformanceFrequency(&qf); const float lead = 1.75f;
    for (int i = 6; i < n; i++) {                                 // times from the start of the light; the white flash begins at `lead`, the Titan stands there 0.4 s later
        const float t = (float)atof(a[i]); g_tt = 100.0; VfxCam(block, pos); VfxGo(1, tall, type); g_vfxSeed = 777767777u; if (body) { g_tt += lead; VfxGo(2, tall, type); g_tt += 0.4; VfxGo(3, tall, type); g_vfxNuke = nuke; } else if (t > lead) { g_tt += lead; VfxGo(2, tall, type); } g_tt = 100.0 + t;
        Copy(true); LARGE_INTEGER q0, q1; QueryPerformanceCounter(&q0); VfxDraw(d, q, bb); QueryPerformanceCounter(&q1); Copy(false); const double cpu = (q1.QuadPart - q0.QuadPart) * 1000.0 / qf.QuadPart; QueryPerformanceCounter(&q0); VfxDraw(d, q, bb); q->Signal(fe, ++fv); fe->SetEventOnCompletion(fv, ev); WaitForSingleObject(ev, 5000); QueryPerformanceCounter(&q1);
        rb->Map(0, nullptr, &m); char nm[300]; sprintf_s(nm, "%s%05d.raw", a[2], (int)(t * 1000.f + 0.5f)); fopen_s(&f, nm, "wb"); fwrite(m, 1, pitch * H, f); fclose(f); rb->Unmap(0, nullptr); printf("t %.2f: %zu vertices, cpu %.2f ms, cpu+gpu %.2f ms\n", t, g_vv.size(), cpu, (q1.QuadPart - q0.QuadPart) * 1000.0 / qf.QuadPart);
    }
    VfxFree(); int bad = 0; if (iq) for (UINT64 i = 0; i < iq->GetNumStoredMessages(); i++) { SIZE_T z = 0; iq->GetMessage(i, nullptr, &z); std::vector<char> b(z); D3D12_MESSAGE* ms = (D3D12_MESSAGE*)b.data(); iq->GetMessage(i, ms, &z); if (ms->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) { if (++bad <= 8) printf("D3D12: %s\n", ms->pDescription); } } printf("debug layer %s, %d errors/warnings, device %08lx\n", iq ? "on" : "not installed", bad, (long)d->GetDeviceRemovedReason()); return 0;
}
