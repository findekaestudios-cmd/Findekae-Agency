// Definiciones mínimas de la API de APO de Windows (audioenginebaseapo.h no existe en MinGW).
#pragma once
#include <windows.h>
#include <objbase.h>
#include <mmreg.h>

typedef LONGLONG HNSTIME;

typedef enum { APO_CONNECTION_BUFFER_TYPE_ALLOCATED = 0, APO_CONNECTION_BUFFER_TYPE_EXTERNAL = 1,
               APO_CONNECTION_BUFFER_TYPE_DEPENDANT = 2 } APO_CONNECTION_BUFFER_TYPE;
typedef enum { BUFFER_INVALID = 0, BUFFER_VALID = 1, BUFFER_SILENT = 2 } APO_BUFFER_FLAGS;
typedef enum { APO_FLAG_NONE = 0, APO_FLAG_INPLACE = 1, APO_FLAG_SAMPLESPERFRAME_MUST_MATCH = 2,
               APO_FLAG_FRAMESPERSECOND_MUST_MATCH = 4, APO_FLAG_BITSPERSAMPLE_MUST_MATCH = 8,
               APO_FLAG_DEFAULT = 14 } APO_FLAG;

typedef struct {
    GUID  guidFormatType;
    DWORD dwSamplesPerFrame;
    DWORD dwBytesPerSampleContainer;
    DWORD dwValidBitsPerSample;
    FLOAT fFramesPerSecond;
    DWORD dwChannelMask;
} UNCOMPRESSEDAUDIOFORMAT;

struct IAudioMediaType : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL *p) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType *p, DWORD *flags) = 0;
    virtual const WAVEFORMATEX *STDMETHODCALLTYPE GetAudioFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UNCOMPRESSEDAUDIOFORMAT *p) = 0;
};

typedef struct {
    APO_CONNECTION_BUFFER_TYPE Type;
    UINT_PTR pBuffer;
    UINT32 u32MaxFrameCount;
    IAudioMediaType *pFormat;
    UINT32 u32Signature;
} APO_CONNECTION_DESCRIPTOR;

typedef struct {
    UINT_PTR pBuffer;
    UINT32 u32ValidFrameCount;
    APO_BUFFER_FLAGS u32BufferFlags;
    UINT32 u32Signature;
} APO_CONNECTION_PROPERTY;

typedef struct {
    CLSID clsid;
    APO_FLAG Flags;
    WCHAR szFriendlyName[256];
    WCHAR szCopyrightInfo[256];
    UINT32 u32MajorVersion, u32MinorVersion;
    UINT32 u32MinInputConnections, u32MaxInputConnections;
    UINT32 u32MinOutputConnections, u32MaxOutputConnections;
    UINT32 u32MaxInstances;
    UINT32 u32NumAPOInterfaces;
    IID iidAPOInterfaceList[1];
} APO_REG_PROPERTIES;

struct IAudioProcessingObject : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetLatency(HNSTIME *p) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRegistrationProperties(APO_REG_PROPERTIES **pp) = 0;
    virtual HRESULT STDMETHODCALLTYPE Initialize(UINT32 cb, BYTE *data) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsInputFormatSupported(IAudioMediaType *opp, IAudioMediaType *req, IAudioMediaType **sup) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(IAudioMediaType *opp, IAudioMediaType *req, IAudioMediaType **sup) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetInputChannelCount(UINT32 *p) = 0;
};

struct IAudioProcessingObjectRT : public IUnknown {
    virtual void STDMETHODCALLTYPE APOProcess(UINT32 nIn, APO_CONNECTION_PROPERTY **in,
                                              UINT32 nOut, APO_CONNECTION_PROPERTY **out) = 0;
    virtual UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 n) = 0;
    virtual UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 n) = 0;
};

struct IAudioProcessingObjectConfiguration : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 nIn, APO_CONNECTION_DESCRIPTOR **in,
                                                     UINT32 nOut, APO_CONNECTION_DESCRIPTOR **out) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnlockForProcess() = 0;
};

struct IAudioSystemEffects : public IUnknown {};
struct IAudioSystemEffects2 : public IAudioSystemEffects {
    virtual HRESULT STDMETHODCALLTYPE GetEffectsList(LPGUID *ppList, UINT *pCount, HANDLE ev) = 0;
};

static const IID IID_IAudioProcessingObject_ = {0xFD7F2B29,0x24D0,0x4b5c,{0xB1,0x77,0x59,0x2C,0x39,0xF9,0xCA,0x10}};
static const IID IID_IAudioProcessingObjectRT_ = {0x9E1D6A6D,0xDDBC,0x4E95,{0xA4,0xC7,0xAD,0x64,0xBA,0x37,0x84,0x6C}};
static const IID IID_IAudioProcessingObjectConfiguration_ = {0x0E5ED805,0xABA6,0x49c3,{0x8F,0x9A,0x2B,0x8C,0x88,0x9C,0x4F,0xA8}};
static const IID IID_IAudioSystemEffects_ = {0x5FA00F27,0xADD6,0x499a,{0x8A,0x9D,0x6B,0x98,0x52,0x1F,0xA7,0x5B}};
static const IID IID_IAudioSystemEffects2_ = {0xBAFE99D2,0x7436,0x44CE,{0x9E,0x0E,0x4D,0x89,0xAF,0xBF,0xFF,0x56}};
static const GUID KSDATAFORMAT_SUBTYPE_IEEE_FLOAT_ = {0x00000003,0x0000,0x0010,{0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};

#define APOERR_FORMAT_NOT_SUPPORTED ((HRESULT)0x887D0003L)
#define APOERR_ALREADY_LOCKED       ((HRESULT)0x887D0004L)

// {F0C5E1A7-3D2B-4F6E-9A1C-7E4D5B8A2F01}  CLSID de Fox Engine
static const CLSID CLSID_FoxEngine = {0xF0C5E1A7,0x3D2B,0x4F6E,{0x9A,0x1C,0x7E,0x4D,0x5B,0x8A,0x2F,0x01}};
#define FOX_CLSID_STR  L"{F0C5E1A7-3D2B-4F6E-9A1C-7E4D5B8A2F01}"
#define FOX_REG_KEY    L"SOFTWARE\\Findekae\\FoxEngine"
