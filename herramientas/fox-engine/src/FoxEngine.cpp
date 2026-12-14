// Findekae Studios · FOX ENGINE
#include <new>
// Efecto de sistema (APO) que se carga dentro de audiodg.exe: ganancia + limitador de picos.
// La ganancia se lee de HKLM\SOFTWARE\Findekae\FoxEngine\GainDb (0..24) y se aplica en vivo.
#include "apo_defs.h"
#include <math.h>
#include <string.h>

static volatile LONG g_refDll = 0;
static volatile LONG g_targetGainBits = 0x3F800000;   // 1.0f guardado como bits (lectura atómica)
static volatile LONG g_watcherStarted = 0;

static inline float bits2f(LONG b) { float f; memcpy(&f, &b, 4); return f; }
static inline LONG f2bits(float f) { LONG b; memcpy(&b, &f, 4); return b; }
static float db_to_lin(float db) { return powf(10.f, db / 20.f); }

static void load_gain() {
    DWORD v = 0, n = sizeof v;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, L"GainDb", RRF_RT_REG_DWORD, NULL, &v, &n) != ERROR_SUCCESS) v = 6;
    DWORD on = 1; n = sizeof on;
    RegGetValueW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, L"Enabled", RRF_RT_REG_DWORD, NULL, &on, &n);
    if (!on) v = 0;
    if ((LONG)v < 0) v = 0;
    if (v > 24) v = 24;
    float g = db_to_lin((float)v);
    InterlockedExchange(&g_targetGainBits, f2bits(g));
}

// Hilo no‑tiempo‑real: vigila el registro y actualiza la ganancia objetivo.
static DWORD WINAPI watcher(LPVOID) {
    HKEY k = NULL;
    HANDLE ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    for (;;) {
        load_gain();
        if (!k && RegOpenKeyExW(HKEY_LOCAL_MACHINE, FOX_REG_KEY, 0, KEY_NOTIFY | KEY_READ, &k) != ERROR_SUCCESS) {
            k = NULL; Sleep(2000); continue;
        }
        if (RegNotifyChangeKeyValue(k, FALSE, REG_NOTIFY_CHANGE_LAST_SET, ev, TRUE) != ERROR_SUCCESS) {
            RegCloseKey(k); k = NULL; Sleep(2000); continue;
        }
        WaitForSingleObject(ev, 5000);
    }
}

