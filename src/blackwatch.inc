// A scene takes over: a cutscene, a respawn, the end of a mission or a new one. The game fades the screen to black for it, and then waits for the Scout; while he is
// frozen for the Titan form it waits for good and the screen stays black. So while the player is a Titan, 24 points of the finished picture are read ten times a second
// (copied by the graphics card and looked at on a later frame, so nothing ever waits), and when all of them have been black for 0.3 s he is changed back at once.
// Loading and scene game modes do the same (PoolTickHook). The change back itself runs on the worker thread.
struct BwRes { ID3D12Device* dev; ID3D12CommandAllocator* al; ID3D12GraphicsCommandList* cl; ID3D12Fence* fence; ID3D12Resource* rb; UINT64 val; UINT w, h; DXGI_FORMAT fmt; bool pending; };
static BwRes g_bw = {};
static const int kBwN = 24;                                  // 6 across, 4 down, away from the corners (the loading spinner) and from the black bars of the arrival

static void BwFree() {
    if (g_bw.rb) g_bw.rb->Release(); if (g_bw.fence) g_bw.fence->Release(); if (g_bw.cl) g_bw.cl->Release(); if (g_bw.al) g_bw.al->Release(); if (g_bw.dev) g_bw.dev->Release();
    g_bw = BwRes{};
}
static bool BwDark(const uint8_t* px, DXGI_FORMAT fmt) {
    switch (fmt) {
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
        return px[0] <= 3 && px[1] <= 3 && px[2] <= 3;
    case DXGI_FORMAT_R10G10B10A2_UNORM: { const uint32_t v = *(const uint32_t*)px; return (v & 1023) <= 12 && ((v >> 10) & 1023) <= 12 && ((v >> 20) & 1023) <= 12; }
    case DXGI_FORMAT_R16G16B16A16_FLOAT: { const uint16_t* q = (const uint16_t*)px; return HalfToFloat(q[0]) <= 0.002f && HalfToFloat(q[1]) <= 0.002f && HalfToFloat(q[2]) <= 0.002f; }
    default: return false;                                   // a format this cannot read never counts as black
    }
}
static bool BwCopy(IDXGISwapChain* sc) {
    ID3D12CommandQueue* q = PresentQueue(sc); if (!q) return false;            // only ever on the queue that presents the picture
    IDXGISwapChain3* sc3 = nullptr; if (FAILED(sc->QueryInterface(__uuidof(IDXGISwapChain3), (void**)&sc3))) return false;
    ID3D12Resource* bb = nullptr; const HRESULT got = sc3->GetBuffer(sc3->GetCurrentBackBufferIndex(), __uuidof(ID3D12Resource), (void**)&bb); sc3->Release();
    if (FAILED(got) || !bb) return false;
    const D3D12_RESOURCE_DESC d = bb->GetDesc(); ID3D12Device* dev = nullptr; bb->GetDevice(__uuidof(ID3D12Device), (void**)&dev);
    if (!dev || d.Width < 16 || d.Height < 16 || d.SampleDesc.Count != 1) { if (dev) dev->Release(); bb->Release(); return false; }
    if (g_bw.dev != dev || g_bw.w != (UINT)d.Width || g_bw.h != d.Height || g_bw.fmt != d.Format) {
        BwFree(); g_bw.dev = dev; dev->AddRef(); g_bw.w = (UINT)d.Width; g_bw.h = d.Height; g_bw.fmt = d.Format;
        D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC bd = {}; bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; bd.Width = kBwN * 512; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1; bd.SampleDesc.Count = 1; bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        const bool ok = SUCCEEDED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), (void**)&g_bw.rb))
            && SUCCEEDED(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void**)&g_bw.al))
            && SUCCEEDED(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_bw.al, nullptr, __uuidof(ID3D12GraphicsCommandList), (void**)&g_bw.cl))
            && SUCCEEDED(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), (void**)&g_bw.fence));
        if (ok) g_bw.cl->Close(); else { BwFree(); dev->Release(); bb->Release(); return false; }
        Log("scene watch: ready (%ux%u, format %d)", g_bw.w, g_bw.h, (int)g_bw.fmt);
    }
    dev->Release();
    g_bw.al->Reset(); g_bw.cl->Reset(g_bw.al, nullptr);
    D3D12_RESOURCE_BARRIER b = {}; b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = bb; b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT; b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    g_bw.cl->ResourceBarrier(1, &b);
    for (int i = 0; i < kBwN; i++) {
        const UINT x = (UINT)((0.20f + 0.12f * (i % 6)) * g_bw.w), y = (UINT)((0.25f + 0.15f * (i / 6)) * g_bw.h);
        D3D12_TEXTURE_COPY_LOCATION dst = {}, src = {};
        dst.pResource = g_bw.rb; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; dst.PlacedFootprint.Offset = (UINT64)i * 512; dst.PlacedFootprint.Footprint = { g_bw.fmt, 1, 1, 1, 256 };
        src.pResource = bb; src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; const D3D12_BOX box = { x, y, 0, x + 1, y + 1, 1 };
        g_bw.cl->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
    }
    std::swap(b.Transition.StateBefore, b.Transition.StateAfter);
    g_bw.cl->ResourceBarrier(1, &b);
    bool sent = false;
    if (SUCCEEDED(g_bw.cl->Close())) { ID3D12CommandList* lists[1] = { g_bw.cl }; q->ExecuteCommandLists(1, lists); sent = SUCCEEDED(q->Signal(g_bw.fence, ++g_bw.val)); }
    bb->Release();
    return sent;
}
static void BlackWatch(IDXGISwapChain* sc) {
    static DWORD next = 0, since = 0; static int faults = 0;
    if (!g_transformed || faults > 3) { since = 0; return; }
    const DWORD now = GetTickCount(); if ((int)(now - next) < 0) return; next = now + 100;
    __try {
        DXGI_SWAP_CHAIN_DESC sd = {}; if (FAILED(sc->GetDesc(&sd)) || (g_gameWnd && sd.OutputWindow != g_gameWnd)) return;
        if (g_bw.pending) {
            if (g_bw.fence->GetCompletedValue() < g_bw.val) return;
            g_bw.pending = false; void* mp = nullptr; const D3D12_RANGE rr = { 0, kBwN * 512 };
            if (SUCCEEDED(g_bw.rb->Map(0, &rr, &mp)) && mp) {
                bool dark = true; for (int i = 0; i < kBwN && dark; i++) dark = BwDark((const uint8_t*)mp + i * 512, g_bw.fmt);
                const D3D12_RANGE none = { 0, 0 }; g_bw.rb->Unmap(0, &none);
                if (!dark) since = 0; else if (!since) since = now | 1; else if (now - since >= 300) { since = 0; InterlockedExchange(&g_sceneCut, 1); }
            }
        }
        if (BwCopy(sc)) g_bw.pending = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { faults++; since = 0; }
}
