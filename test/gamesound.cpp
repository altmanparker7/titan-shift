// Records the sound of ONE process (the game) with Windows' process loopback: gamesound <pid> <seconds> <out.wav>. Nothing of any other program gets into it.
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <wrl/implements.h>
#include <stdio.h>
#include <vector>
using namespace Microsoft::WRL;
struct Done : RuntimeClass<RuntimeClassFlags<ClassicCom>, FtmBase, IActivateAudioInterfaceCompletionHandler> { HANDLE e = CreateEventA(0, 0, 0, 0); STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(e); return S_OK; } };
int main(int n, char** a) {
    if (n < 4) return 1; CoInitializeEx(nullptr, COINIT_MULTITHREADED); AUDIOCLIENT_ACTIVATION_PARAMS p = {}; p.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK; p.ProcessLoopbackParams.TargetProcessId = atoi(a[1]); p.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT v = {}; v.vt = VT_BLOB; v.blob.cbSize = sizeof(p); v.blob.pBlobData = (BYTE*)&p; auto d = Make<Done>(); ComPtr<IActivateAudioInterfaceAsyncOperation> op; HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, d.Get(), &op); if (FAILED(hr)) { printf("activate %08lx\n", hr); return 2; }
    WaitForSingleObject(d->e, 5000); HRESULT h2 = E_FAIL; ComPtr<IUnknown> u; op->GetActivateResult(&h2, &u); ComPtr<IAudioClient> c; if (FAILED(h2) || FAILED(u.As(&c))) { printf("client %08lx\n", h2); return 3; }
    WAVEFORMATEX f = {}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = 48000; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = 192000; HANDLE e = CreateEventA(0, 0, 0, 0);
    hr = c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 2000000, 0, &f, nullptr); if (FAILED(hr)) { printf("init %08lx\n", hr); return 4; } c->SetEventHandle(e); ComPtr<IAudioCaptureClient> cc; c->GetService(IID_PPV_ARGS(&cc)); c->Start();
    std::vector<BYTE> o; const DWORD t0 = GetTickCount(), T = (DWORD)(atof(a[3 - 1]) * 1000); int gaps = 0;
    while (GetTickCount() - t0 < T) { WaitForSingleObject(e, 100); UINT32 k = 0; while (SUCCEEDED(cc->GetNextPacketSize(&k)) && k) { BYTE* b; UINT32 m; DWORD fl; if (FAILED(cc->GetBuffer(&b, &m, &fl, nullptr, nullptr))) break; if (fl & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) gaps++; if (fl & AUDCLNT_BUFFERFLAGS_SILENT) o.insert(o.end(), m * 4, 0); else o.insert(o.end(), b, b + m * 4); cc->ReleaseBuffer(m); } }
    c->Stop(); FILE* w = nullptr; fopen_s(&w, a[3], "wb"); if (!w) return 5; const DWORD sz = (DWORD)o.size(), r = sz + 36, fs = 16; fwrite("RIFF", 1, 4, w); fwrite(&r, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w); fwrite(&fs, 4, 1, w); fwrite(&f, 16, 1, w); fwrite("data", 1, 4, w); fwrite(&sz, 4, 1, w); fwrite(o.data(), 1, sz, w); fclose(w); printf("%.2f s, %d gaps reported\n", sz / 192000.0, gaps); return 0;
}