class FoxApo : public IAudioProcessingObject, public IAudioProcessingObjectRT,
               public IAudioProcessingObjectConfiguration, public IAudioSystemEffects2 {
    LONG ref = 1;
    BOOL locked = FALSE;
    UINT32 channels = 2;
    float rate = 48000.f;
    float gain = 1.f;        // ganancia suavizada
    float env = 1.f;         // reducción del limitador
    float relCoef = 0.f, smoothCoef = 0.f;
public:
    FoxApo() { InterlockedIncrement(&g_refDll); }
    virtual ~FoxApo() { InterlockedDecrement(&g_refDll); }

    // ---- IUnknown ----
    STDMETHODIMP QueryInterface(REFIID riid, void **pp) override {
        if (!pp) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IAudioProcessingObject_) *pp = static_cast<IAudioProcessingObject *>(this);
        else if (riid == IID_IAudioProcessingObjectRT_) *pp = static_cast<IAudioProcessingObjectRT *>(this);
        else if (riid == IID_IAudioProcessingObjectConfiguration_) *pp = static_cast<IAudioProcessingObjectConfiguration *>(this);
        else if (riid == IID_IAudioSystemEffects_ || riid == IID_IAudioSystemEffects2_) *pp = static_cast<IAudioSystemEffects2 *>(this);
        else { *pp = NULL; return E_NOINTERFACE; }
        AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref); }
    STDMETHODIMP_(ULONG) Release() override { LONG r = InterlockedDecrement(&ref); if (!r) delete this; return r; }

    // ---- IAudioProcessingObject ----
    STDMETHODIMP Reset() override { env = 1.f; return S_OK; }
    STDMETHODIMP GetLatency(HNSTIME *p) override { if (!p) return E_POINTER; *p = 0; return S_OK; }
    STDMETHODIMP GetRegistrationProperties(APO_REG_PROPERTIES **pp) override {
        if (!pp) return E_POINTER;
        APO_REG_PROPERTIES *r = (APO_REG_PROPERTIES *)CoTaskMemAlloc(sizeof(APO_REG_PROPERTIES));
        if (!r) return E_OUTOFMEMORY;
        ZeroMemory(r, sizeof *r);
        r->clsid = CLSID_FoxEngine;
        r->Flags = (APO_FLAG)(APO_FLAG_INPLACE | APO_FLAG_DEFAULT);
        wcscpy(r->szFriendlyName, L"Findekae Fox Engine");
        wcscpy(r->szCopyrightInfo, L"Findekae Studios");
        r->u32MajorVersion = 1;
        r->u32MinInputConnections = r->u32MaxInputConnections = 1;
        r->u32MinOutputConnections = r->u32MaxOutputConnections = 1;
        r->u32MaxInstances = 0xFFFFFFFF;
        r->u32NumAPOInterfaces = 1;
        r->iidAPOInterfaceList[0] = IID_IAudioProcessingObject_;
        *pp = r; return S_OK;
    }
    STDMETHODIMP Initialize(UINT32, BYTE *) override {
        if (InterlockedCompareExchange(&g_watcherStarted, 1, 0) == 0) {
            load_gain();
            HANDLE t = CreateThread(NULL, 0, watcher, NULL, 0, NULL);
            if (t) CloseHandle(t);
        }
        return S_OK;
    }
    HRESULT checkFormat(IAudioMediaType *opp, IAudioMediaType *req, IAudioMediaType **sup) {
        if (!req || !sup) return E_POINTER;
        *sup = NULL;
        UNCOMPRESSEDAUDIOFORMAT f;
        if (FAILED(req->GetUncompressedAudioFormat(&f))) return APOERR_FORMAT_NOT_SUPPORTED;
        if (f.guidFormatType != KSDATAFORMAT_SUBTYPE_IEEE_FLOAT_ || f.dwBytesPerSampleContainer != 4)
            return APOERR_FORMAT_NOT_SUPPORTED;
        if (opp) {
            UNCOMPRESSEDAUDIOFORMAT o;
            if (FAILED(opp->GetUncompressedAudioFormat(&o)) || o.dwSamplesPerFrame != f.dwSamplesPerFrame ||
                o.fFramesPerSecond != f.fFramesPerSecond) return APOERR_FORMAT_NOT_SUPPORTED;
        }
        req->AddRef(); *sup = req; return S_OK;
    }
    STDMETHODIMP IsInputFormatSupported(IAudioMediaType *o, IAudioMediaType *r, IAudioMediaType **s) override { return checkFormat(o, r, s); }
    STDMETHODIMP IsOutputFormatSupported(IAudioMediaType *o, IAudioMediaType *r, IAudioMediaType **s) override { return checkFormat(o, r, s); }
    STDMETHODIMP GetInputChannelCount(UINT32 *p) override { if (!p) return E_POINTER; *p = channels; return S_OK; }

    // ---- IAudioProcessingObjectConfiguration ----
    STDMETHODIMP LockForProcess(UINT32 nIn, APO_CONNECTION_DESCRIPTOR **in, UINT32 nOut, APO_CONNECTION_DESCRIPTOR **out) override {
        if (locked) return APOERR_ALREADY_LOCKED;
        if (nIn != 1 || nOut != 1 || !in || !out || !in[0] || !in[0]->pFormat) return E_INVALIDARG;
        UNCOMPRESSEDAUDIOFORMAT f;
        HRESULT hr = in[0]->pFormat->GetUncompressedAudioFormat(&f);
        if (FAILED(hr)) return hr;
        channels = f.dwSamplesPerFrame ? f.dwSamplesPerFrame : 2;
        rate = f.fFramesPerSecond > 0 ? f.fFramesPerSecond : 48000.f;
        relCoef = 1.f - expf(-1.f / (0.120f * rate));   // liberación del limitador: 120 ms
        smoothCoef = 1.f - expf(-1.f / (0.030f * rate)); // suavizado de ganancia: 30 ms
        gain = bits2f(g_targetGainBits);
        env = 1.f; locked = TRUE;
        return S_OK;
    }
    STDMETHODIMP UnlockForProcess() override { locked = FALSE; return S_OK; }

    // ---- IAudioProcessingObjectRT (tiempo real: sin memoria, sin bloqueos, sin E/S) ----
    STDMETHODIMP_(void) APOProcess(UINT32 nIn, APO_CONNECTION_PROPERTY **in, UINT32 nOut, APO_CONNECTION_PROPERTY **out) override {
        if (nIn < 1 || nOut < 1) return;
        APO_CONNECTION_PROPERTY *i = in[0], *o = out[0];
        float *src = (float *)i->pBuffer, *dst = (float *)o->pBuffer;
        UINT32 frames = i->u32ValidFrameCount;

        if (i->u32BufferFlags != BUFFER_VALID) {
            if (dst != src) memset(dst, 0, (size_t)frames * channels * sizeof(float));
            o->u32ValidFrameCount = frames;
            o->u32BufferFlags = BUFFER_SILENT;
            return;
        }
        const float target = bits2f(g_targetGainBits);
        const float ceiling = 0.966f;   // −0,3 dBFS

        for (UINT32 n = 0; n < frames; n++) {
            gain += (target - gain) * smoothCoef;
            float *s = src + (size_t)n * channels, *d = dst + (size_t)n * channels;
            float peak = 0.f;
            for (UINT32 c = 0; c < channels; c++) { float a = fabsf(s[c] * gain); if (a > peak) peak = a; }
            float want = peak > ceiling ? ceiling / peak : 1.f;
            if (want < env) env = want;                 // ataque instantáneo
            else env += (1.f - env) * relCoef;          // liberación suave
            float g = gain * env;
            for (UINT32 c = 0; c < channels; c++) {
                float x = s[c] * g;
                if (x > 1.f) x = 1.f; else if (x < -1.f) x = -1.f;   // red de seguridad
                d[c] = x;
            }
        }
        o->u32ValidFrameCount = frames;
        o->u32BufferFlags = BUFFER_VALID;
    }
    STDMETHODIMP_(UINT32) CalcInputFrames(UINT32 n) override { return n; }
    STDMETHODIMP_(UINT32) CalcOutputFrames(UINT32 n) override { return n; }

    // ---- IAudioSystemEffects2 ----
    STDMETHODIMP GetEffectsList(LPGUID *pp, UINT *pc, HANDLE) override {
        if (!pp || !pc) return E_POINTER;
        *pp = NULL; *pc = 0; return S_OK;
    }
};

class Factory : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void **pp) override {
        if (riid == IID_IUnknown || riid == IID_IClassFactory) { *pp = this; return S_OK; }
        *pp = NULL; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP CreateInstance(IUnknown *outer, REFIID riid, void **pp) override {
        if (outer) return CLASS_E_NOAGGREGATION;
        FoxApo *a = new (std::nothrow) FoxApo();
        if (!a) return E_OUTOFMEMORY;
        HRESULT hr = a->QueryInterface(riid, pp);
        a->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL) override { return S_OK; }
};
static Factory g_factory;

extern "C" __declspec(dllexport) HRESULT STDAPICALLTYPE DllGetClassObject(REFCLSID clsid, REFIID riid, void **pp) {
    if (clsid != CLSID_FoxEngine) return CLASS_E_CLASSNOTAVAILABLE;
    return g_factory.QueryInterface(riid, pp);
}
// El hilo vigilante vive mientras audiodg exista: nunca descargar.
extern "C" __declspec(dllexport) HRESULT STDAPICALLTYPE DllCanUnloadNow() { return S_FALSE; }
