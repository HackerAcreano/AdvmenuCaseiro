/*
 * This file is part of the Advance project.
 *
 * Copyright (C) 1999, 2000, 2001, 2002, 2003, 2004, 2005 Andrea Mazzoleni
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "portable.h"
#include "text.h"
#include "common.h"
#include "play.h"
#include "advance.h"
#include "scraper.h"
#include <list>
#include <vector>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <set>
#include <deque>
#include <cmath>
#include <cstdio>
#include <cstdarg>

#ifndef _WINDOWS_
#include <windows.h>
#endif
#include <objidl.h>   // NOVO: IStream (GDI+ a partir da memoria)
#include <mmsystem.h>

using namespace std;

static bool g_video_loop = true;

// =============================================================================
// GDI+ (JPG/GIF/BMP/TIFF)
// =============================================================================
typedef INT GpStatus;
#define GpOk 0
typedef void GpImage;
typedef void GpBitmap;

struct GdiplusStartupInput_t {
    UINT32 GdiplusVersion;
    void*  DebugEventCallback;
    BOOL   SuppressBackgroundThread;
    BOOL   SuppressExternalCodecs;
};
struct GpRect_t { INT X; INT Y; INT Width; INT Height; };
struct GpBitmapData_t {
    UINT Width; UINT Height; INT Stride; INT PixelFormat; BYTE* Scan0; UINT_PTR Reserved;
};
#define GP_PIXELFORMAT_32BPP_ARGB 0x0026200A
#define GP_IMAGE_LOCKMODE_READ    0x0001

typedef GpStatus (WINAPI *pfnGdiplusStartup)(ULONG_PTR*, const GdiplusStartupInput_t*, void*);
typedef GpStatus (WINAPI *pfnGdiplusShutdown)(ULONG_PTR);
typedef GpStatus (WINAPI *pfnGdipCreateBitmapFromFile)(const WCHAR*, GpBitmap**);
typedef GpStatus (WINAPI *pfnGdipDisposeImage)(GpImage*);
typedef GpStatus (WINAPI *pfnGdipGetImageWidth)(GpImage*, UINT*);
typedef GpStatus (WINAPI *pfnGdipGetImageHeight)(GpImage*, UINT*);
typedef GpStatus (WINAPI *pfnGdipBitmapLockBits)(GpBitmap*, const GpRect_t*, UINT, INT, GpBitmapData_t*);
typedef GpStatus (WINAPI *pfnGdipBitmapUnlockBits)(GpBitmap*, GpBitmapData_t*);

static HMODULE g_gdipModule = 0;
static ULONG_PTR g_gdipToken = 0;
static pfnGdiplusStartup           pGdiplusStartup           = 0;
static pfnGdiplusShutdown          pGdiplusShutdown          = 0;
static pfnGdipCreateBitmapFromFile pGdipCreateBitmapFromFile = 0;
static pfnGdipDisposeImage         pGdipDisposeImage         = 0;
static pfnGdipGetImageWidth        pGdipGetImageWidth        = 0;
static pfnGdipGetImageHeight       pGdipGetImageHeight       = 0;
static pfnGdipBitmapLockBits       pGdipBitmapLockBits       = 0;
static pfnGdipBitmapUnlockBits     pGdipBitmapUnlockBits     = 0;

static bool ensure_gdiplus()
{
    static bool inited = false;
    if (inited) return true;
    g_gdipModule = LoadLibraryA("gdiplus.dll");
    if (!g_gdipModule) return false;
    pGdiplusStartup           = (pfnGdiplusStartup)          GetProcAddress(g_gdipModule, "GdiplusStartup");
    pGdiplusShutdown          = (pfnGdiplusShutdown)         GetProcAddress(g_gdipModule, "GdiplusShutdown");
    pGdipCreateBitmapFromFile = (pfnGdipCreateBitmapFromFile)GetProcAddress(g_gdipModule, "GdipCreateBitmapFromFile");
    pGdipDisposeImage         = (pfnGdipDisposeImage)        GetProcAddress(g_gdipModule, "GdipDisposeImage");
    pGdipGetImageWidth        = (pfnGdipGetImageWidth)       GetProcAddress(g_gdipModule, "GdipGetImageWidth");
    pGdipGetImageHeight       = (pfnGdipGetImageHeight)      GetProcAddress(g_gdipModule, "GdipGetImageHeight");
    pGdipBitmapLockBits       = (pfnGdipBitmapLockBits)      GetProcAddress(g_gdipModule, "GdipBitmapLockBits");
    pGdipBitmapUnlockBits     = (pfnGdipBitmapUnlockBits)    GetProcAddress(g_gdipModule, "GdipBitmapUnlockBits");
    if (!pGdiplusStartup || !pGdipCreateBitmapFromFile ||
        !pGdipDisposeImage || !pGdipGetImageWidth || !pGdipGetImageHeight ||
        !pGdipBitmapLockBits || !pGdipBitmapUnlockBits) {
        FreeLibrary(g_gdipModule); g_gdipModule = 0; return false;
    }
    GdiplusStartupInput_t in; memset(&in, 0, sizeof(in));
    in.GdiplusVersion = 1;
    if (pGdiplusStartup(&g_gdipToken, &in, 0) != GpOk) {
        FreeLibrary(g_gdipModule); g_gdipModule = 0; return false;
    }
    inited = true;
    return true;
}

// Converte um GpBitmap ja criado em adv_bitmap RGBA (4 bytes/pixel).
// NAO libera o bitmap recebido.
static adv_bitmap* gdip_bitmap_to_adv(GpBitmap* bmp)
{
    UINT w = 0, h = 0;
    if (pGdipGetImageWidth((GpImage*)bmp, &w)  != GpOk ||
        pGdipGetImageHeight((GpImage*)bmp, &h) != GpOk || w == 0 || h == 0)
        return 0;
    adv_bitmap* out = adv_bitmap_alloc(w, h, 4);
    if (!out) return 0;
    GpRect_t rect; rect.X = 0; rect.Y = 0; rect.Width = (INT)w; rect.Height = (INT)h;
    GpBitmapData_t data; memset(&data, 0, sizeof(data));
    if (pGdipBitmapLockBits(bmp, &rect, GP_IMAGE_LOCKMODE_READ,
                            GP_PIXELFORMAT_32BPP_ARGB, &data) != GpOk) {
        adv_bitmap_free(out);
        return 0;
    }
    unsigned char* dstBase = (unsigned char*)out->ptr;
    int dstStride = out->bytes_per_scanline;
    unsigned char* srcBase = (unsigned char*)data.Scan0;
    int srcStride = data.Stride;
    for (UINT y = 0; y < h; ++y) {
        unsigned char* dstLine = dstBase + (size_t)y * dstStride;
        unsigned char* srcLine = srcBase + (size_t)y * srcStride;
        for (UINT x = 0; x < w; ++x) {
            dstLine[x*4+0] = srcLine[x*4+2];
            dstLine[x*4+1] = srcLine[x*4+1];
            dstLine[x*4+2] = srcLine[x*4+0];
            dstLine[x*4+3] = srcLine[x*4+3];
        }
    }
    pGdipBitmapUnlockBits(bmp, &data);
    return out;
}

static adv_bitmap* adv_bitmap_load_gdiplus_file(const std::string& path)
{
    if (!ensure_gdiplus()) return 0;
    int wlen = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, 0, 0);
    if (wlen <= 0) return 0;
    wchar_t* wpath = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, wpath, wlen);
    GpBitmap* bmp = 0;
    if (pGdipCreateBitmapFromFile(wpath, &bmp) != GpOk || !bmp) { delete[] wpath; return 0; }
    delete[] wpath;
    adv_bitmap* out = gdip_bitmap_to_adv(bmp);
    pGdipDisposeImage((GpImage*)bmp);
    return out;
}

// NOVO: carrega uma imagem a partir da memoria (usado para PNG/JPG/etc
// dentro de .zip e como fallback quando o decoder nativo de PNG falha).
typedef GpStatus (WINAPI *pfnGdipCreateBitmapFromStream)(IStream*, GpBitmap**);

static adv_bitmap* adv_bitmap_load_gdiplus_memory(const unsigned char* data, size_t size)
{
    if (!data || size == 0) return 0;
    if (!ensure_gdiplus()) return 0;
    static pfnGdipCreateBitmapFromStream pCreateFromStream = 0;
    typedef HRESULT (WINAPI *pfnCreateStreamOnHGlobal)(HGLOBAL, BOOL, LPSTREAM*);
    static pfnCreateStreamOnHGlobal pCreateStream = 0;
    static HMODULE ole = 0;
    static bool stream_inited = false;
    static bool stream_ok = false;
    if (!stream_inited) {
        stream_inited = true;
        pCreateFromStream = (pfnGdipCreateBitmapFromStream)GetProcAddress(g_gdipModule, "GdipCreateBitmapFromStream");
        ole = LoadLibraryA("ole32.dll");
        if (ole) pCreateStream = (pfnCreateStreamOnHGlobal)GetProcAddress(ole, "CreateStreamOnHGlobal");
        stream_ok = (pCreateFromStream && pCreateStream);
    }
    if (!stream_ok) return 0;
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!hmem) return 0;
    void* p = GlobalLock(hmem);
    if (!p) { GlobalFree(hmem); return 0; }
    memcpy(p, data, size);
    GlobalUnlock(hmem);
    IStream* stream = 0;
    if (pCreateStream(hmem, TRUE, &stream) != S_OK || !stream) {
        GlobalFree(hmem);
        return 0;
    }
    adv_bitmap* out = 0;
    GpBitmap* bmp = 0;
    if (pCreateFromStream(stream, &bmp) == GpOk && bmp) {
        out = gdip_bitmap_to_adv(bmp);
        pGdipDisposeImage((GpImage*)bmp);
    }
    stream->Release();   // libera tambem o HGLOBAL (fDeleteOnRelease = TRUE)
    return out;
}

// NOVO: le todo o conteudo de um adv_fz para um vetor.
static bool fz_read_all(adv_fz* f, std::vector<unsigned char>& out)
{
    unsigned char buf[16384];
    for (;;) {
        size_t n = (size_t)fzread(buf, 1, sizeof(buf), f);
        if (n == 0) break;
        out.insert(out.end(), buf, buf + n);
    }
    return !out.empty();
}

static bool is_gdiplus_ext(const std::string& ext)
{
    std::string e = ext;
    for (size_t i = 0; i < e.length(); ++i) e[i] = (char)tolower((unsigned char)e[i]);
    return e == ".jpg" || e == ".jpeg" || e == ".jpe" || e == ".jfif" ||
           e == ".gif" || e == ".bmp" || e == ".dib" ||
           e == ".tif" || e == ".tiff";
}

// =============================================================================
// GUIDs do Media Foundation
// =============================================================================
namespace mf_guids {
    static const GUID MF_MT_MAJOR_TYPE       = {0x48eba18e,0xf8c9,0x4687,{0xbf,0x11,0x0a,0x74,0xc9,0xf9,0x6a,0x8f}};
    static const GUID MF_MT_SUBTYPE          = {0xf7e34c9a,0x42e8,0x4714,{0xb7,0x4b,0xcb,0x29,0xd7,0x2c,0x35,0xe5}};
    static const GUID MF_MT_FRAME_SIZE       = {0x1652c33d,0xd6b2,0x4012,{0xb8,0x34,0x72,0x03,0x08,0x49,0xa3,0x7d}};
    static const GUID MF_MT_FRAME_RATE       = {0xc459a2e8,0x3d2c,0x4e44,{0xb1,0x32,0xfe,0xe5,0x15,0x6c,0x7b,0xb0}};
    static const GUID MF_MT_DEFAULT_STRIDE   = {0x644b4e48,0x1e02,0x4516,{0xb0,0xeb,0xc0,0x1c,0xa9,0xd4,0x9a,0xc6}};
    static const GUID MFMediaType_Video      = {0x73646976,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    static const GUID MFVideoFormat_RGB32    = {0x00000016,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    static const GUID MFVideoFormat_ARGB32   = {0x00000015,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    static const GUID MFMediaType_Audio              = {0x73647561,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    static const GUID MFAudioFormat_PCM              = {0x00000001,0x0000,0x0010,{0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71}};
    static const GUID MF_MT_AUDIO_NUM_CHANNELS       = {0x37E48BF5,0x645E,0x4C5B,{0x89,0xDE,0xAD,0xA9,0xE2,0x9B,0x69,0x6A}};
    static const GUID MF_MT_AUDIO_SAMPLES_PER_SECOND = {0x5FAEEAE7,0x0290,0x4C31,{0x9E,0x8A,0xC5,0xF2,0x53,0xB8,0x47,0x9A}};
    static const GUID MF_MT_AUDIO_BLOCK_ALIGNMENT    = {0x322DE230,0x9EEF,0x43BD,{0xAB,0xD2,0xFF,0x41,0x50,0xC3,0x21,0x05}};
    static const GUID MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING =
        {0xfb394f3d,0xccf1,0x42ee,{0xbb,0xb3,0xf9,0xb8,0x45,0xd5,0x68,0x1d}};
    static const GUID MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING =
        {0xf81b1a8a,0x7f5f,0x43c6,{0x80,0x82,0x22,0x5f,0x2d,0x54,0xe4,0x9e}};
    static const DWORD MF_SOURCE_READER_FIRST_VIDEO_STREAM = 0xFFFFFFFC;
    static const DWORD MF_SOURCE_READER_FIRST_AUDIO_STREAM = 0xFFFFFFFD;
    static const DWORD MF_SOURCE_READER_ALL_STREAMS        = 0xFFFFFFFE;
    static const DWORD MF_SOURCE_READERF_ENDOFSTREAM       = 0x00000002;
    static const DWORD MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED = 0x00000020;
    static const DWORD MF_VERSION_VAL                     = 0x00020070;
    static const DWORD MFSTARTUP_FULL_VAL                  = 0;
}

struct IMFAttributesMin : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetItem() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetItemType() = 0;
    virtual HRESULT STDMETHODCALLTYPE CompareItem() = 0;
    virtual HRESULT STDMETHODCALLTYPE Compare() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUINT32(REFGUID, UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUINT64(REFGUID, UINT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDouble() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGUID() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetStringLength() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetString() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAllocatedString() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBlobSize() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBlob() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAllocatedBlob() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUnknown() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetItem() = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteItem() = 0;
    virtual HRESULT STDMETHODCALLTYPE DeleteAllItems() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetUINT32(REFGUID, UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetUINT64(REFGUID, UINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDouble() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetGUID(REFGUID, REFGUID) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetString() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetBlob() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetUnknown() = 0;
    virtual HRESULT STDMETHODCALLTYPE LockStore() = 0;
    virtual HRESULT STDMETHODCALLTYPE UnlockStore() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCount() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetItemByIndex() = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyAllItems() = 0;
};
struct IMFMediaTypeMin : public IMFAttributesMin {
    virtual HRESULT STDMETHODCALLTYPE GetMajorType() = 0;
    virtual HRESULT STDMETHODCALLTYPE IsCompressedFormat() = 0;
    virtual HRESULT STDMETHODCALLTYPE IsEqual() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRepresentation() = 0;
    virtual HRESULT STDMETHODCALLTYPE FreeRepresentation() = 0;
};
struct IMFMediaBufferMin : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Lock(unsigned char**, DWORD*, DWORD*) = 0;
    virtual HRESULT STDMETHODCALLTYPE Unlock() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentLength(DWORD*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCurrentLength(DWORD) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMaxLength(DWORD*) = 0;
};
struct IMFSampleMin : public IMFAttributesMin {
    virtual HRESULT STDMETHODCALLTYPE GetSampleFlags() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSampleFlags() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSampleTime() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSampleTime() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSampleDuration() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSampleDuration() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBufferCount() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBufferByIndex() = 0;
    virtual HRESULT STDMETHODCALLTYPE ConvertToContiguousBuffer(IMFMediaBufferMin**) = 0;
    virtual HRESULT STDMETHODCALLTYPE AddBuffer() = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveBufferByIndex() = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAllBuffers() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTotalLength() = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyToBuffer() = 0;
};
struct IMFSourceReaderMin : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetStreamSelection(DWORD, BOOL*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetStreamSelection(DWORD, BOOL) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNativeMediaType(DWORD, DWORD, IMFMediaTypeMin**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentMediaType(DWORD, IMFMediaTypeMin**) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCurrentMediaType(DWORD, DWORD*, IMFMediaTypeMin*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCurrentPosition() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReadSample(DWORD, DWORD, DWORD*, DWORD*, LONGLONG*, IMFSampleMin**) = 0;
    virtual HRESULT STDMETHODCALLTYPE Flush(DWORD) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetServiceForStream() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPresentationAttribute() = 0;
};

namespace mf_com {
    typedef HRESULT (WINAPI *pfnMFStartup)(DWORD, DWORD);
    typedef HRESULT (WINAPI *pfnMFCreateMediaType)(IMFMediaTypeMin**);
    typedef HRESULT (WINAPI *pfnMFCreateAttributes)(IMFAttributesMin**, UINT32);
    typedef HRESULT (WINAPI *pfnMFCreateSourceReaderFromURL)(LPCWSTR, IMFAttributesMin*, IMFSourceReaderMin**);
    typedef HRESULT (WINAPI *pfnMFCreateWaveFormatExFromMFMediaType)(IMFMediaTypeMin*, WAVEFORMATEX**, UINT32*, UINT32);
    typedef void    (WINAPI *pfnCoTaskMemFree)(LPVOID);
    static HMODULE mfplat = 0, mfreadwrite = 0, ole32 = 0;
    static pfnMFStartup pMFStartup = 0;
    static pfnMFCreateMediaType pMFCreateMediaType = 0;
    static pfnMFCreateAttributes pMFCreateAttributes = 0;
    static pfnMFCreateSourceReaderFromURL pMFCreateSourceReaderFromURL = 0;
    static pfnMFCreateWaveFormatExFromMFMediaType pMFCreateWaveFormatExFromMFMediaType = 0;
    static pfnCoTaskMemFree pCoTaskMemFree = 0;
    static bool load()
    {
        if (mfplat) return true;
        mfplat = LoadLibraryA("mfplat.dll");
        if (!mfplat) return false;
        mfreadwrite = LoadLibraryA("mfreadwrite.dll");
        if (!mfreadwrite) { FreeLibrary(mfplat); mfplat = 0; return false; }
        pMFStartup = (pfnMFStartup)GetProcAddress(mfplat, "MFStartup");
        pMFCreateMediaType = (pfnMFCreateMediaType)GetProcAddress(mfplat, "MFCreateMediaType");
        pMFCreateAttributes = (pfnMFCreateAttributes)GetProcAddress(mfplat, "MFCreateAttributes");
        pMFCreateSourceReaderFromURL = (pfnMFCreateSourceReaderFromURL)GetProcAddress(mfreadwrite, "MFCreateSourceReaderFromURL");
        pMFCreateWaveFormatExFromMFMediaType = (pfnMFCreateWaveFormatExFromMFMediaType)GetProcAddress(mfplat, "MFCreateWaveFormatExFromMFMediaType");
        ole32 = LoadLibraryA("ole32.dll");
        if (ole32) pCoTaskMemFree = (pfnCoTaskMemFree)GetProcAddress(ole32, "CoTaskMemFree");
        if (!pMFStartup || !pMFCreateMediaType || !pMFCreateAttributes || !pMFCreateSourceReaderFromURL) {
            FreeLibrary(mfreadwrite); FreeLibrary(mfplat); mfreadwrite = 0; mfplat = 0; return false;
        }
        return true;
    }
}

static bool g_mfInitialized = false;
static bool mf_init_once()
{
    if (g_mfInitialized) return true;
    if (!mf_com::load()) return false;
    if (SUCCEEDED(mf_com::pMFStartup(mf_guids::MF_VERSION_VAL, mf_guids::MFSTARTUP_FULL_VAL))) {
        g_mfInitialized = true; return true;
    }
    return false;
}

// =============================================================================
// Variáveis globais e helpers de orientação
// =============================================================================
static unsigned int_orientation = 0;
static unsigned int_font_dx = 12;
static unsigned int_font_dy = 12;
static adv_font* int_font = 0;
bool start_emu = false;

static inline void swap(unsigned& a, unsigned& b) { unsigned t = a; a = b; b = t; }
static inline void swap(int& a, int& b) { int t = a; a = b; b = t; }

void int_invrotate(int& x, int& y, int& dx, int& dy)
{
    if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - x - dx;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - y - dy;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) { swap(x, y); swap(dx, dy); }
}
void int_rotate(int& x, int& y, int& dx, int& dy)
{
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) { swap(x, y); swap(dx, dy); }
    if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - x - dx;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - y - dy;
}
int size_win_sort(int x, int y, int dx, int dy)
{
    int size = y;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) {
        size = x;
        if (ADV_ORIENTATION_FLIP_Y) size = video_size_x() - x - dx;
    } else if (int_orientation & ADV_ORIENTATION_FLIP_Y) {
        size = video_size_y() - y - dy;
    }
    return size;
}
int int_dx_get() { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? video_size_y() : video_size_x(); }
int int_dy_get() { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? video_size_x() : video_size_y(); }
int int_font_dx_get() { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? int_font_dy : int_font_dx; }
int int_font_dx_get(const string& s)
{
    if (int_orientation & ADV_ORIENTATION_FLIP_XY)
        return adv_font_sizey_string(int_font, s.c_str(), s.c_str() + s.length());
    return adv_font_sizex_string(int_font, s.c_str(), s.c_str() + s.length());
}
int int_font_dy_get() { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? int_font_dx : int_font_dy; }
int int_font_info_dx_get(adv_font* font) { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? adv_font_sizey(font) : adv_font_sizex(font); }
int int_font_info_dx_get(adv_font* font, const string& s)
{
    if (int_orientation & ADV_ORIENTATION_FLIP_XY)
        return adv_font_sizey_string(font, s.c_str(), s.c_str() + s.length());
    return adv_font_sizex_string(font, s.c_str(), s.c_str() + s.length());
}
int int_font_info_dy_get(adv_font* font) { return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? adv_font_sizex(font) : adv_font_sizey(font); }
void usar_fuente(adv_font* font) { int_font = font; int_font_dx = adv_font_sizex(font); int_font_dy = adv_font_sizey(font); }

// =============================================================================
// Input (joystick/mouse/key) — igual ao original
// =============================================================================
static void int_joystick_reg(adv_conf* c) { joystickb_reg(c, 0); joystickb_reg_driver_all(c); }
static void int_joystick_unreg() { }
static bool int_joystick_load(adv_conf* c) { return joystickb_load(c) == 0; }
static bool int_joystick_init() { return joystickb_init() == 0; }
static void int_joystick_done() { joystickb_done(); }
static void int_key_reg(adv_conf* c) { keyb_reg(c, 1); keyb_reg_driver_all(c); }
static void int_key_unreg() { }
static bool int_key_load(adv_conf* c) { return keyb_load(c) == 0; }
static bool int_key_init(bool d) { return keyb_init(d) == 0; }
static void int_key_done() { keyb_done(); }
static bool int_key_enable()
{
    if (keyb_enable(1) != 0) return false;
    if (mouseb_enable() != 0) { keyb_disable(); return false; }
    if (joystickb_enable() != 0) { mouseb_disable(); keyb_disable(); return false; }
    return true;
}
static void int_key_disable() { joystickb_disable(); mouseb_disable(); keyb_disable(); }

static int int_mouse_delta;
static int int_mouse_pos_x;
static int int_mouse_pos_y;
static int int_mouse_axis_invert;
static adv_conf_enum_int MOUSE_AXIS_INVERT[] = {{"x", 1},{"y", 2},{"xy", 3},{"none", 0}};
static void int_mouse_reg(adv_conf* c)
{
    mouseb_reg(c, 0); mouseb_reg_driver_all(c);
    conf_int_register_limit_default(c, "mouse_delta", 1, 1000, 100);
    conf_int_register_enum_default(c, "mouse_axis_invert", conf_enum(MOUSE_AXIS_INVERT), 0);
}
static void int_mouse_unreg() { }
static bool int_mouse_load(adv_conf* c)
{
    int_mouse_pos_x = 0; int_mouse_pos_y = 0;
    int_mouse_delta = conf_int_get_default(c, "mouse_delta");
    int_mouse_axis_invert = conf_int_get_default(c, "mouse_axis_invert");
    return mouseb_load(c) == 0;
}
static bool int_mouse_init() { return mouseb_init() == 0; }
static void int_mouse_done() { mouseb_done(); }
static void int_mouse_button_raw_poll()
{
    for(int i=0;i<mouseb_count_get();++i) {
        if (mouseb_button_count_get(i) > 0 && mouseb_button_get(i, 0)) event_push(EVENT_ENTER);
        if (mouseb_button_count_get(i) > 1 && mouseb_button_get(i, 1)) event_push(EVENT_ESC);
        if (mouseb_button_count_get(i) > 2 && mouseb_button_get(i, 2)) event_push(EVENT_MENU);
    }
}
static void int_mouse_move_raw_poll()
{
    for(int i=0;i<mouseb_count_get();++i) {
        if (mouseb_axe_count_get(i) > 0) int_mouse_pos_x += mouseb_axe_get(i, 0);
        if (mouseb_axe_count_get(i) > 1) int_mouse_pos_y += mouseb_axe_get(i, 1);
    }
    if (int_mouse_pos_x >= int_mouse_delta) {
        int_mouse_pos_x -= int_mouse_delta;
        if(int_mouse_axis_invert == 1 || int_mouse_axis_invert == 3) event_push(EVENT_LEFT);
        else event_push_repeat(EVENT_RIGHT);
    }
    if (int_mouse_pos_x <= -int_mouse_delta) {
        int_mouse_pos_x += int_mouse_delta;
        if(int_mouse_axis_invert == 1 || int_mouse_axis_invert == 3) event_push(EVENT_RIGHT);
        else event_push_repeat(EVENT_LEFT);
    }
    if (int_mouse_pos_y >= int_mouse_delta) {
        int_mouse_pos_y -= int_mouse_delta;
        if(int_mouse_axis_invert == 2 || int_mouse_axis_invert == 3) event_push(EVENT_UP);
        else event_push_repeat(EVENT_DOWN);
    }
    if (int_mouse_pos_y <= -int_mouse_delta) {
        int_mouse_pos_y += int_mouse_delta;
        if(int_mouse_axis_invert == 2 || int_mouse_axis_invert == 3) event_push(EVENT_DOWN);
        else event_push_repeat(EVENT_UP);
    }
}

#define DEFAULT_GRAPH_MODE "default_graph"
static unsigned int_mode_size_x;
static unsigned int_mode_size_y;
static adv_mode int_current_mode;
static adv_monitor int_monitor;
static adv_generate_interpolate_set int_interpolate;
static adv_crtc_container int_modelines;
static bool int_has_clock = false;
static bool int_has_generate = false;

bool int_mode_graphics_less(const adv_mode* A, const adv_mode* B)
{
    int areaA = A->size_x * A->size_y;
    int areaB = B->size_x * B->size_y;
    int difA = abs(areaA - static_cast<int>(int_mode_size_x*int_mode_size_y));
    int difB = abs(areaB - static_cast<int>(int_mode_size_x*int_mode_size_y));
    return difA < difB;
}

static bool int_mode_find(bool& mode_found, unsigned index, adv_crtc_container& modelines)
{
    adv_crtc_container_iterator i;
    adv_error err;
    for(crtc_container_iterator_begin(&i, &modelines);!crtc_container_iterator_is_end(&i);crtc_container_iterator_next(&i)) {
        const adv_crtc* crtc = crtc_container_iterator_get(&i);
        if (strcmp(crtc->name, DEFAULT_GRAPH_MODE)==0) {
            if ((video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0) & VIDEO_DRIVER_FLAGS_PROGRAMMABLE_CLOCK)!=0) {
                if (!crtc_clock_check(&int_monitor, crtc)) {
                    target_err("The selected mode '%s' is out of your monitor capabilities.\n", DEFAULT_GRAPH_MODE);
                    return false;
                }
            }
            if (video_mode_generate(&int_current_mode, crtc, index)!=0) {
                target_err("The selected mode '%s' is out of your video board capabilities.\n", DEFAULT_GRAPH_MODE);
                return false;
            }
            mode_found = true; return true;
        }
    }
    if (int_has_generate) {
        adv_crtc crtc;
        err = generate_find_interpolate(&crtc, int_mode_size_x, int_mode_size_y, 70, &int_monitor, &int_interpolate, video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0), GENERATE_ADJUST_EXACT | GENERATE_ADJUST_VCLOCK);
        if (err == 0) {
            if (crtc_clock_check(&int_monitor, &crtc)) {
                adv_mode mode; mode_reset(&mode);
                if (video_mode_generate(&mode, &crtc, index)==0) {
                    int_current_mode = mode; mode_found = true;
                    log_std(("text: generating a perfect mode from the format option.\n"));
                    return true;
                }
            }
        }
    }
    {
        adv_crtc crtc; crtc_fake_set(&crtc, int_mode_size_x, int_mode_size_y);
        adv_mode mode; mode_reset(&mode);
        if (video_mode_generate(&mode, &crtc, index)==0) {
            int_current_mode = mode; mode_found = true;
            log_std(("text: generating a perfect mode for %dx%d.\n", int_mode_size_x, int_mode_size_y));
            return true;
        }
    }
    for(crtc_container_iterator_begin(&i, &modelines);!crtc_container_iterator_is_end(&i);crtc_container_iterator_next(&i)) {
        const adv_crtc* crtc = crtc_container_iterator_get(&i);
        if ((video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0) & VIDEO_DRIVER_FLAGS_PROGRAMMABLE_CLOCK)!=0) {
            if (!crtc_clock_check(&int_monitor, crtc)) continue;
        }
        adv_mode mode; mode_reset(&mode);
        if (video_mode_generate(&mode, crtc, index)==0) {
            if (!mode_found || int_mode_graphics_less(&mode, &int_current_mode)) {
                int_current_mode = mode; mode_found = true;
            }
        }
    }
    return true;
}

static bool int_updating_active;
static double int_gamma;
static double int_brightness;
static unsigned int_idle_0;
static unsigned int_idle_0_rep;
static unsigned int_idle_1;
static unsigned int_idle_1_rep;
static unsigned int_idle_exit_time;
static time_t int_idle_time_current;
static time_t int_idle_time_exit;
static bool int_idle_0_state;
static bool int_idle_1_state;
static int int_last;
static unsigned video_buffer_size;
static unsigned video_buffer_line_size;
static unsigned video_buffer_pixel_size;
static unsigned char* video_foreground_buffer;
static unsigned char* video_background_buffer;
static adv_bitmap* video_foreground_bitmap;
static adv_bitmap* video_background_bitmap;
adv_bool video_alpha_flag;
adv_color_def video_alpha_color_def;
unsigned video_alpha_bytes_per_pixel;

static BOOL CALLBACK int_center_enum_proc(HWND hwnd, LPARAM lParam)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != NULL) return TRUE;
    RECT rect;
    if (!GetWindowRect(hwnd, &rect)) return TRUE;
    int winW = rect.right - rect.left;
    int winH = rect.bottom - rect.top;
    if (winW < 160 || winH < 90) return TRUE;
    RECT workRect;
    if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &workRect, 0)) return TRUE;
    int monX = workRect.left;
    int monY = workRect.top;
    int monW = workRect.right - workRect.left;
    int monH = workRect.bottom - workRect.top;
    int newX = monX + (monW - winW) / 2;
    int newY = monY + (monH - winH) / 2;
    SetWindowPos(hwnd, NULL, newX, newY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    *(HWND*)lParam = hwnd;
    return FALSE;
}

void int_center_window()
{
    if ((video_driver_flags() & VIDEO_DRIVER_FLAGS_OUTPUT_WINDOW) == 0) return;
    HWND found = NULL;
    EnumWindows(int_center_enum_proc, (LPARAM)&found);
    for (int attempt = 0; attempt < 2 && found == NULL; ++attempt) {
        Sleep(30);
        EnumWindows(int_center_enum_proc, (LPARAM)&found);
    }
}

void int_reg(adv_conf* c)
{
    int_mouse_reg(c); int_joystick_reg(c); int_key_reg(c);
    generate_interpolate_register(c);
    monitor_register(c);
    video_reg(c, 1);
    video_reg_driver_all(c);
    crtc_container_register(c);
    crtc_container_init(&int_modelines);
}

bool int_load(adv_conf* c)
{
    adv_error err;
    if (!int_joystick_load(c)) return false;
    if (!int_mouse_load(c)) return false;
    if (!int_key_load(c)) return false;
    err = generate_interpolate_load(c, &int_interpolate);
    if (err<0) { target_err("%s\n", error_get()); return false; }
    int_has_generate = (err==0);
    if (!int_has_generate) log_std(("text: format option not found.\n"));
    err = monitor_load(c, &int_monitor);
    if (err<0) { target_err("%s\n", error_get()); return false; }
    int_has_clock = (err==0);
    if (!int_has_clock) {
        monitor_parse(&int_monitor, "10 - 150 / 30.5 - 60 / 55 - 90");
        log_std(("text: clock options not found. Use default SVGA monitor clocks.\n"));
    }
    err = video_load(c, "");
    if (err != 0) { target_err("%s\n", error_get()); return false; }
    err = crtc_container_load(c, &int_modelines);
    if (err!=0) { target_err("%s\n", error_get()); return false; }
    return true;
}

void int_unreg(void)
{
    crtc_container_done(&int_modelines);
    int_mouse_unreg(); int_joystick_unreg(); int_key_unreg();
}

static bool int_mode_setup(unsigned size_x, unsigned size_y)
{
    unsigned index;
    bool mode_found = false;
    int_mode_size_x = size_x;
    int_mode_size_y = size_y;
    mode_reset(&int_current_mode);

    switch (video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0) & VIDEO_DRIVER_FLAGS_DEFAULT_MASK) {
    case VIDEO_DRIVER_FLAGS_DEFAULT_BGR8 : index = MODE_FLAGS_INDEX_BGR8; break;
    case VIDEO_DRIVER_FLAGS_DEFAULT_BGR15 : index = MODE_FLAGS_INDEX_BGR15; break;
    case VIDEO_DRIVER_FLAGS_DEFAULT_BGR16 : index = MODE_FLAGS_INDEX_BGR16; break;
    case VIDEO_DRIVER_FLAGS_DEFAULT_BGR32 : index = MODE_FLAGS_INDEX_BGR32; break;
    default: index = 0; break;
    }
    if (index) {
        if (!int_mode_find(mode_found, index, int_modelines))
            return false;
    }
    if (!mode_found) {
        unsigned select[] = { MODE_FLAGS_INDEX_BGR16, MODE_FLAGS_INDEX_BGR15, MODE_FLAGS_INDEX_BGR32, MODE_FLAGS_INDEX_BGR8, 0 };
        unsigned* i = select;
        while (*i && !mode_found) {
            if (!int_mode_find(mode_found, *i, int_modelines))
                return false;
            ++i;
        }
    }
    return mode_found;
}

bool int_init(unsigned size_x, unsigned size_y)
{
    bool crtc_default = false;
    if (adv_video_init() != 0) { target_err("%s\n", error_get()); goto out; }
    if (video_blit_init() != 0) { adv_video_done(); target_err("%s\n", error_get()); goto int_video; }
    if ((video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0) & VIDEO_DRIVER_FLAGS_OUTPUT_OVERLAY)!=0) {
        target_err("'overlay' output mode not supported by this program. Use 'fullscreen' instead.\n");
        goto int_blit;
    }
    if (!int_has_clock) int_has_generate = false;
    if ((video_mode_generate_driver_flags(VIDEO_DRIVER_FLAGS_MODE_GRAPH_MASK, 0) & VIDEO_DRIVER_FLAGS_PROGRAMMABLE_CLOCK)==0) int_has_generate = false;
    if (!int_has_generate && crtc_container_is_empty(&int_modelines)) {
        crtc_container_insert_default_active(&int_modelines);
        crtc_default = true;
    }
    if (!int_mode_setup(size_x, size_y)) {
        if (!int_has_generate && !crtc_default)
            target_err("No video modes available for your configuration.\nTry removing any explicit modeline in the configuration file.\n");
        else
            target_err("No video modes available for your configuration.\n");
        goto int_blit;
    }
    return true;
int_blit:
    video_blit_done();
int_video:
    adv_video_done();
out:
    return false;
}

void int_done() { video_blit_done(); adv_video_done(); }

static bool int_timer_period_active = false;

bool int_set(double gamma, double brightness, unsigned idle_0, unsigned idle_0_rep,
             unsigned idle_1, unsigned idle_1_rep, unsigned idle_exit_time,
             bool backdrop_fast, unsigned translucency, bool disable_special)
{
    if (!int_timer_period_active) {
        if (timeBeginPeriod(1) == TIMERR_NOERROR)
            int_timer_period_active = true;
    }
    int_idle_time_current = int_idle_time_exit = time(0);
    int_idle_0 = idle_0; int_idle_1 = idle_1;
    int_idle_0_rep = idle_0_rep; int_idle_1_rep = idle_1_rep;
    int_idle_exit_time = idle_exit_time;
    int_idle_0_state = true; int_idle_1_state = true;
    if (gamma < 0.1) gamma = 0.1;
    if (gamma > 10) gamma = 10;
    int_gamma = 1.0 / gamma;
    int_brightness = brightness;
    if (!int_key_init(disable_special)) { target_err("%s\n", error_get()); goto err; }
    if (!int_joystick_init()) { target_err("%s\n", error_get()); goto err_key; }
    if (!int_mouse_init()) { target_err("%s\n", error_get()); goto err_joy; }
    if (video_mode_set(&int_current_mode) != 0) {
        video_mode_restore(); target_err("%s\n", error_get()); goto err_mouse;
    }
    if (video_driver_flags() & VIDEO_DRIVER_FLAGS_OUTPUT_WINDOW) int_center_window();
    video_alpha_flag = 1;
    video_alpha_color_def = color_def_make_rgb_from_sizelenpos(4, 8, 16, 8, 8, 8, 0);
    video_alpha_bytes_per_pixel = color_def_bytes_per_pixel_get(video_alpha_color_def);
    color_setup(video_color_def(), video_alpha_color_def, translucency);
    if (!int_key_enable()) {
        video_mode_restore(); target_err("%s\n", error_get()); goto err_mouse;
    }
    return true;
err_mouse:
    int_mouse_done();
err_joy:
    int_joystick_done();
err_key:
    int_key_done();
err:
    return false;
}

void int_unplug()
{
    joystickb_disable(); mouseb_disable(); keyb_disable();
    mouseb_done(); joystickb_done();
}
void int_plug()
{
    if (joystickb_init() != 0) joystickb_init_null();
    if (mouseb_init() != 0) mouseb_init_null();
    if (keyb_enable(1) != 0) { keyb_done(); keyb_init_null(); keyb_enable(1); }
    if (mouseb_enable() != 0) { mouseb_done(); mouseb_init_null(); mouseb_enable(); }
    if (joystickb_enable() != 0) { joystickb_done(); joystickb_init_null(); joystickb_enable(); }
}
void int_unset(bool reset_video_mode)
{
    int_key_disable();
    if (reset_video_mode) {
        if ((video_driver_flags() & VIDEO_DRIVER_FLAGS_OUTPUT_WINDOW)==0) {
            video_write_lock();
            video_clear(0, 0, video_size_x(), video_size_y(), 0);
            video_write_unlock(0, 0, video_size_x(), video_size_y(), 0);
        }
        video_mode_restore();
    } else {
        video_mode_done(0);
    }
    int_mouse_done(); int_joystick_done(); int_key_done();
    if (int_timer_period_active) {
        timeEndPeriod(1);
        int_timer_period_active = false;
    }
}
void int_enable_orientation(unsigned o) { int_orientation = o; }

bool int_enable_font_custom(int fontx, int fonty, const string& font, unsigned orientation)
{
    if(int_font) adv_font_free(int_font);
    int_orientation = orientation;
    unsigned fsx, fsy;
    if (fonty) fsy = fonty; else fsy = video_size_y() / 45;
    if (fontx) fsx = fontx; else fsx = fsy;
    int_font = 0;
    if (font != "none" && font != "auto") {
        adv_fz* f = fzopen(font.c_str(), "rb");
        if (f) { int_font = adv_font_load(f, fsx, fsy); fzclose(f); }
        else log_std(("ERROR:text: error opening font path %s\n", font.c_str()));
    }
    if (!int_font) int_font = adv_font_default(fsx, fsy, 0);
    adv_font_orientation(int_font, int_orientation);
    int_font_dx = adv_font_sizex(int_font); int_font_dy = adv_font_sizey(int_font);
    int_updating_active = false;
    return true;
}

bool int_enable(int fontx, int fonty, const string& font, unsigned orientation)
{
    int_orientation = orientation;
    video_buffer_pixel_size = video_bytes_per_pixel();
    video_buffer_line_size = video_size_x() * video_bytes_per_pixel();
    video_buffer_size = video_size_y() * video_buffer_line_size;
    video_foreground_buffer = (unsigned char*)operator new(video_buffer_size);
    video_background_buffer = (unsigned char*)operator new(video_buffer_size);
    video_foreground_bitmap = adv_bitmap_import_rgb(video_size_x(), video_size_y(), video_buffer_pixel_size, 0, 0, video_foreground_buffer, video_buffer_line_size);
    video_background_bitmap = adv_bitmap_import_rgb(video_size_x(), video_size_y(), video_buffer_pixel_size, 0, 0, video_background_buffer, video_buffer_line_size);
    memset(video_background_buffer, 0, video_buffer_size);
    memset(video_foreground_buffer, 0, video_buffer_size);
    int_updating_active = false;
    return true;
}

bool int_enable_font_info(adv_font* &font, int fontx, int fonty, const string& fontpath, unsigned orientation)
{
    if(font) adv_font_free(font);
    int_orientation = orientation;
    unsigned fsx, fsy;
    if (fonty) fsy = fonty; else fsy = video_size_y() / 45;
    if (fontx) fsx = fontx; else fsx = fsy;
    font = 0;
    if (fontpath != "none" && fontpath != "auto") {
        adv_fz* f = fzopen(fontpath.c_str(), "rb");
        if (f) { font = adv_font_load(f, fsx, fsy); fzclose(f); }
    }
    if (!font) font = adv_font_default(fsx, fsy, 0);
    adv_font_orientation(font, int_orientation);
    return true;
}

bool int_enable_font_lay(adv_font* &font, int fontx, int fonty, const string& fontpath, unsigned orientation)
{
    if(font) adv_font_free(font);
    int_orientation = orientation;
    unsigned fsx, fsy;
    if (fonty) fsy = fonty; else fsy = video_size_y() / 45;
    if (fontx) fsx = fontx; else fsx = fsy;
    font = 0;
    if (fontpath != "none" && fontpath != "auto") {
        adv_fz* f = fzopen(fontpath.c_str(), "rb");
        if (f) { font = adv_font_load(f, fsx, fsy); fzclose(f); }
    }
    if (!font) font = adv_font_default(fsx, fsy, 0);
    adv_font_orientation(font, int_orientation);
    return true;
}

void int_font_clear() { int_font = 0; }
void int_disable_font_info(adv_font* font) { adv_font_free(font); }
void int_disable_font() { if(int_font) { adv_font_free(int_font); int_font = 0; } }
void int_disable()
{
    operator delete(video_foreground_buffer);
    adv_bitmap_free(video_foreground_bitmap);
    operator delete(video_background_buffer);
    adv_bitmap_free(video_background_bitmap);
}
void* int_save()
{
    void* buffer = operator new(video_buffer_size);
    memcpy(buffer, video_foreground_buffer, video_buffer_size);
    return buffer;
}
void int_restore(void* buffer)
{
    memcpy(video_foreground_buffer, buffer, video_buffer_size);
    operator delete(buffer);
}

static target_clock_t g_key_poll_last_time = 0;
static void key_poll();

// (v3) fast_exit_handler() foi removido: ele pulava o carregamento das
// celulas nao-carrossel durante a rolagem rapida e a celula era apagada
// (ficava em branco ate parar). O controle agora e' o orcamento de
// decodificacao por quadro em backdrop_update()/int_update_pre().

// =============================================================================
// cell_pos_t  — ESTA É A CLASSE QUE ESTAVA FALTANDO
// =============================================================================
class cell_pos_t {
public:
    int x;
    int y;
    int dx;
    int dy;
    int real_x;
    int real_y;
    int real_dx;
    int real_dy;
    void compute_size(unsigned* rx, unsigned* ry, const adv_bitmap* bitmap, unsigned aspectx, unsigned aspecty, double aspect_expand);
    void draw_backdrop(const adv_bitmap* map, const adv_color_rgb& background, bool has_alpha);
    void draw_clip(const adv_bitmap* map, adv_color_rgb* rgb_map, unsigned rgb_max, unsigned aspectx, unsigned aspecty, double aspect_expand, const adv_color_rgb& background, bool clear);
    void clear(const adv_color_rgb& background);
    void redraw();
    void restore_area(int width);
    void redraw_area(int width);
    void border(int width, const adv_color_rgb& color);
};

// =============================================================================
// NOVO: recorte (clipping) e composicao das imagens do tema.
//
// Problemas que isto resolve:
//  1) Imagem com parte fora da tela: as rotinas de desenho usavam real_x/real_y
//     direto, entao um pedaco fora da area visivel escrevia fora do buffer (ou
//     a celula era desativada). Agora tudo e' recortado na tela.
//  2) Imagem sobreposta a outra: a transparencia (PNG com alpha) era misturada
//     com o buffer de FUNDO e nao com o que ja estava desenhado por baixo, entao
//     a parte transparente de uma imagem "furava" a imagem de baixo. Quando ha
//     sobreposicao, a area e' recomposta na ordem de empilhamento (indice da
//     celula) e a mistura passa a ser feita sobre o buffer de frente.
// =============================================================================
struct clip_box_t {
    int x0, y0, x1, y1;     // [x0,x1) x [y0,y1)
};

// Recorte global opcional (usado enquanto uma celula e' repintada dentro de
// uma area suja) e modo de mistura sobre o buffer de frente.
static bool g_draw_clip_active = false;
static clip_box_t g_draw_clip = { 0, 0, 0, 0 };
static bool g_over_foreground = false;

static bool clip_box_and(clip_box_t& r, const clip_box_t& c)
{
    if (r.x0 < c.x0) r.x0 = c.x0;
    if (r.y0 < c.y0) r.y0 = c.y0;
    if (r.x1 > c.x1) r.x1 = c.x1;
    if (r.y1 > c.y1) r.y1 = c.y1;
    return r.x1 > r.x0 && r.y1 > r.y0;
}

static clip_box_t clip_box_screen()
{
    clip_box_t s;
    s.x0 = 0;
    s.y0 = 0;
    s.x1 = (int)video_size_x();
    s.y1 = (int)video_size_y();
    return s;
}

// Recorta na tela e, se ativo, no recorte global. false = nada visivel.
static bool clip_to_view(clip_box_t& r)
{
    if (!clip_box_and(r, clip_box_screen()))
        return false;
    if (g_draw_clip_active && !clip_box_and(r, g_draw_clip))
        return false;
    return true;
}

// Copia o buffer de fundo (sem nenhuma celula) por cima do buffer de frente.
static void restore_box_from_background(clip_box_t r)
{
    if (!clip_box_and(r, clip_box_screen()))
        return;
    unsigned bytes = video_bytes_per_pixel();
    for (int y = r.y0; y < r.y1; ++y) {
        unsigned char* dst = video_foreground_buffer + y * video_buffer_line_size + r.x0 * bytes;
        const unsigned char* srcp = video_background_buffer + y * video_buffer_line_size + r.x0 * bytes;
        memcpy(dst, srcp, (r.x1 - r.x0) * bytes);
    }
}

// Envia uma regiao do buffer de frente para o video (recortada na tela).
static void blit_box_to_video(clip_box_t r)
{
    if (!clip_box_and(r, clip_box_screen()))
        return;
    unsigned bytes = video_bytes_per_pixel();
    int w = r.x1 - r.x0;
    int h = r.y1 - r.y0;
    video_write_lock();
    video_stretch_direct(r.x0, r.y0, w, h,
        video_foreground_buffer + r.y0 * video_buffer_line_size + r.x0 * bytes,
        w, h, video_buffer_line_size, bytes, video_color_def(), 0);
    video_write_unlock(r.x0, r.y0, w, h, 0);
}

// Copia a regiao (ja recortada) do buffer de frente para um bitmap temporario.
// Serve de "fundo" nas misturas com alpha quando a composicao deve ser feita
// SOBRE o que ja foi desenhado (e nao sobre o buffer de fundo).
static adv_bitmap* snapshot_foreground(const clip_box_t& r)
{
    unsigned bytes = video_bytes_per_pixel();
    int w = r.x1 - r.x0;
    int h = r.y1 - r.y0;
    adv_bitmap* snap = adv_bitmap_alloc(w, h, bytes);
    if (!snap)
        return 0;
    for (int y = 0; y < h; ++y) {
        memcpy(snap->ptr + (size_t)y * snap->bytes_per_scanline,
               video_foreground_buffer + (r.y0 + y) * video_buffer_line_size + r.x0 * bytes,
               (size_t)w * bytes);
    }
    return snap;
}

void cell_pos_t::redraw()
{
    clip_box_t r;
    r.x0 = real_x;
    r.y0 = real_y;
    r.x1 = real_x + real_dx;
    r.y1 = real_y + real_dy;
    blit_box_to_video(r);
}

void cell_pos_t::compute_size(unsigned* rx, unsigned* ry, const adv_bitmap* bitmap, unsigned aspectx, unsigned aspecty, double aspect_expand)
{
    if (!aspectx || !aspecty) {
        aspectx = bitmap->size_x;
        aspecty = bitmap->size_y;
    }
    if (!aspectx || !aspecty) { aspectx = 1; aspecty = 1; }
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) swap(aspectx, aspecty);
    if (aspectx * real_dy > aspecty * real_dx) {
        *rx = real_dx;
        *ry = static_cast<unsigned>(real_dx * aspecty * aspect_expand / aspectx);
    } else {
        *rx = static_cast<unsigned>(real_dy * aspectx * aspect_expand / aspecty);
        *ry = real_dy;
    }
    if (*rx > real_dx) *rx = real_dx;
    if (*ry > real_dy) *ry = real_dy;
}

// Todas as primitivas abaixo recortam na tela (e no recorte global, se ativo).
static void gen_clear_raw(int x, int y, int dx, int dy, const adv_color_rgb& color)
{
    clip_box_t r = { x, y, x + dx, y + dy };
    if (!clip_to_view(r))
        return;
    adv_pixel pixel = video_pixel_get(color.red, color.green, color.blue);
    adv_bitmap_clear(video_foreground_bitmap, r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0, pixel);
}

static void gen_clear_alpha(int x, int y, int dx, int dy, const adv_color_rgb& color)
{
    if (!video_alpha_flag) {
        gen_clear_raw(x, y, dx, dy, color);
        return;
    }
    clip_box_t r = { x, y, x + dx, y + dy };
    if (!clip_to_view(r))
        return;
    int w = r.x1 - r.x0;
    int h = r.y1 - r.y0;
    if (g_over_foreground) {
        // Mistura a cor (translucida) sobre o que ja esta desenhado.
        adv_bitmap* snap = snapshot_foreground(r);
        if (snap) {
            adv_bitmap_clear_alphaback(video_foreground_bitmap, r.x0, r.y0, video_color_def(), snap, 0, 0, color, w, h);
            adv_bitmap_free(snap);
            return;
        }
    }
    adv_bitmap_clear_alphaback(video_foreground_bitmap, r.x0, r.y0, video_color_def(), video_background_bitmap, r.x0, r.y0, color, w, h);
}

void cell_pos_t::draw_backdrop(const adv_bitmap* map, const adv_color_rgb& background, bool has_alpha)
{
    int mw = (int)map->size_x;
    int mh = (int)map->size_y;
    int x0 = real_dx > mw ? (real_dx - mw) / 2 : 0;
    int x1 = real_dx - mw - x0;
    int y0 = real_dy > mh ? (real_dy - mh) / 2 : 0;
    int y1 = real_dy - mh - y0;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (!has_alpha) {
        if (x0) gen_clear_alpha(real_x, real_y, x0, real_dy, background);
        if (x1) gen_clear_alpha(real_x + real_dx - x1, real_y, x1, real_dy, background);
        if (y0) gen_clear_alpha(real_x, real_y, real_dx, y0, background);
        if (y1) gen_clear_alpha(real_x, real_y + real_dy - y1, real_dx, y1, background);
    }
    // Parte da imagem que esta de fato visivel (tela + recorte da area suja).
    int ix = real_x + x0;
    int iy = real_y + y0;
    clip_box_t r = { ix, iy, ix + mw, iy + mh };
    if (!clip_to_view(r))
        return;
    int sx = r.x0 - ix;
    int sy = r.y0 - iy;
    int w = r.x1 - r.x0;
    int h = r.y1 - r.y0;
    if (has_alpha && video_alpha_flag) {
        adv_bitmap* src_map = const_cast<adv_bitmap*>(map);
        if (g_over_foreground) {
            // Compoe SOBRE o que ja foi desenhado (imagens de baixo), em vez
            // de sobre o fundo: a parte transparente deixa de "furar" a imagem
            // que esta por baixo.
            adv_bitmap* snap = snapshot_foreground(r);
            if (snap) {
                adv_bitmap_put_alphaback(video_foreground_bitmap,
                    r.x0, r.y0, video_color_def(),
                    snap, 0, 0,
                    src_map, sx, sy, w, h,
                    video_alpha_color_def);
                adv_bitmap_free(snap);
                return;
            }
        }
        adv_bitmap_put_alphaback(video_foreground_bitmap,
            r.x0, r.y0, video_color_def(),
            video_background_bitmap, r.x0, r.y0,
            src_map, sx, sy, w, h,
            video_alpha_color_def);
    } else {
        adv_bitmap_put(video_foreground_bitmap, r.x0, r.y0, map, sx, sy, w, h);
    }
}

void cell_pos_t::clear(const adv_color_rgb& background)
{
    gen_clear_alpha(real_x, real_y, real_dx, real_dy, background);
}

void cell_pos_t::restore_area(int width)
{
    if (width < 0) width = 0;
    clip_box_t r;
    r.x0 = real_x - width;
    r.y0 = real_y - width;
    r.x1 = real_x + real_dx + width;
    r.y1 = real_y + real_dy + width;
    // Restaura a camada de fundo original (inclusive imagem de fundo), em vez
    // de pintar um retangulo de cor solida ao encolher a imagem pulsante.
    restore_box_from_background(r);
}

void cell_pos_t::redraw_area(int width)
{
    if (width < 0) width = 0;
    clip_box_t r;
    r.x0 = real_x - width;
    r.y0 = real_y - width;
    r.x1 = real_x + real_dx + width;
    r.y1 = real_y + real_dy + width;
    blit_box_to_video(r);
}

void cell_pos_t::draw_clip(const adv_bitmap* bitmap, adv_color_rgb* rgb_map, unsigned rgb_max, unsigned aspectx, unsigned aspecty, double aspect_expand, const adv_color_rgb& background, bool clear_background)
{
    adv_pixel pixel = video_pixel_get(background.red, background.green, background.blue);
    (void)pixel;
    unsigned char* ptr = bitmap->ptr;
    int dw = bitmap->bytes_per_scanline;
    int dp = bitmap->bytes_per_pixel;
    int bmp_dx = bitmap->size_x;
    int bmp_dy = bitmap->size_y;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) {
        int t;
        t = dp; dp = dw; dw = t;
        t = bmp_dx; bmp_dx = bmp_dy; bmp_dy = t;
    }
    if (int_orientation & ADV_ORIENTATION_FLIP_X) { ptr = ptr + (bmp_dx-1) * dp; dp = - dp; }
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) { ptr = ptr + (bmp_dy-1) * dw; dw = - dw; }
    // CORRIGIDO: coordenadas com sinal (a celula pode estar parcialmente fora da tela).
    int dst_dx, dst_dy, dst_x, dst_y;
    dst_x = real_x; dst_y = real_y; dst_dx = real_dx; dst_dy = real_dy;
    unsigned rel_dx, rel_dy;
    compute_size(&rel_dx, &rel_dy, bitmap, aspectx, aspecty, aspect_expand);
    if (dst_dx > (int)rel_dx) {
        int pre_dx = (dst_dx - (int)rel_dx) / 2;
        int post_dx = (dst_dx - (int)rel_dx + 1) / 2;
        if (clear_background) {
            gen_clear_alpha(dst_x, dst_y, pre_dx, dst_dy, background);
            gen_clear_alpha(dst_x + pre_dx + (int)rel_dx, dst_y, post_dx, dst_dy, background);
        }
        dst_x += pre_dx; dst_dx = (int)rel_dx;
    }
    if (dst_dy > (int)rel_dy) {
        int pre_dy = (dst_dy - (int)rel_dy) / 2;
        int post_dy = (dst_dy - (int)rel_dy + 1) / 2;
        if (clear_background) {
            gen_clear_alpha(dst_x, dst_y, dst_dx, pre_dy, background);
            gen_clear_alpha(dst_x, dst_y + pre_dy + (int)rel_dy, dst_dx, post_dy, background);
        }
        dst_y += pre_dy; dst_dy = (int)rel_dy;
    }
    unsigned combine = VIDEO_COMBINE_Y_NONE;
    if (dst_dx < bmp_dx) combine |= VIDEO_COMBINE_X_MEAN;
    if (dst_dy < bmp_dy) combine |= VIDEO_COMBINE_Y_MEAN;
    // NOVO: se parte do video fica fora da tela, o quadro e' montado num bitmap
    // temporario e so a parte visivel e' copiada para o buffer de frente.
    clip_box_t vis = { dst_x, dst_y, dst_x + dst_dx, dst_y + dst_dy };
    if (!clip_box_and(vis, clip_box_screen()))
        return;
    bool inside = vis.x0 == dst_x && vis.y0 == dst_y && vis.x1 == dst_x + dst_dx && vis.y1 == dst_y + dst_dy;
    adv_bitmap* tmp = 0;
    unsigned char* target_ptr = video_foreground_buffer;
    unsigned target_line = video_buffer_line_size;
    int blit_x = dst_x;
    int blit_y = dst_y;
    if (!inside) {
        tmp = adv_bitmap_alloc(dst_dx, dst_dy, video_bytes_per_pixel());
        if (!tmp)
            return;
        target_ptr = tmp->ptr;
        target_line = tmp->bytes_per_scanline;
        blit_x = 0;
        blit_y = 0;
    }
    struct video_pipeline_struct pipeline;
    video_pipeline_init(&pipeline);
    video_pipeline_target(&pipeline, target_ptr, target_line, video_color_def());
    uint32 palette32[256];
    uint16 palette16[256];
    uint8 palette8[256];
    if (bitmap->bytes_per_pixel == 1) {
        for(unsigned i=0;i<rgb_max;++i) {
            adv_pixel p = video_pixel_get(rgb_map[i].red, rgb_map[i].green, rgb_map[i].blue);
            palette32[i] = p; palette16[i] = p; palette8[i] = p;
        }
        video_pipeline_palette8(&pipeline, dst_dx, dst_dy, bmp_dx, bmp_dy, dw, dp, palette8, palette16, palette32, combine);
    } else {
        adv_color_def def = adv_png_color_def(bitmap->bytes_per_pixel);
        video_pipeline_direct(&pipeline, dst_dx, dst_dy, bmp_dx, bmp_dy, dw, dp, def, combine);
    }
    video_pipeline_blit(&pipeline, blit_x, blit_y, ptr);
    video_pipeline_done(&pipeline);
    if (tmp) {
        unsigned bytes = video_bytes_per_pixel();
        for (int row = vis.y0; row < vis.y1; ++row) {
            memcpy(video_foreground_buffer + row * video_buffer_line_size + vis.x0 * bytes,
                   tmp->ptr + (size_t)(row - dst_y) * tmp->bytes_per_scanline + (size_t)(vis.x0 - dst_x) * bytes,
                   (size_t)(vis.x1 - vis.x0) * bytes);
        }
        adv_bitmap_free(tmp);
    }
}

void cell_pos_t::border(int width, const adv_color_rgb& color)
{
    int bx = real_x - width;
    int by = real_y - width;
    int bw = real_dx + width * 2;
    int bh = real_dy + width * 2;
    gen_clear_raw(bx, by, bw, width, color);
    gen_clear_raw(bx, by+bh-width, bw, width, color);
    gen_clear_raw(bx, by+width, width, bh-2*width, color);
    gen_clear_raw(bx+bw-width, by+width, width, bh-2*width, color);
}

// =============================================================================
// backdrop_data  — ESTA CLASSE TAMBÉM ESTAVA FALTANDO
// =============================================================================
class backdrop_data {
    adv_bitmap* map;
    resource res;
    unsigned target_dx;
    unsigned target_dy;
    unsigned aspectx;
    unsigned aspecty;
    bool has_alpha;
    unsigned ref_count;  // NOVO: contagem de referencias para compartilhamento entre carrosséis
    void icon_apply(adv_bitmap* bitmap, adv_bitmap* bitmap_mask, adv_color_rgb* rgb, unsigned* rgb_max, const adv_color_rgb& background);
    adv_bitmap* image_load(const resource& res, adv_color_rgb* rgb, unsigned* rgb_max, const adv_color_rgb& background);
    adv_bitmap* adapt(adv_bitmap* bitmap, adv_color_rgb* rgb, unsigned* rgb_max, unsigned dst_dx, unsigned dst_dy);
    // Prevent copying (resource management) - C++98 style
    backdrop_data(const backdrop_data&);
    backdrop_data& operator=(const backdrop_data&);
public:
    backdrop_data(const resource& Ares, unsigned Atarget_dx, unsigned Atarget_dy, unsigned Aaspectx, unsigned Aaspecty);
    ~backdrop_data();
    bool is_active() const { return map != 0; }
    const resource& res_get() const { return res; }
    const adv_bitmap* bitmap_get() const { return map; }
    unsigned target_dx_get() const { return target_dx; }
    unsigned target_dy_get() const { return target_dy; }
    unsigned aspectx_get() const { return aspectx; }
    unsigned aspecty_get() const { return aspecty; }
    bool has_alpha_get() const { return has_alpha; }
    void load(struct cell_pos_t* cell, const adv_color_rgb& background, double aspect_expand);
    // NOVO: gerenciamento de referencia para compartilhamento de imagens no carrossel
    void ref_inc() { ++ref_count; }
    unsigned ref_dec() { return --ref_count; }  // Retorna nova contagem; 0 = sem donos
    unsigned ref_get() const { return ref_count; }
    void ref_reset() { ref_count = 1; }  // Para backdrop_cache::take() definir novo dono
};

backdrop_data::backdrop_data(const resource& Ares, unsigned Atarget_dx, unsigned Atarget_dy, unsigned Aaspectx, unsigned Aaspecty)
    : res(Ares), target_dx(Atarget_dx), target_dy(Atarget_dy), aspectx(Aaspectx), aspecty(Aaspecty)
{
    map = 0; has_alpha = false; ref_count = 1;
}
backdrop_data::~backdrop_data() { if (map) adv_bitmap_free(map); }

void backdrop_data::icon_apply(adv_bitmap* bitmap, adv_bitmap* bitmap_mask, adv_color_rgb* rgb, unsigned* rgb_max, const adv_color_rgb& background)
{
    unsigned index;
    if (*rgb_max == 256) {
        unsigned count[256];
        for(unsigned i=0;i<256;++i) count[i] = 0;
        for(unsigned y=0;y<bitmap->size_y;++y) {
            uint8* line = adv_bitmap_line(bitmap, y);
            for(unsigned x=0;x<bitmap->size_x;++x) ++count[line[x]];
        }
        index = 0;
        for(unsigned i=0;i<256;++i) if (count[i] < count[index]) index = i;
        if (count[index] != 0) {
            unsigned substitute = 0;
            for(unsigned y=0;y<bitmap->size_y;++y) {
                uint8* line = adv_bitmap_line(bitmap, y);
                for(unsigned x=0;x<bitmap->size_x;++x) if (line[x] == index) line[x] = substitute;
            }
        }
    } else {
        index = *rgb_max; ++*rgb_max;
    }
    rgb[index].red = background.red;
    rgb[index].green = background.green;
    rgb[index].blue = background.blue;
    rgb[index].alpha = 0;
    for(unsigned y=0;y<bitmap->size_y;++y) {
        uint8* line = adv_bitmap_line(bitmap, y);
        uint8* line_mask = adv_bitmap_line(bitmap_mask, y);
        for(unsigned x=0;x<bitmap->size_x;++x) if (!line_mask[x]) line[x] = index;
    }
}

adv_bitmap* backdrop_data::image_load(const resource& image_res, adv_color_rgb* rgb, unsigned* rgb_max, const adv_color_rgb& background)
{
    string ext = file_ext(image_res.path_get());
    for (unsigned i = 0; i < ext.length(); ++i) ext[i] = (char)tolower((unsigned char)ext[i]);
    if (ext == ".png") {
        adv_fz* f = image_res.open();
        if (!f) return 0;
        adv_bitmap* bitmap = adv_bitmap_load_png(rgb, rgb_max, f);
        if (!bitmap) {
            fzclose(f);
            // NOVO: o decoder nativo so aceita alguns tipos de PNG (8 bits,
            // sem entrelacamento, etc). Para os demais (16 bits, tons de
            // cinza, entrelacado, 1/2/4 bits...) tenta o GDI+.
            log_std(("text: PNG nao suportado pelo decoder nativo, tentando GDI+: %s\n", image_res.path_get().c_str()));
            if (!image_res.is_collection()) {
                bitmap = adv_bitmap_load_gdiplus_file(cpath_export(image_res.path_get()));
            } else {
                adv_fz* f2 = image_res.open();
                if (f2) {
                    std::vector<unsigned char> raw;
                    if (fz_read_all(f2, raw))
                        bitmap = adv_bitmap_load_gdiplus_memory(&raw[0], raw.size());
                    fzclose(f2);
                }
            }
            if (!bitmap) return 0;
            has_alpha = true;
            return bitmap;
        }
        fzclose(f);
        if (bitmap->bytes_per_pixel == 4) has_alpha = true;
        return bitmap;
    }
    if (ext == ".pcx") {
        adv_fz* f = image_res.open();
        if (!f) return 0;
        adv_bitmap* bitmap = adv_bitmap_load_pcx(rgb, rgb_max, f);
        fzclose(f);
        return bitmap;
    }
    if (ext == ".ico") {
        adv_fz* f = image_res.open();
        if (!f) return 0;
        adv_bitmap* bitmap_mask;
        adv_bitmap* bitmap = adv_bitmap_load_icon(rgb, rgb_max, &bitmap_mask, f);
        if (!bitmap) { fzclose(f); return 0; }
        icon_apply(bitmap, bitmap_mask, rgb, rgb_max, background);
        adv_bitmap_free(bitmap_mask);
        fzclose(f);
        return bitmap;
    }
    if (is_gdiplus_ext(ext)) {
        adv_bitmap* bitmap = 0;
        if (image_res.is_collection()) {
            // NOVO: imagens GDI+ dentro de .zip (le para memoria)
            adv_fz* f = image_res.open();
            if (!f) return 0;
            std::vector<unsigned char> raw;
            if (fz_read_all(f, raw))
                bitmap = adv_bitmap_load_gdiplus_memory(&raw[0], raw.size());
            fzclose(f);
        } else {
            bitmap = adv_bitmap_load_gdiplus_file(cpath_export(image_res.path_get()));
        }
        if (bitmap) has_alpha = true;
        return bitmap;
    }
    if (is_video_ext(ext)) return 0;
    return 0;
}

adv_bitmap* backdrop_data::adapt(adv_bitmap* bitmap, adv_color_rgb* rgb, unsigned* rgb_max, unsigned dst_dx, unsigned dst_dy)
{
    if (!bitmap || dst_dx == 0 || dst_dy == 0 || bitmap->size_x == 0 || bitmap->size_y == 0)
        return 0;
    if (bitmap->bytes_per_pixel == 4) {
        has_alpha = true;
        adv_bitmap* out = adv_bitmap_alloc(dst_dx, dst_dy, 4);
        if (!out) return 0;
        unsigned srcW = bitmap->size_x;
        unsigned srcH = bitmap->size_y;
        int srcStride = bitmap->bytes_per_scanline;
        int dstStride = out->bytes_per_scanline;
        unsigned char* srcBase = (unsigned char*)bitmap->ptr;
        unsigned char* dstBase = (unsigned char*)out->ptr;
        bool flipXY = (int_orientation & ADV_ORIENTATION_FLIP_XY) != 0;
        bool flipX  = (int_orientation & ADV_ORIENTATION_FLIP_X)  != 0;
        bool flipY  = (int_orientation & ADV_ORIENTATION_FLIP_Y)  != 0;
        unsigned readW = flipXY ? srcH : srcW;
        unsigned readH = flipXY ? srcW : srcH;
        std::vector<unsigned> rx_tab(dst_dx);
        for (unsigned x = 0; x < dst_dx; ++x) {
            unsigned rx = (unsigned)((unsigned long long)x * readW / dst_dx);
            if (rx >= readW) rx = readW - 1;
            if (flipX) rx = readW - 1 - rx;
            rx_tab[x] = rx;
        }
        for (unsigned y = 0; y < dst_dy; ++y) {
            unsigned ry = (unsigned)((unsigned long long)y * readH / dst_dy);
            if (ry >= readH) ry = readH - 1;
            if (flipY) ry = readH - 1 - ry;
            unsigned char* dstLine = dstBase + (size_t)y * dstStride;
            if (flipXY) {
                unsigned sx = ry;
                for (unsigned x = 0; x < dst_dx; ++x) {
                    unsigned sy = rx_tab[x];
                    const unsigned char* srcPx = srcBase + (size_t)sy * srcStride + (size_t)sx * 4;
                    dstLine[x*4+0] = srcPx[2];
                    dstLine[x*4+1] = srcPx[1];
                    dstLine[x*4+2] = srcPx[0];
                    dstLine[x*4+3] = srcPx[3];
                }
            } else {
                const unsigned char* srcLine = srcBase + (size_t)ry * srcStride;
                for (unsigned x = 0; x < dst_dx; ++x) {
                    unsigned sx = rx_tab[x];
                    dstLine[x*4+0] = srcLine[sx*4+2];
                    dstLine[x*4+1] = srcLine[sx*4+1];
                    dstLine[x*4+2] = srcLine[sx*4+0];
                    dstLine[x*4+3] = srcLine[sx*4+3];
                }
            }
        }
        return out;
    }
    unsigned char* ptr = bitmap->ptr;
    int dw = bitmap->bytes_per_scanline;
    int dp = bitmap->bytes_per_pixel;
    int dx = bitmap->size_x;
    int dy = bitmap->size_y;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) {
        int t; t = dp; dp = dw; dw = t; t = dx; dx = dy; dy = t;
    }
    if (int_orientation & ADV_ORIENTATION_FLIP_X) { ptr = ptr + (dx-1) * dp; dp = - dp; }
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) { ptr = ptr + (dy-1) * dw; dw = - dw; }
    unsigned combine = VIDEO_COMBINE_Y_NONE;
    if (dst_dx < dx) combine |= VIDEO_COMBINE_X_MEAN;
    if (dst_dy < dy) combine |= VIDEO_COMBINE_Y_MEAN;
    adv_bitmap* raw_bitmap = adv_bitmap_alloc(dst_dx, dst_dy, video_bytes_per_pixel());
    struct video_pipeline_struct pipeline;
    video_pipeline_init(&pipeline);
    video_pipeline_target(&pipeline, raw_bitmap->ptr, raw_bitmap->bytes_per_scanline, video_color_def());
    uint32 palette32[256];
    uint16 palette16[256];
    uint8 palette8[256];
    if (bitmap->bytes_per_pixel == 1) {
        for(unsigned i=0;i<*rgb_max;++i) {
            adv_pixel p = video_pixel_get(rgb[i].red, rgb[i].green, rgb[i].blue);
            palette32[i] = p; palette16[i] = p; palette8[i] = p;
        }
        video_pipeline_palette8(&pipeline, dst_dx, dst_dy, dx, dy, dw, dp, palette8, palette16, palette32, combine);
    } else {
        adv_color_def def = adv_png_color_def(bitmap->bytes_per_pixel);
        video_pipeline_direct(&pipeline, dst_dx, dst_dy, dx, dy, dw, dp, def, combine);
    }
    video_pipeline_blit(&pipeline, 0, 0, ptr);
    video_pipeline_done(&pipeline);
    return raw_bitmap;
}

void backdrop_data::load(struct cell_pos_t* cell, const adv_color_rgb& background, double aspect_expand)
{
    if (map) return;
    adv_color_rgb rgb[256];
    unsigned rgb_max;
    adv_bitmap* bitmap = image_load(res_get(), rgb, &rgb_max, background);
    if (!bitmap) return;
    unsigned dst_dx, dst_dy;
    cell->compute_size(&dst_dx, &dst_dy, bitmap, aspectx, aspecty, aspect_expand);
    adv_bitmap* scaled_bitmap = adapt(bitmap, rgb, &rgb_max, dst_dx, dst_dy);
    adv_bitmap_free(bitmap);
    if (!scaled_bitmap) return;
    map = scaled_bitmap;
}

// =============================================================================
// backdrop_cache  — ESTA CLASSE TAMBÉM ESTAVA FALTANDO
// =============================================================================
class backdrop_cache {
    unsigned max;
    list<backdrop_data*> bag;
public:
    backdrop_cache(unsigned Amax);
    ~backdrop_cache();
    void reduce();
    void free(backdrop_data* data);
    backdrop_data* take(const resource& res, unsigned dx, unsigned dy);
    backdrop_data* alloc(const resource& res, unsigned dx, unsigned dy, unsigned aspectx, unsigned aspecty);
};

backdrop_cache::backdrop_cache(unsigned Amax) { max = Amax; }
backdrop_cache::~backdrop_cache() { for(list<backdrop_data*>::iterator i=bag.begin();i!=bag.end();++i) delete *i; }
void backdrop_cache::reduce()
{
    while (bag.size() > max) {
        list<backdrop_data*>::iterator i = bag.end();
        --i;
        backdrop_data* data = *i;
        bag.erase(i);
        delete data;
    }
}
void backdrop_cache::free(backdrop_data* data)
{
    if (data) {
        if (data->ref_dec() == 0) {
            // Ultima referencia liberada: decide se guarda no cache ou deleta
            if (data->is_active())
                bag.insert(bag.begin(), data);  // Guarda no cache para reuso (ref_count fica 0)
            else
                delete data;  // Nao tem bitmap carregado: deleta
        }
        // Se ref_count > 0, ainda ha outros donos (ex: outras celulas do carrossel): nao faz nada
    }
}
// NOVO: devolve um item ja existente no cache (ou 0 se nao houver).
backdrop_data* backdrop_cache::take(const resource& res, unsigned dx, unsigned dy)
{
    for(list<backdrop_data*>::iterator i=bag.begin();i!=bag.end();++i) {
        if ((*i)->res_get() == res && dx == (*i)->target_dx_get() && dy == (*i)->target_dy_get()) {
            backdrop_data* data = *i;
            bag.erase(i);
            data->ref_reset();  // Novo dono: contagem = 1
            return data;
        }
    }
    return 0;
}
backdrop_data* backdrop_cache::alloc(const resource& res, unsigned dx, unsigned dy, unsigned aspectx, unsigned aspecty)
{
    backdrop_data* data = take(res, dx, dy);
    if (data) return data;
    return new backdrop_data(res, dx, dy, aspectx, aspecty);  // Construtor ja define ref_count = 1
}

// =============================================================================
// mp4_audio  (inalterado)
// =============================================================================
class mp4_audio {
    IMFSourceReaderMin* reader;
    HWAVEOUT hwo;
    HANDLE   thread;
    volatile LONG stopFlag;
    volatile LONG lastVideoTick;
    bool ok;
    static DWORD WINAPI threadProc(LPVOID self) { ((mp4_audio*)self)->run(); return 0; }
    void run();
    // Prevent copying (resource management) - C++98 style
    mp4_audio(const mp4_audio&);
    mp4_audio& operator=(const mp4_audio&);
public:
    mp4_audio() : reader(0), hwo(0), thread(0), stopFlag(0), lastVideoTick(0), ok(false) {}
    ~mp4_audio() { close(); }
    bool open(const std::string& path);
    void close();
    void touch() { InterlockedExchange(&lastVideoTick, (LONG)GetTickCount()); }
};

void mp4_audio::run()
{
    const int BUF_SIZE = 32768;
    const int NBUF = 4;
    WAVEHDR hdrs[NBUF];
    std::vector<unsigned char> bufs[NBUF];
    for (int i = 0; i < NBUF; ++i) {
        memset(&hdrs[i], 0, sizeof(WAVEHDR));
        bufs[i].resize(BUF_SIZE);
        hdrs[i].lpData = (LPSTR)&bufs[i][0];
        hdrs[i].dwBufferLength = 0;
        waveOutPrepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
        hdrs[i].dwFlags |= WHDR_DONE;
    }
    int idx = 0;
    DWORD streamIdx = 0, flags = 0;
    LONGLONG ts = 0;
    while (InterlockedCompareExchange(&stopFlag, 0, 0) == 0) {
        DWORD lastTick = (DWORD)InterlockedCompareExchange(&lastVideoTick, 0, 0);
        if (GetTickCount() - lastTick > 500) { Sleep(5); continue; }
        while ((hdrs[idx].dwFlags & WHDR_DONE) == 0 && InterlockedCompareExchange(&stopFlag, 0, 0) == 0) {
            lastTick = (DWORD)InterlockedCompareExchange(&lastVideoTick, 0, 0);
            if (GetTickCount() - lastTick > 500) break;
            Sleep(3);
        }
        if (InterlockedCompareExchange(&stopFlag, 0, 0) != 0) break;
        lastTick = (DWORD)InterlockedCompareExchange(&lastVideoTick, 0, 0);
        if (GetTickCount() - lastTick > 500) continue;
        waveOutUnprepareHeader(hwo, &hdrs[idx], sizeof(WAVEHDR));
        hdrs[idx].dwFlags = 0;
        DWORD filled = 0;
        while (filled < (DWORD)BUF_SIZE && InterlockedCompareExchange(&stopFlag, 0, 0) == 0) {
            IMFSampleMin* sample = 0;
            flags = 0; ts = 0;
            HRESULT hr = reader->ReadSample(mf_guids::MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, &streamIdx, &flags, &ts, &sample);
            if (FAILED(hr)) { InterlockedExchange(&stopFlag, 1); break; }
            if (flags & mf_guids::MF_SOURCE_READERF_ENDOFSTREAM) {
                if (sample) sample->Release();
                InterlockedExchange(&stopFlag, 1); break;
            }
            if (!sample) { Sleep(2); continue; }
            IMFMediaBufferMin* buf = 0;
            if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buf)) && buf) {
                unsigned char* pdata = 0;
                DWORD maxLen = 0, curLen = 0;
                if (SUCCEEDED(buf->Lock(&pdata, &maxLen, &curLen))) {
                    DWORD toCopy = curLen;
                    if (filled + toCopy > (DWORD)BUF_SIZE) toCopy = BUF_SIZE - filled;
                    memcpy(&bufs[idx][0] + filled, pdata, toCopy);
                    filled += toCopy;
                    buf->Unlock();
                }
                buf->Release();
            }
            sample->Release();
        }
        if (filled == 0) break;
        hdrs[idx].dwBufferLength = filled;
        hdrs[idx].dwFlags = 0;
        waveOutPrepareHeader(hwo, &hdrs[idx], sizeof(WAVEHDR));
        waveOutWrite(hwo, &hdrs[idx], sizeof(WAVEHDR));
        idx = (idx + 1) % NBUF;
    }
    waveOutReset(hwo);
    for (int i = 0; i < NBUF; ++i) waveOutUnprepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
}

bool mp4_audio::open(const std::string& path)
{
    close();
    if (!mf_com::pMFCreateWaveFormatExFromMFMediaType || !mf_com::pCoTaskMemFree) return false;
    int wlen = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, 0, 0);
    if (wlen <= 0) return false;
    wchar_t* wpath = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, wpath, wlen);
    IMFAttributesMin* attrs = 0;
    mf_com::pMFCreateAttributes(&attrs, 1);
    HRESULT hr = mf_com::pMFCreateSourceReaderFromURL(wpath, attrs, &reader);
    delete[] wpath;
    if (attrs) attrs->Release();
    if (FAILED(hr) || !reader) return false;
    reader->SetStreamSelection(mf_guids::MF_SOURCE_READER_ALL_STREAMS, FALSE);
    hr = reader->SetStreamSelection(mf_guids::MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    if (FAILED(hr)) { close(); return false; }
    IMFMediaTypeMin* nativeAudio = 0;
    hr = reader->GetNativeMediaType(mf_guids::MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, &nativeAudio);
    if (FAILED(hr) || !nativeAudio) { close(); return false; }
    nativeAudio->Release();
    IMFMediaTypeMin* outType = 0;
    mf_com::pMFCreateMediaType(&outType);
    if (!outType) { close(); return false; }
    outType->SetGUID(mf_guids::MF_MT_MAJOR_TYPE, mf_guids::MFMediaType_Audio);
    outType->SetGUID(mf_guids::MF_MT_SUBTYPE, mf_guids::MFAudioFormat_PCM);
    hr = reader->SetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, outType);
    outType->Release();
    if (FAILED(hr)) { close(); return false; }
    IMFMediaTypeMin* actualType = 0;
    reader->GetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_AUDIO_STREAM, &actualType);
    if (!actualType) { close(); return false; }
    WAVEFORMATEX* wfx = 0;
    UINT32 wfxSize = 0;
    hr = mf_com::pMFCreateWaveFormatExFromMFMediaType(actualType, &wfx, &wfxSize, 0);
    actualType->Release();
    if (FAILED(hr) || !wfx) { close(); return false; }
    MMRESULT mmr = waveOutOpen(&hwo, WAVE_MAPPER, wfx, 0, 0, CALLBACK_NULL);
    mf_com::pCoTaskMemFree(wfx);
    if (mmr != MMSYSERR_NOERROR) { hwo = 0; close(); return false; }
    InterlockedExchange(&stopFlag, 0);
    InterlockedExchange(&lastVideoTick, (LONG)GetTickCount());
    thread = CreateThread(0, 0, threadProc, this, 0, 0);
    if (!thread) { waveOutClose(hwo); hwo = 0; close(); return false; }
    ok = true;
    return true;
}
void mp4_audio::close()
{
    InterlockedExchange(&stopFlag, 1);
    if (thread) {
        if (hwo) waveOutReset(hwo);
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
        thread = 0;
    }
    if (hwo) { waveOutClose(hwo); hwo = 0; }
    if (reader) { reader->Release(); reader = 0; }
    ok = false;
}

// =============================================================================
// mp4_reader — CORRIGIDO
// =============================================================================
class mp4_reader {
    IMFSourceReaderMin* reader;
    bool     eof;
    int      eosSeen;
    unsigned emptyReads;
    unsigned width;
    unsigned height;
    int      stride;
    LONGLONG frameDuration;
    mp4_audio*  audio;
    std::string audioPath;
    bool        audioStarted;
    unsigned    consecutiveFailures;
    unsigned    successfulFrames;
    bool        invalid;
    LONGLONG    first_timestamp;
    LONGLONG    last_timestamp;
    LONGLONG    current_timestamp;
    adv_bitmap* frame_bitmap;
    // Prevent copying (resource management) - C++98 style
    mp4_reader(const mp4_reader&);
    mp4_reader& operator=(const mp4_reader&);
public:
    mp4_reader() : reader(0), eof(false), eosSeen(0), emptyReads(0),
                   width(0), height(0), stride(0), frameDuration(0),
                   audio(0), audioStarted(false),
                   consecutiveFailures(0), successfulFrames(0), invalid(false),
                   first_timestamp(-1), last_timestamp(-1), current_timestamp(-1),
                   frame_bitmap(0) {}
    ~mp4_reader() { close(); }
    bool open(const std::string& path);
    void close();
    bool restart();
    adv_bitmap* read_frame();
    unsigned frame_duration_ms() const {
        LONGLONG fd = frameDuration;
        if (fd == 0) fd = 400000;
        return (unsigned)(fd / 10000);
    }
    bool is_eof() const { return eof; }
    bool is_invalid() const { return invalid; }
    LONGLONG first_ts() const { return first_timestamp; }
    LONGLONG current_ts() const { return current_timestamp; }
    bool has_timestamp() const { return first_timestamp >= 0 && current_timestamp >= 0; }
};

void mp4_reader::close()
{
    if (audio) { delete audio; audio = 0; }
    audioStarted = false;
    audioPath.clear();
    if (reader) { reader->Release(); reader = 0; }
    eof = false;
    eosSeen = 0;
    emptyReads = 0;
    width = height = 0;
    stride = 0;
    frameDuration = 0;
    consecutiveFailures = 0;
    successfulFrames    = 0;
    first_timestamp = -1;
    last_timestamp = -1;
    current_timestamp = -1;
    if (frame_bitmap) { adv_bitmap_free(frame_bitmap); frame_bitmap = 0; }
}

bool mp4_reader::restart()
{
    if (invalid) return false;
    std::string path = audioPath;
    if (path.empty()) return false;
    close();
    return open(path);
}

bool mp4_reader::open(const std::string& path)
{
    if (invalid) return false;
    close();
    if (!mf_init_once()) return false;

    int wlen = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, 0, 0);
    if (wlen <= 0) return false;
    wchar_t* wpath = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, wpath, wlen);

    IMFAttributesMin* attrs = 0;
    HRESULT hr = mf_com::pMFCreateAttributes(&attrs, 2);
    if (SUCCEEDED(hr) && attrs) {
        attrs->SetUINT32(mf_guids::MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, FALSE);
        attrs->SetUINT32(mf_guids::MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    }
    hr = mf_com::pMFCreateSourceReaderFromURL(wpath, attrs, &reader);
    delete[] wpath;
    if (attrs) attrs->Release();
    if (FAILED(hr) || !reader) { close(); return false; }

    hr = reader->SetStreamSelection(mf_guids::MF_SOURCE_READER_ALL_STREAMS, FALSE);
    hr = reader->SetStreamSelection(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
    if (FAILED(hr)) { close(); return false; }

    IMFMediaTypeMin* nativeType = 0;
    hr = reader->GetNativeMediaType(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &nativeType);
    if (FAILED(hr) || !nativeType) { close(); return false; }

    UINT64 frameSizeVal = 0;
    if (SUCCEEDED(nativeType->GetUINT64(mf_guids::MF_MT_FRAME_SIZE, &frameSizeVal))) {
        width  = (unsigned)(frameSizeVal >> 32);
        height = (unsigned)(frameSizeVal & 0xFFFFFFFFULL);
    }
    UINT64 frameRateVal = 0;
    if (SUCCEEDED(nativeType->GetUINT64(mf_guids::MF_MT_FRAME_RATE, &frameRateVal))) {
        unsigned num = (unsigned)(frameRateVal >> 32);
        unsigned den = (unsigned)(frameRateVal & 0xFFFFFFFFULL);
        if (num > 0 && den > 0) frameDuration = 10000000LL * den / num;
    }
    nativeType->Release();
    nativeType = 0;

    if (width == 0 || height == 0) { close(); return false; }

    IMFMediaTypeMin* outType = 0;
    hr = mf_com::pMFCreateMediaType(&outType);
    if (FAILED(hr) || !outType) { close(); return false; }
    outType->SetGUID(mf_guids::MF_MT_MAJOR_TYPE, mf_guids::MFMediaType_Video);
    outType->SetGUID(mf_guids::MF_MT_SUBTYPE, mf_guids::MFVideoFormat_RGB32);
    UINT64 outSize = ((UINT64)width << 32) | (UINT64)height;
    outType->SetUINT64(mf_guids::MF_MT_FRAME_SIZE, outSize);
    hr = reader->SetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, outType);
    if (FAILED(hr)) {
        outType->SetGUID(mf_guids::MF_MT_SUBTYPE, mf_guids::MFVideoFormat_ARGB32);
        hr = reader->SetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, outType);
    }
    outType->Release();
    outType = 0;
    if (FAILED(hr)) { close(); return false; }

    IMFMediaTypeMin* actualType = 0;
    hr = reader->GetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, &actualType);
    if (SUCCEEDED(hr) && actualType) {
        UINT64 awh = 0;
        if (SUCCEEDED(actualType->GetUINT64(mf_guids::MF_MT_FRAME_SIZE, &awh))) {
            unsigned aw = (unsigned)(awh >> 32);
            unsigned ah = (unsigned)(awh & 0xFFFFFFFFULL);
            if (aw > 0 && ah > 0) { width = aw; height = ah; }
        }
        UINT32 s32 = 0;
        if (SUCCEEDED(actualType->GetUINT32(mf_guids::MF_MT_DEFAULT_STRIDE, &s32))) {
            stride = (int)s32;
        }
        if (frameDuration == 0) {
            UINT64 frVal = 0;
            if (SUCCEEDED(actualType->GetUINT64(mf_guids::MF_MT_FRAME_RATE, &frVal))) {
                unsigned num = (unsigned)(frVal >> 32);
                unsigned den = (unsigned)(frVal & 0xFFFFFFFFULL);
                if (num > 0 && den > 0) frameDuration = 10000000LL * den / num;
            }
        }
        actualType->Release();
    }
    if (stride == 0) stride = (int)(width * 4);

    audioPath = path;
    audioStarted = false;
    eof = false;
    eosSeen = 0;
    emptyReads = 0;
    consecutiveFailures = 0;
    successfulFrames    = 0;
    return true;
}

adv_bitmap* mp4_reader::read_frame()
{
    if (!reader || eof) return 0;

    if (!audioStarted && !audioPath.empty()) {
        audioStarted = true;
        audio = new mp4_audio();
        if (!audio->open(audioPath)) { delete audio; audio = 0; }
    }
    if (audio) audio->touch();

    DWORD streamIdx = 0, flags = 0;
    LONGLONG timestamp = 0;
    IMFSampleMin* sample = 0;

    HRESULT hr = reader->ReadSample(
        mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM,
        0, &streamIdx, &flags, &timestamp, &sample);

    if (FAILED(hr)) {
        eof = true;
        if (sample) sample->Release();
        if (successfulFrames == 0) invalid = true;
        return 0;
    }
    if (flags & mf_guids::MF_SOURCE_READERF_ENDOFSTREAM) {
        eof = true;
        if (sample) sample->Release();
        if (successfulFrames == 0) invalid = true;
        return 0;
    }
    // CORRECAO (video distorcido/"rolando"): o formato de saida mudou no meio
    // do stream (resolucao/stride). Rele o tipo atual antes de copiar o frame.
    if (flags & mf_guids::MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
        IMFMediaTypeMin* curType = 0;
        if (SUCCEEDED(reader->GetCurrentMediaType(mf_guids::MF_SOURCE_READER_FIRST_VIDEO_STREAM, &curType)) && curType) {
            UINT64 cwh = 0;
            if (SUCCEEDED(curType->GetUINT64(mf_guids::MF_MT_FRAME_SIZE, &cwh))) {
                unsigned cw = (unsigned)(cwh >> 32);
                unsigned ch = (unsigned)(cwh & 0xFFFFFFFFULL);
                if (cw > 0 && ch > 0) { width = cw; height = ch; }
            }
            UINT32 cs32 = 0;
            if (SUCCEEDED(curType->GetUINT32(mf_guids::MF_MT_DEFAULT_STRIDE, &cs32)))
                stride = (int)cs32;
            else
                stride = (int)(width * 4);
            curType->Release();
        }
    }

    if (!sample) {
        ++consecutiveFailures;
        ++emptyReads;
        if (consecutiveFailures >= 60) {
            eof = true;
            if (successfulFrames == 0) invalid = true;
        }
        return 0;
    }

    IMFMediaBufferMin* buffer = 0;
    hr = sample->ConvertToContiguousBuffer(&buffer);
    if (FAILED(hr) || !buffer) {
        sample->Release();
        ++consecutiveFailures;
        if (consecutiveFailures >= 60) {
            eof = true;
            if (successfulFrames == 0) invalid = true;
        }
        return 0;
    }

    unsigned char* data = 0;
    DWORD maxLen = 0, curLen = 0;
    hr = buffer->Lock(&data, &maxLen, &curLen);
    if (FAILED(hr)) {
        buffer->Release();
        sample->Release();
        ++consecutiveFailures;
        if (consecutiveFailures >= 60) {
            eof = true;
            if (successfulFrames == 0) invalid = true;
        }
        return 0;
    }

    if (!frame_bitmap || frame_bitmap->size_x != width || frame_bitmap->size_y != height) {
        if (frame_bitmap) { adv_bitmap_free(frame_bitmap); frame_bitmap = 0; }
        frame_bitmap = adv_bitmap_alloc(width, height, 3);
        if (!frame_bitmap) {
            buffer->Unlock();
            buffer->Release();
            sample->Release();
            ++consecutiveFailures;
            if (consecutiveFailures >= 60) {
                eof = true;
                if (successfulFrames == 0) invalid = true;
            }
            return 0;
        }
    }

    unsigned char* src = data;
    unsigned char* dst = frame_bitmap->ptr;
    unsigned dstStride = frame_bitmap->bytes_per_scanline;
    int absStride = stride < 0 ? -stride : stride;
    bool bottomUp = (stride < 0);

    // CORRECAO (video distorcido/"rolando"): o stride declarado no tipo de
    // midia nem sempre coincide com o buffer real (padding de linha quando a
    // largura nao e multipla de 16, etc). O tamanho real do buffer e a fonte
    // mais confiavel: stride real = bytes do buffer / altura.
    {
        unsigned minStride = width * 4;
        if (absStride < (int)minStride)
            absStride = (int)minStride;
        if (height > 0 && curLen >= minStride * height && (curLen % height) == 0) {
            unsigned bufStride = curLen / height;
            if (bufStride >= minStride)
                absStride = (int)bufStride;
        }
    }
    // Protecao contra leitura alem do buffer (frame truncado).
    unsigned rowsAvail = absStride > 0 ? (unsigned)(curLen / (DWORD)absStride) : 0;
    if (rowsAvail < height) {
        // Frame incompleto: descarta em vez de exibir lixo.
        buffer->Unlock();
        buffer->Release();
        sample->Release();
        ++consecutiveFailures;
        if (consecutiveFailures >= 60) {
            eof = true;
            if (successfulFrames == 0) invalid = true;
        }
        return 0;
    }

    for (unsigned y = 0; y < height; ++y) {
        unsigned srcY = bottomUp ? (height - 1 - y) : y;
        unsigned char* srcLine = src + (size_t)srcY * absStride;
        unsigned char* dstLine = dst + (size_t)y * dstStride;
        for (unsigned x = 0; x < width; ++x) {
            dstLine[x*3+0] = srcLine[x*4+2];
            dstLine[x*3+1] = srcLine[x*4+1];
            dstLine[x*3+2] = srcLine[x*4+0];
        }
    }

    buffer->Unlock();
    buffer->Release();
    sample->Release();

    if (first_timestamp < 0) {
        first_timestamp = timestamp;
    } else if (frameDuration == 0 && last_timestamp >= 0) {
        LONGLONG delta = timestamp - last_timestamp;
        if (delta > 0 && delta < 10000000LL) frameDuration = delta;
    }
    last_timestamp = timestamp;
    current_timestamp = timestamp;

    consecutiveFailures = 0;
    ++successfulFrames;
    emptyReads = 0;
    return frame_bitmap;
}

// =============================================================================
// clip_data — CORRIGIDO
// =============================================================================
class clip_data {
    bool active;
    bool running;
    bool waiting;
    resource res;
    adv_fz* f;
    mp4_reader* mp4;
    target_clock_t wait;
    unsigned count;
    target_clock_t start_time;
    unsigned frame_index;
    // Prevent copying (resource management) - C++98 style
    clip_data(const clip_data&);
    clip_data& operator=(const clip_data&);
public:
    clip_data(const resource& Ares);
    ~clip_data();
    void start();
    void rewind();
    adv_bitmap* load(adv_color_rgb* rgb_map, unsigned* rgb_max);
    bool is_waiting();
    bool is_old();
    bool is_first();
    bool is_active();
    const resource& res_get() const { return res; }
};

clip_data::clip_data(const resource& Ares)
{
    f = 0;
    mp4 = 0;
    active = true;
    running = false;
    waiting = true;
    res = Ares;
    count = 0;
    start_time = 0;
    frame_index = 0;
}

clip_data::~clip_data()
{
    if (f) fzclose(f);
    if (mp4) delete mp4;
}

void clip_data::rewind()
{
    if (f) { fzclose(f); f = 0; }
    if (mp4) { delete mp4; mp4 = 0; }
    active = true;
    running = false;
    waiting = true;
    count = 0;
    start_time = 0;
    frame_index = 0;
}

void clip_data::start()
{
    if (!active) rewind();
    waiting = false;
    if (running) return;
    running = true;
    start_time = target_clock();
    frame_index = 0;
    wait = start_time;
}

bool clip_data::is_first() { return count == 1; }
bool clip_data::is_waiting() { return waiting; }
bool clip_data::is_active() { return active && running; }

bool clip_data::is_old()
{
    if (!active || !running) return false;
    if (!f && !mp4) return true;
    if (target_clock() > wait) return true;
    return false;
}

adv_bitmap* clip_data::load(adv_color_rgb* rgb_map, unsigned* rgb_max)
{
    if (!active) return 0;
    std::string ext = file_ext(res.path_get());

    if (is_video_ext(ext)) {
        if (!mp4) {
            if (!res.is_present()) { active = false; return 0; }
            mp4 = new mp4_reader();
            if (!mp4->open(cpath_export(res.path_get()))) {
                delete mp4;
                mp4 = 0;
                active = false;
                return 0;
            }
            count = 0;
            frame_index = 0;
            start_time = target_clock();
        }

        adv_bitmap* bmp = mp4->read_frame();

        if (!bmp && mp4->is_eof()) {
            if (mp4->is_invalid()) { active = false; return 0; }
            if (g_video_loop) {
                if (mp4->restart()) {
                    count = 0;
                    frame_index = 0;
                    start_time = target_clock();
                    bmp = mp4->read_frame();
                } else {
                    active = false;
                    return 0;
                }
            } else {
                active = false;
                return 0;
            }
        }

        if (!bmp) {
            ++frame_index;
            target_clock_t next;
            if (mp4->has_timestamp() && mp4->current_ts() >= mp4->first_ts()) {
                LONGLONG rel = mp4->current_ts() - mp4->first_ts();
                next = start_time + (target_clock_t)(rel * TARGET_CLOCKS_PER_SEC / 10000000LL);
            } else {
                unsigned ms = mp4->frame_duration_ms();
                if (ms == 0) ms = 40;
                next = start_time + (target_clock_t)(frame_index * ms * TARGET_CLOCKS_PER_SEC / 1000);
            }
            if (next <= target_clock())
                next = target_clock() + TARGET_CLOCKS_PER_SEC / 100;
            wait = next;
            return 0;
        }

        ++count;
        ++frame_index;

        target_clock_t next;
        if (mp4->has_timestamp() && mp4->current_ts() >= mp4->first_ts()) {
            LONGLONG rel = mp4->current_ts() - mp4->first_ts();
            next = start_time + (target_clock_t)(rel * TARGET_CLOCKS_PER_SEC / 10000000LL);
        } else {
            unsigned ms = mp4->frame_duration_ms();
            if (ms == 0) ms = 40;
            next = start_time + (target_clock_t)(frame_index * ms * TARGET_CLOCKS_PER_SEC / 1000);
        }
        if (next < target_clock()) next = target_clock();
        wait = next;
        return bmp;
    }

    if (!f) {
        f = res.open();
        if (!f) { active = false; f = 0; return 0; }
        wait = target_clock();
        count = 0;
    }
    active = false;
    return 0;
}

// =============================================================================
// clip_cache — inalterado
// =============================================================================
class clip_cache {
    unsigned max;
    list<clip_data*> bag;
public:
    clip_cache(unsigned Amax);
    ~clip_cache();
    void reduce();
    void free(clip_data* data);
    clip_data* alloc(const resource& res);
};

clip_cache::clip_cache(unsigned Amax) { max = Amax; }
clip_cache::~clip_cache()
{
    for(list<clip_data*>::iterator i=bag.begin();i!=bag.end();++i) delete *i;
}
void clip_cache::reduce()
{
    while (bag.size() > 0) {
        list<clip_data*>::iterator i = bag.end();
        --i;
        clip_data* data = *i;
        bag.erase(i);
        delete data;
    }
}
void clip_cache::free(clip_data* data)
{
    if (data) {
        if (max) bag.insert(bag.begin(), data);
        else delete data;
    }
}
clip_data* clip_cache::alloc(const resource& res)
{
    for(list<clip_data*>::iterator i=bag.begin();i!=bag.end();++i) {
        if ((*i)->res_get() == res) {
            clip_data* data = *i;
            bag.erase(i);
            return data;
        }
    }
    return new clip_data(res);
}

// =============================================================================
// cell_t e cell_manager
// =============================================================================
struct cell_t {
    cell_pos_t pos;
    backdrop_data* data;
    clip_data* cdata;
    unsigned caspectx;
    unsigned caspecty;
    unsigned image_aspectx;
    unsigned image_aspecty;
    resource last;
    bool highlight;
    bool redraw;
    bool pulse;
    // NOVO: celula de carrossel (icon_carousel / marquee_carousel). O
    // carregamento delas segue o orcamento por quadro (ver backdrop_update)
    // e reaproveita o bitmap da vizinha quando a imagem muda de celula
    // (ver backdrop_set); a imagem anterior continua na tela ate a nova
    // carregar, por isso elas nao ficam em branco na rolagem rapida.
    bool carousel;
    // NOVO (v4): celula do jogo selecionado (offset 0 no layout). O
    // carregamento dela e' urgente: nao entra no orcamento por quadro
    // (ver backdrop_update), para a arte selecionada nunca ficar parada
    // atras das outras. Nao tem efeito visual (diferente de highlight,
    // que desenha a caixa do cursor em backdrop_box()); e' so prioridade
    // de carga, marcada pelo menu via int_backdrop_current_set().
    bool current;
    int pulse_base_x, pulse_base_y, pulse_base_dx, pulse_base_dy;
    int pulse_x, pulse_y, pulse_dx, pulse_dy;
    target_clock_t pulse_last;
    // NOVO: spinner (imagem fixa com um unico pulso de deslocamento a cada rolagem).
    bool spinner;
    bool spinner_vertical;
    bool spinner_active;
    int spinner_base_x, spinner_base_y, spinner_base_dx, spinner_base_dy;
    int spinner_cur_x, spinner_cur_y;
    target_clock_t spinner_start;
    target_clock_t spinner_last;
};

// NOVO: parametros do movimento do spinner.
#define SPINNER_DURATION_SEC 0.22          // duracao de um pulso (ida e volta)
#define SPINNER_AMPLITUDE_PERCENT 6        // deslocamento maximo, em % da dimensao no sentido do movimento
#define SPINNER_AMPLITUDE_MIN 3            // deslocamento minimo, em pixels

#define CELL_MAX 512

class cell_manager {
    class backdrop_cache* int_backdrop_cache;
    class clip_cache* int_clip_cache;
    unsigned backdrop_mac;
    std::vector<cell_t> backdrop_map;
    int_color backdrop_missing_color;
    int_color backdrop_box_color;
    unsigned backdrop_outline;
    unsigned backdrop_cursor;
    double backdrop_expand_factor;
    bool multiclip;
    int pulse_size_multiplier;          // NOVO: amplitude do pulso (1 = padrao, 2 = dobro...)
    double spinner_pulse_multiplier;    // NOVO: deslocamento do spinner (1 = padrao, 2 = dobro...)
    int force_load_passes;              // NOVO: primeiras passadas que carregam as imagens mesmo com tecla pressionada
    target_clock_t backdrop_box_last;
    // NOVO: borda cintilante da lista de texto (list_cintilar).
    bool list_cintilar;
    bool list_cintilar_phase;
    int list_cintilar_x, list_cintilar_y, list_cintilar_dx, list_cintilar_dy, list_cintilar_width;
    adv_color_rgb list_cintilar_fg, list_cintilar_bg;
    void list_cintilar_draw();
    bool idle_update(int index);
    bool pulse_update(int index);
    bool spinner_update(int index);     // NOVO
    // NOVO: composicao de imagens sobrepostas (ver comentario em clip_box_t).
    cell_pos_t cell_draw_pos(int index) const;
    clip_box_t cell_box(int index) const;
    bool cell_overlaps_other(int index, const clip_box_t& cbox) const;
    void draw_cell_bitmap(int index, const cell_pos_t& ppos);
    void paint_cell(int index, const clip_box_t& clip);
    void compose_area(const clip_box_t& area, int pass_index);
    void animation_present(int index, const clip_box_t& old_box);
    void reset_pulse(int index);
    unsigned idle_iterator;
    // NOVO (v5): rotacao da carga (ver backdrop_load_pass) e tempo gasto
    // decodificando imagens nao-urgentes neste quadro (ver backdrop_load).
    unsigned load_cursor;
    target_clock_t load_spent;

public:
    cell_manager(const int_color& Abackdrop_missing_color, const int_color& Abackdrop_box_color,
                 unsigned Amac, unsigned Ainc, unsigned outline, unsigned cursor,
                 double expand_factor, bool Amulticlip);
    ~cell_manager();
    unsigned size() const { return backdrop_mac; }
    void pos_set(int index, int x, int y, int dx, int dy);
    void pulse_set(int index, bool state);
    void pulse_size_set(int multiplier);      // NOVO: 1 = padrao, 2 = dobro, 3 = triplo...
    void spinner_pulse_set(double multiplier);// NOVO: 1 = padrao, 2 = dobro, 3 = triplo...
    void load_pass_done();              // NOVO: chamado ao fim de cada int_update_pre()
    void carousel_set(int index, bool state);
    void current_set(int index, bool state);      // NOVO (v4): marca a celula do jogo selecionado
    void spinner_set(int index, bool vertical);   // NOVO
    void spinner_kick();                          // NOVO
    void backdrop_set(int index, const resource& res, bool highlight, unsigned aspectx, unsigned aspecty);
    void backdrop_clear(int index, bool highlight);
    bool backdrop_load(int index, bool load_drain);   // NOVO (v5): carrega a imagem, sem desenhar
    void backdrop_load_pass(bool load_drain);         // NOVO (v5): carga em rotacao, antes do desenho
    void backdrop_update(int index, int* dirty_y = 0, bool load_drain = true);
    unsigned backdrop_topline(int index);
    void backdrop_box();
    void list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width, const int_color& color);   // NOVO
    void list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width);                           // NOVO
    void list_cintilar_color_set(const int_color& color);                                                     // NOVO
    const int_color& list_cintilar_color_get() const;                                                         // NOVO
    void backdrop_redraw_all();
    void clip_set(int index, const resource& res, unsigned aspectx, unsigned aspecty, bool restart);
    void clip_clear(int index);
    void clip_start(int index);
    bool clip_is_active(int index);
    void reduce();
    bool idle();
};

unsigned cell_manager::backdrop_topline(int index)
{
    return backdrop_map[index].pos.real_y - backdrop_outline;
}

cell_manager::cell_manager(const int_color& Abackdrop_missing_color, const int_color& Abackdrop_box_color,
                           unsigned Amac, unsigned Ainc, unsigned outline, unsigned cursor,
                           double expand_factor, bool Amulticlip)
{
    backdrop_box_last = 0;
    list_cintilar = false;              // NOVO: desligado por padrao (comportamento original)
    list_cintilar_phase = false;
    list_cintilar_x = list_cintilar_y = list_cintilar_dx = list_cintilar_dy = 0;
    list_cintilar_width = 1;
    list_cintilar_fg = COLOR_MENU_SELECT.foreground;
    list_cintilar_bg = COLOR_MENU_SELECT.background;
    backdrop_missing_color = Abackdrop_missing_color;
    backdrop_box_color = Abackdrop_box_color;
    backdrop_outline = outline;
    backdrop_cursor = cursor;
    backdrop_expand_factor = expand_factor;
    backdrop_mac = Amac;
    backdrop_map.resize(backdrop_mac);
    int_backdrop_cache = new backdrop_cache(backdrop_mac*4 + Ainc + 32);
    multiclip = Amulticlip;
    pulse_size_multiplier = 1;          // NOVO: valor padrao (comportamento original)
    spinner_pulse_multiplier = 1.0;     // NOVO: valor padrao (comportamento original)
    force_load_passes = 2;              // NOVO: o primeiro quadro de um menu recem-criado sempre carrega as imagens
    if (multiclip) int_clip_cache = new clip_cache(backdrop_mac);
    else int_clip_cache = new clip_cache(0);
    for(unsigned i=0;i<backdrop_mac;++i) {
        backdrop_map[i].data = 0;
        backdrop_map[i].cdata = 0;
        backdrop_map[i].last = resource();
        backdrop_map[i].highlight = false;
        backdrop_map[i].redraw = true;
        backdrop_map[i].pulse = false;
        backdrop_map[i].carousel = false;
        backdrop_map[i].current = false;
        backdrop_map[i].image_aspectx = backdrop_map[i].image_aspecty = 0;
        backdrop_map[i].pulse_base_x = backdrop_map[i].pulse_base_y = 0;
        backdrop_map[i].pulse_base_dx = backdrop_map[i].pulse_base_dy = 0;
        backdrop_map[i].pulse_x = backdrop_map[i].pulse_y = 0;
        backdrop_map[i].pulse_dx = backdrop_map[i].pulse_dy = 0;
        backdrop_map[i].pulse_last = 0;
        backdrop_map[i].spinner = false;
        backdrop_map[i].spinner_vertical = false;
        backdrop_map[i].spinner_active = false;
        backdrop_map[i].spinner_base_x = backdrop_map[i].spinner_base_y = 0;
        backdrop_map[i].spinner_base_dx = backdrop_map[i].spinner_base_dy = 0;
        backdrop_map[i].spinner_cur_x = backdrop_map[i].spinner_cur_y = 0;
        backdrop_map[i].spinner_start = 0;
        backdrop_map[i].spinner_last = 0;
    }
    idle_iterator = 0;
    load_cursor = 0;
    load_spent = 0;
}

cell_manager::~cell_manager()
{
    for(unsigned i=0;i<backdrop_mac;++i) {
        if (backdrop_map[i].data) int_backdrop_cache->free(backdrop_map[i].data);
        backdrop_map[i].data = 0;
        if (backdrop_map[i].cdata) delete backdrop_map[i].cdata;
        backdrop_map[i].cdata = 0;
    }
    delete int_backdrop_cache;
    int_backdrop_cache = 0;
    delete int_clip_cache;
    int_clip_cache = 0;
}

void cell_manager::backdrop_redraw_all()
{
    for(unsigned i=0;i<backdrop_mac;++i) backdrop_map[i].redraw = true;
}

static void compute_cell_pos(cell_pos_t& pos, int x, int y, int dx, int dy, unsigned outline)
{
    pos.x = pos.real_x = x + (int)outline;
    pos.y = pos.real_y = y + (int)outline;
    pos.dx = pos.real_dx = dx - 2*(int)outline;
    pos.dy = pos.real_dy = dy - 2*(int)outline;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) {
        swap(pos.real_x, pos.real_y);
        swap(pos.real_dx, pos.real_dy);
    }
    if (int_orientation & ADV_ORIENTATION_FLIP_X)
        pos.real_x = (int)video_size_x() - pos.real_x - pos.real_dx;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y)
        pos.real_y = (int)video_size_y() - pos.real_y - pos.real_dy;
}

static adv_bitmap* scale_bitmap_fast(const adv_bitmap* src, unsigned dst_dx, unsigned dst_dy)
{
    if (!src || dst_dx == 0 || dst_dy == 0)
        return 0;
    unsigned bpp = src->bytes_per_pixel;
    adv_bitmap* out = adv_bitmap_alloc(dst_dx, dst_dy, bpp);
    if (!out)
        return 0;
    unsigned srcW = src->size_x;
    unsigned srcH = src->size_y;
    int srcStride = src->bytes_per_scanline;
    int dstStride = out->bytes_per_scanline;
    const unsigned char* srcBase = (const unsigned char*)src->ptr;
    unsigned char* dstBase = (unsigned char*)out->ptr;
    std::vector<unsigned> sx_tab(dst_dx);
    for (unsigned x = 0; x < dst_dx; ++x) {
        unsigned sx = (unsigned)((unsigned long long)x * srcW / dst_dx);
        if (sx >= srcW) sx = srcW - 1;
        sx_tab[x] = sx;
    }
    for (unsigned y = 0; y < dst_dy; ++y) {
        unsigned sy = (unsigned)((unsigned long long)y * srcH / dst_dy);
        if (sy >= srcH) sy = srcH - 1;
        const unsigned char* srcLine = srcBase + (size_t)sy * srcStride;
        unsigned char* dstLine = dstBase + (size_t)y * dstStride;
        if (bpp == 4) {
            const uint32* s32 = (const uint32*)srcLine;
            uint32* d32 = (uint32*)dstLine;
            for (unsigned x = 0; x < dst_dx; ++x)
                d32[x] = s32[sx_tab[x]];
        } else if (bpp == 2) {
            const uint16* s16 = (const uint16*)srcLine;
            uint16* d16 = (uint16*)dstLine;
            for (unsigned x = 0; x < dst_dx; ++x)
                d16[x] = s16[sx_tab[x]];
        } else if (bpp == 3) {
            for (unsigned x = 0; x < dst_dx; ++x) {
                unsigned sx = sx_tab[x];
                dstLine[x*3+0] = srcLine[sx*3+0];
                dstLine[x*3+1] = srcLine[sx*3+1];
                dstLine[x*3+2] = srcLine[sx*3+2];
            }
        } else {
            for (unsigned x = 0; x < dst_dx; ++x)
                dstLine[x] = srcLine[sx_tab[x]];
        }
    }
    return out;
}

void cell_manager::pos_set(int index, int x, int y, int dx, int dy)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    cell_t* back = &backdrop_map[index];
    cell_pos_t new_pos;
    compute_cell_pos(new_pos, x, y, dx, dy, backdrop_outline);
    bool same_size = back->pos.real_dx > 0 && back->pos.real_dy > 0
        && back->pos.real_dx == new_pos.real_dx
        && back->pos.real_dy == new_pos.real_dy;

    back->pulse = false;
    back->pulse_base_x = x;
    back->pulse_base_y = y;
    back->pulse_base_dx = dx;
    back->pulse_base_dy = dy;
    back->pulse_x = x;
    back->pulse_y = y;
    back->pulse_dx = dx;
    back->pulse_dy = dy;
    back->pulse_last = 0;

    if (same_size) {
        back->pos = new_pos;
        back->redraw = true;
        return;
    }

    int_backdrop_cache->free(back->data);
    back->data = 0;
    int_clip_cache->free(back->cdata);
    back->cdata = 0;
    back->last = resource();
    back->highlight = false;
    back->redraw = true;
    back->pos = new_pos;
}

void cell_manager::pulse_set(int index, bool state)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    cell_t* back = &backdrop_map[index];
    back->pulse = state;
    back->pulse_x = back->pulse_base_x;
    back->pulse_y = back->pulse_base_y;
    back->pulse_dx = back->pulse_base_dx;
    back->pulse_dy = back->pulse_base_dy;
    back->pulse_last = 0;
}

// NOVO: amplitude do pulso (1 = comportamento atual, 2 = dobro, 3 = triplo...).
void cell_manager::pulse_size_set(int multiplier)
{
    if (multiplier < 1) multiplier = 1;
    if (multiplier > 100) multiplier = 100;         // trava de seguranca contra valores absurdos
    pulse_size_multiplier = multiplier;
}

// NOVO: conta as passadas de atualizacao que tinham imagens (ver force_load_passes).
void cell_manager::load_pass_done()
{
    if (force_load_passes <= 0)
        return;
    for (unsigned i = 0; i < backdrop_mac; ++i) {
        if (backdrop_map[i].data) {
            --force_load_passes;
            return;
        }
    }
}

// NOVO: tamanho do deslocamento do spinner (1 = comportamento atual, 2 = dobro...).
void cell_manager::spinner_pulse_set(double multiplier)
{
    if (!(multiplier >= 1.0)) multiplier = 1.0;     // tambem trata NaN
    if (multiplier > 100.0) multiplier = 100.0;     // trava de seguranca contra valores absurdos
    spinner_pulse_multiplier = multiplier;
}

void cell_manager::carousel_set(int index, bool state)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    backdrop_map[index].carousel = state;
}

// NOVO (v4): marca a celula como sendo do jogo selecionado. So prioridade
// de carregamento (ver backdrop_update); nao desenha nada.
void cell_manager::current_set(int index, bool state)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    backdrop_map[index].current = state;
}

// NOVO: marca a celula como spinner. A geometria base e' a que int_backdrop_pos()
// acabou de registrar (guardada em pulse_base_*).
void cell_manager::spinner_set(int index, bool vertical)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    cell_t* back = &backdrop_map[index];
    back->spinner = true;
    back->spinner_vertical = vertical;
    back->spinner_active = false;
    back->spinner_base_x = back->pulse_base_x;
    back->spinner_base_y = back->pulse_base_y;
    back->spinner_base_dx = back->pulse_base_dx;
    back->spinner_base_dy = back->pulse_base_dy;
    back->spinner_cur_x = back->spinner_base_x;
    back->spinner_cur_y = back->spinner_base_y;
    back->spinner_start = 0;
    back->spinner_last = 0;
}

// NOVO: dispara (ou reinicia) o pulso de todos os spinners.
void cell_manager::spinner_kick()
{
    target_clock_t now = target_clock();
    for(unsigned i=0;i<backdrop_mac;++i) {
        cell_t* back = &backdrop_map[i];
        if (back->spinner && back->spinner_base_dx > 0 && back->spinner_base_dy > 0) {
            back->spinner_active = true;
            back->spinner_start = now;
            back->spinner_last = 0;
        }
    }
}

void cell_manager::reset_pulse(int index)
{
    cell_t* back = &backdrop_map[index];
    if (!back->pulse || (back->pulse_dx == back->pulse_base_dx && back->pulse_dy == back->pulse_base_dy))
        return;
    clip_box_t old_box = cell_box(index);
    back->pulse_x = back->pulse_base_x;
    back->pulse_y = back->pulse_base_y;
    back->pulse_dx = back->pulse_base_dx;
    back->pulse_dy = back->pulse_base_dy;
    back->pulse_last = 0;
    if (cell_overlaps_other(index, old_box))
        compose_area(old_box, -1);
    else
        restore_box_from_background(old_box);
    back->redraw = true;
}

void cell_manager::backdrop_set(int index, const resource& res, bool highlight, unsigned aspectx, unsigned aspecty)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    cell_t* back = &backdrop_map[index];
    back->image_aspectx = aspectx;
    back->image_aspecty = aspecty;
    unsigned dx = back->pos.dx > 0 ? (unsigned)back->pos.dx : 0;
    unsigned dy = back->pos.dy > 0 ? (unsigned)back->pos.dy : 0;
    if (back->data
        && back->last == res
        && back->data->res_get() == res
        && back->data->target_dx_get() == dx
        && back->data->target_dy_get() == dy
        && back->data->aspectx_get() == aspectx
        && back->data->aspecty_get() == aspecty) {
        if (back->highlight != highlight) {
            back->highlight = highlight;
            back->redraw = true;
        }
        return;
    }
    backdrop_data* prev_data = back->data;
    int_backdrop_cache->free(prev_data);
    back->data = 0;
    backdrop_data* nd = int_backdrop_cache->take(res, dx, dy);
    if (!nd && back->carousel) {
        // NOVO: no carrossel, ao rolar a lista cada celula passa a mostrar a
        // imagem que a celula vizinha estava mostrando. Em vez de decodificar
        // a imagem de novo, reaproveita o bitmap ja carregado da vizinha.
        // CORRIGIDO: compartilha o backdrop_data (incrementa ref_count) em vez
        // de roubar (zerar o ponteiro da vizinha), o que fazia a vizinha
        // recarregar a imagem e travava o carrossel em rolagem rapida.
        for(unsigned j=0;j<backdrop_mac;++j) {
            if ((int)j == index) continue;
            backdrop_data* d = backdrop_map[j].data;
            if (backdrop_map[j].carousel && d && d->res_get() == res
                && d->target_dx_get() == dx
                && d->target_dy_get() == dy) {
                nd = d;
                nd->ref_inc();  // Compartilha: incrementa contagem de referencias
                // Nao zera backdrop_map[j].data nem força redraw da vizinha
                break;
            }
        }
    }
    if (!nd)
        nd = new backdrop_data(res, dx, dy, aspectx, aspecty);
    back->data = nd;
    reset_pulse(index);
    if (back->last == res && nd == prev_data) {
        if (back->highlight != highlight) {
            back->highlight = highlight;
            back->redraw = true;
        }
    } else {
        back->last = res;
        back->highlight = highlight;
        back->redraw = true;
    }
}

void cell_manager::backdrop_clear(int index, bool highlight)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    int_backdrop_cache->free(backdrop_map[index].data);
    backdrop_map[index].data = 0;
    if (!backdrop_map[index].last.is_valid()) {
        if (backdrop_map[index].highlight != highlight) {
            backdrop_map[index].highlight = highlight;
            backdrop_map[index].redraw = true;
        }
    } else {
        reset_pulse(index);
        backdrop_map[index].last = resource();
        backdrop_map[index].highlight = highlight;
        backdrop_map[index].redraw = true;
    }
}

// NOVO: video_clear recortado na tela (celula com parte fora do campo visivel).
static void video_clear_clipped(int x, int y, int dx, int dy, adv_pixel pixel)
{
    clip_box_t r = { x, y, x + dx, y + dy };
    if (!clip_box_and(r, clip_box_screen()))
        return;
    video_clear(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0, pixel);
}

static void box(int x, int y, int dx, int dy, int width, const adv_color_rgb& color)
{
    adv_pixel pixel = video_pixel_get(color.red, color.green, color.blue);
    video_clear_clipped(x, y, dx, width, pixel);
    video_clear_clipped(x, y+dy-width, dx, width, pixel);
    video_clear_clipped(x, y+width, width, dy-2*width, pixel);
    video_clear_clipped(x+dx-width, y+width, width, dy-2*width, pixel);
}

// NOVO: define (a cada quadro) o retangulo da borda cintilante da lista.
void cell_manager::list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width, const int_color& color)
{
    list_cintilar = enabled && dx > 0 && dy > 0 && width > 0;
    list_cintilar_x = x;
    list_cintilar_y = y;
    list_cintilar_dx = dx;
    list_cintilar_dy = dy;
    list_cintilar_width = width;
    list_cintilar_fg = color.foreground;
    list_cintilar_bg = color.background;
}

void cell_manager::list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width)
{
    list_cintilar = enabled && dx > 0 && dy > 0 && width > 0;
    list_cintilar_x = x;
    list_cintilar_y = y;
    list_cintilar_dx = dx;
    list_cintilar_dy = dy;
    list_cintilar_width = width;
}

void cell_manager::list_cintilar_color_set(const int_color& color)
{
    list_cintilar_fg = color.foreground;
    list_cintilar_bg = color.background;
}

const int_color& cell_manager::list_cintilar_color_get() const
{
    static int_color c;
    c.foreground = list_cintilar_fg;
    c.background = list_cintilar_bg;
    return c;
}

// NOVO: desenha a borda da lista, alternando a cor a cada chamada. Como em
// backdrop_box(), a chamada vem de int_update_post() e do idle() (a cada 50 ms).
void cell_manager::list_cintilar_draw()
{
    if (!list_cintilar) return;
    // coordenadas logicas -> reais (mesma regra de int_clear() e pos_set()).
    int x = list_cintilar_x, y = list_cintilar_y;
    int dx = list_cintilar_dx, dy = list_cintilar_dy;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) {
        swap(x, y);
        swap(dx, dy);
    }
    if (int_orientation & ADV_ORIENTATION_FLIP_X)
        x = (int)video_size_x() - dx - x;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y)
        y = (int)video_size_y() - dy - y;
    int w = list_cintilar_width;
    if (w * 2 > dx) w = dx / 2;
    if (w * 2 > dy) w = dy / 2;
    if (w < 1) return;
    clip_box_t vis = { x, y, x + dx, y + dy };
    if (clip_box_and(vis, clip_box_screen())) {
        video_write_lock();
        box(x, y, dx, dy, w, list_cintilar_phase ? list_cintilar_bg : list_cintilar_fg);
        video_write_unlock(vis.x0, vis.y0, vis.x1 - vis.x0, vis.y1 - vis.y0, 0);
    }
    list_cintilar_phase = !list_cintilar_phase;
}

void cell_manager::backdrop_box()
{
    list_cintilar_draw();   // NOVO: borda cintilante da lista (list_cintilar)
    if (!backdrop_cursor) return;
    for(unsigned i=0;i<backdrop_mac;++i) {
        struct cell_t* back = &backdrop_map[i];
        if (back->highlight) {
            // CORRIGIDO: coordenadas com sinal e recorte na tela.
            int x = back->pos.real_x - (int)backdrop_outline;
            int y = back->pos.real_y - (int)backdrop_outline;
            int dx = back->pos.real_dx + 2*(int)backdrop_outline;
            int dy = back->pos.real_dy + 2*(int)backdrop_outline;
            clip_box_t vis = { x, y, x + dx, y + dy };
            if (clip_box_and(vis, clip_box_screen())) {
                video_write_lock();
                box(x, y, dx, dy, backdrop_cursor, backdrop_box_color.foreground);
                video_write_unlock(vis.x0, vis.y0, vis.x1 - vis.x0, vis.y1 - vis.y0, 0);
            }
            adv_color_rgb c = backdrop_box_color.foreground;
            backdrop_box_color.foreground = backdrop_box_color.background;
            backdrop_box_color.background = c;
        }
    }
}

cell_pos_t cell_manager::cell_draw_pos(int index) const
{
    const cell_t* back = &backdrop_map[index];
    if (back->pulse && back->pulse_dx > 0 && back->pulse_dy > 0
        && (back->pulse_x != back->pulse_base_x || back->pulse_y != back->pulse_base_y
            || back->pulse_dx != back->pulse_base_dx || back->pulse_dy != back->pulse_base_dy)) {
        cell_pos_t ppos;
        compute_cell_pos(ppos, back->pulse_x, back->pulse_y, back->pulse_dx, back->pulse_dy, backdrop_outline);
        return ppos;
    }
    return back->pos;
}

void cell_manager::draw_cell_bitmap(int index, const cell_pos_t& ppos)
{
    cell_t* back = &backdrop_map[index];
    const adv_bitmap* bmp = back->data->bitmap_get();
    if (ppos.real_dx != back->pos.real_dx || ppos.real_dy != back->pos.real_dy) {
        unsigned smw = back->pos.real_dx > 0 ? (unsigned)((double)bmp->size_x * ppos.real_dx / back->pos.real_dx + 0.5) : bmp->size_x;
        unsigned smh = back->pos.real_dy > 0 ? (unsigned)((double)bmp->size_y * ppos.real_dy / back->pos.real_dy + 0.5) : bmp->size_y;
        if (smw < 1) smw = 1;
        if (smh < 1) smh = 1;
        if (smw > (unsigned)ppos.real_dx) smw = (unsigned)ppos.real_dx;
        if (smh > (unsigned)ppos.real_dy) smh = (unsigned)ppos.real_dy;
        adv_bitmap* scaled = scale_bitmap_fast(bmp, smw, smh);
        if (scaled) {
            const_cast<cell_pos_t&>(ppos).draw_backdrop(scaled, backdrop_missing_color.background, back->data->has_alpha_get());
            adv_bitmap_free(scaled);
            return;
        }
    }
    const_cast<cell_pos_t&>(ppos).draw_backdrop(bmp, backdrop_missing_color.background, back->data->has_alpha_get());
}

// Orcamento de decodificacao por quadro (v3): tempo maximo gasto
// carregando (decodificando + reescalando) imagens NAO-urgentes em um
// int_update_pre(). Antes, cada quadro carregava TODAS as celulas
// pendentes de uma vez — dezenas de PNGs por passo ao rolar rapido, e o
// quadro travava. Agora o carregamento para no orcamento e o resto
// continua nos quadros seguintes, sem apagar a celula: a imagem anterior
// continua na tela ate a nova carregar. O spinner, a celula selecionada
// (current) e as primeiras passadas de um menu recem-criado sempre
// carregam, e quando a rolagem para (load_drain) tudo carrega no quadro.
// (v5) O orcamento e' tempo ACUMULADO de decodificacao (load_spent), nao
// relogio de parede a partir do inicio do quadro: as cargas urgentes nao
// comem o orcamento das outras — na v4, um decode lento da arte
// selecionada estourava o prazo e as demais celulas nao carregavam nada
// naquele quadro, e a roleta voltava a travar.
#define BACKDROP_LOAD_BUDGET (TARGET_CLOCKS_PER_SEC / 100) // ~10 ms por quadro

// Tenta carregar a imagem da celula, sem desenhar. Devolve false quando o
// carregamento foi adiado pelo orcamento (a celula mantem a imagem
// anterior e tenta de novo no proximo quadro). As cargas urgentes nao
// somam em load_spent: o orcamento limita so as demais.
bool cell_manager::backdrop_load(int index, bool load_drain)
{
    struct cell_t* back = &backdrop_map[index];
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    if (!back->data || back->data->bitmap_get())
        return true;
    // NOVO: celulas de carrossel sao urgentes (prioridade de carga durante rolagem rapida)
    bool urgent = back->spinner || back->current || back->carousel || force_load_passes > 0 || load_drain;
    if (!urgent && load_spent > BACKDROP_LOAD_BUDGET)
        return false;
    target_clock_t t0 = target_clock();
    back->data->load(&back->pos, backdrop_missing_color.background, backdrop_expand_factor);
    if (!urgent)
        load_spent += target_clock() - t0;
    return true;
}

// (v5) Fase de carga em rotacao, antes do desenho: carrega as imagens
// comecando de load_cursor, para nenhuma celula ficar sistematicamente
// por ultimo na ordem dos indices e travar enquanto as outras andam.
// Para na primeira celula adiada (load_cursor fica nela, para tentar
// primeiro no proximo quadro); as ja carregadas avancam o cursor.
// O desenho continua na ordem dos indices (em backdrop_update), para a
// copia progressiva do quadro continuar valida.
void cell_manager::backdrop_load_pass(bool load_drain)
{
    if (backdrop_mac == 0)
        return;
    load_spent = 0;
    for (unsigned n = 0; n < backdrop_mac; ++n) {
        unsigned i = (load_cursor + n) % backdrop_mac;
        struct cell_t* back = &backdrop_map[i];
        if (!back->data || back->data->bitmap_get())
            continue;
        if (!backdrop_load((int)i, load_drain)) {
            load_cursor = i;
            return;
        }
        load_cursor = (i + 1) % backdrop_mac;
    }
    load_cursor = 0;
}

void cell_manager::backdrop_update(int index, int* dirty_y, bool load_drain)
{
    struct cell_t* back = &backdrop_map[index];
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    if (!backdrop_load(index, load_drain))
        return;
    if (back->redraw) {
        // NOVO: se a celula se sobrepoe a outra, a area inteira e' recomposta
        // na ordem de empilhamento (indice). Sem isso, redesenhar so esta
        // celula apagava/cobria as vizinhas e a transparencia furava a de baixo.
        if (!(back->data == 0 && start_emu)) {
            clip_box_t cbox = cell_box(index);
            if (cell_overlaps_other(index, cbox)) {
                if (!back->data || back->data->bitmap_get())
                    back->redraw = false;
                compose_area(cbox, index);
                if (dirty_y && cbox.y0 < *dirty_y)
                    *dirty_y = cbox.y0 < 0 ? 0 : cbox.y0;
                return;
            }
        }
        cell_pos_t ppos = cell_draw_pos(index);
        if (back->data) {
            if (back->data->bitmap_get()) {
                back->redraw = false;
                // NOVO: imagem com transparencia nao limpa as margens da celula
                // (quando a imagem e' menor que a janela); restaura o fundo antes
                // para nao sobrar a imagem/cor anterior nessas margens.
                if (back->data->has_alpha_get())
                    ppos.restore_area(0);
                draw_cell_bitmap(index, ppos);
            } else {
                back->redraw = false;
                ppos.clear(backdrop_missing_color.background);
            }
        } else if (start_emu) {
            back->redraw = false;
        } else {
            back->redraw = false;
            ppos.clear(backdrop_missing_color.background);
        }
        if (backdrop_outline && !back->spinner)
            ppos.border(backdrop_outline, backdrop_missing_color.foreground);
    }
}

// NOVO: retangulo da celula na tela (com o contorno), em coordenadas fisicas.
clip_box_t cell_manager::cell_box(int index) const
{
    cell_pos_t ppos = cell_draw_pos(index);
    clip_box_t r;
    r.x0 = ppos.real_x - (int)backdrop_outline;
    r.y0 = ppos.real_y - (int)backdrop_outline;
    r.x1 = ppos.real_x + ppos.real_dx + (int)backdrop_outline;
    r.y1 = ppos.real_y + ppos.real_dy + (int)backdrop_outline;
    return r;
}

// NOVO: alguma outra celula (visivel na tela) toca este retangulo?
bool cell_manager::cell_overlaps_other(int index, const clip_box_t& cbox) const
{
    clip_box_t area = cbox;
    if (!clip_box_and(area, clip_box_screen()))
        return false;
    for (unsigned j = 0; j < backdrop_mac; ++j) {
        if ((int)j == index)
            continue;
        clip_box_t b = cell_box((int)j);
        if (clip_box_and(b, area))
            return true;
    }
    return false;
}

// NOVO: pinta uma celula (imagem, margens e contorno) recortada em 'clip',
// misturando com alpha SOBRE o que ja esta no buffer de frente.
void cell_manager::paint_cell(int index, const clip_box_t& clip)
{
    cell_t* back = &backdrop_map[index];
    cell_pos_t ppos = cell_draw_pos(index);
    g_draw_clip = clip;
    g_draw_clip_active = true;
    g_over_foreground = true;
    if (back->data && back->data->bitmap_get()) {
        draw_cell_bitmap(index, ppos);
    } else if (back->data || !start_emu) {
        ppos.clear(backdrop_missing_color.background);
    }
    if (backdrop_outline && !back->spinner)
        ppos.border(backdrop_outline, backdrop_missing_color.foreground);
    g_over_foreground = false;
    g_draw_clip_active = false;
}

// NOVO: restaura a area a partir do fundo e repinta, na ordem de empilhamento,
// todas as celulas que a tocam (cada uma recortada na area).
// pass_index >= 0: chamada de dentro de int_update_pre(); celulas ainda nao
// processadas e sem bitmap carregado sao puladas (serao pintadas na vez delas).
void cell_manager::compose_area(const clip_box_t& area_in, int pass_index)
{
    clip_box_t area = area_in;
    if (!clip_box_and(area, clip_box_screen()))
        return;
    restore_box_from_background(area);
    for (unsigned i = 0; i < backdrop_mac; ++i) {
        clip_box_t b = cell_box((int)i);
        if (!clip_box_and(b, area))
            continue;
        cell_t* c = &backdrop_map[i];
        if (pass_index >= 0 && (int)i > pass_index && c->data && !c->data->bitmap_get() && c->redraw)
            continue;
        paint_cell((int)i, b);
    }
}

// NOVO: mostra um quadro de animacao (pulso/spinner): recompoe a uniao da area
// antiga com a nova, na ordem de empilhamento, e envia tudo ao video de uma vez
// (sem quadro intermediario mostrando so o fundo).
void cell_manager::animation_present(int index, const clip_box_t& old_box)
{
    cell_t* back = &backdrop_map[index];
    // Carrega o bitmap na nova geometria (a pintura e' feita por compose_area).
    if (back->data)
        back->data->load(&back->pos, backdrop_missing_color.background, backdrop_expand_factor);
    if (!back->data || back->data->bitmap_get())
        back->redraw = false;
    clip_box_t dirty = old_box;
    clip_box_t new_box = cell_box(index);
    if (new_box.x0 < dirty.x0) dirty.x0 = new_box.x0;
    if (new_box.y0 < dirty.y0) dirty.y0 = new_box.y0;
    if (new_box.x1 > dirty.x1) dirty.x1 = new_box.x1;
    if (new_box.y1 > dirty.y1) dirty.y1 = new_box.y1;
    if (!clip_box_and(dirty, clip_box_screen()))
        return;
    compose_area(dirty, -1);
    blit_box_to_video(dirty);
}

void cell_manager::reduce()
{
    if (int_backdrop_cache) int_backdrop_cache->reduce();
    if (int_clip_cache) int_clip_cache->reduce();
}

bool cell_manager::idle_update(int index)
{
    if (scraper_is_running()) return false;
    adv_color_rgb rgb_map[256];
    unsigned rgb_max;
    cell_t* cell = &backdrop_map[index];
    clip_data* clip = cell->cdata;
    if (!clip) return false;
    if (!clip->is_old()) return false;
    adv_bitmap* bitmap = clip->load(rgb_map, &rgb_max);
    if (!bitmap) {
        cell->redraw = true;
        backdrop_update(index);
#ifdef USE_MULTICLIP_WHOLE
        if (!multiclip)
#endif
            cell->pos.redraw();
        return false;
    }
    cell->pos.draw_clip(bitmap, rgb_map, rgb_max, cell->caspectx, cell->caspecty,
                        backdrop_expand_factor, backdrop_missing_color.background,
                        clip->is_first());
#ifdef USE_MULTICLIP_WHOLE
    if (!multiclip)
#endif
        cell->pos.redraw();
    // CORRIGIDO: bitmap agora pertence ao mp4_reader (frame_bitmap reusado).
    // NÃO liberar aqui - adv_bitmap_free(bitmap) foi REMOVIDO.
    play_poll();
    return true;
}

bool cell_manager::pulse_update(int index)
{
    cell_t* back = &backdrop_map[index];
    if (!back->pulse || back->pulse_base_dx <= 0 || back->pulse_base_dy <= 0)
        return false;
    if (event_is_nav_held() || event_peek() != EVENT_NONE)
        return false;
    if (!back->data || !back->data->bitmap_get())
        return false;

    target_clock_t now = target_clock();
    target_clock_t interval = TARGET_CLOCKS_PER_SEC / 25;
    if (back->pulse_last && now - back->pulse_last < interval)
        return false;
    back->pulse_last = now;

    target_clock_t period = TARGET_CLOCKS_PER_SEC + TARGET_CLOCKS_PER_SEC * 4 / 5;
    if (period <= 0) return false;
    double phase = (double)(now % period) * 6.283185307179586 / (double)period;
    // Respiracao suave: escala de 100% a (100 + 3,5 * pulse_size_multiplier)%,
    // voltando ao tamanho original. 1 = comportamento atual.
    double scale = 1.0 + 0.0175 * pulse_size_multiplier * (1.0 - cos(phase));
    int dx = (int)(back->pulse_base_dx * scale + 0.5);
    int dy = (int)(back->pulse_base_dy * scale + 0.5);
    int x = back->pulse_base_x - (dx - back->pulse_base_dx) / 2;
    int y = back->pulse_base_y - (dy - back->pulse_base_dy) / 2;

    if (x == back->pulse_x && y == back->pulse_y &&
        dx == back->pulse_dx && dy == back->pulse_dy)
        return false;

    // Mantem pos/data no tamanho base (sem re-decodificar a imagem do disco)
    // e recompoe apenas a uniao das areas antiga e nova usando o bitmap em RAM.
    clip_box_t old_box = cell_box(index);
    back->pulse_x = x;
    back->pulse_y = y;
    back->pulse_dx = dx;
    back->pulse_dy = dy;
    animation_present(index, old_box);
    return true;
}

// NOVO: um quadro da animacao do spinner. O movimento e' meio seno (sai da
// posicao base, vai ao maximo e volta), sem mudar o tamanho da imagem. A
// redesenho segue o mesmo esquema de pulse_update(): restaura o fundo, move a
// celula e envia um unico blit para a uniao das areas antiga e nova.
bool cell_manager::spinner_update(int index)
{
    cell_t* back = &backdrop_map[index];
    if (!back->spinner || !back->spinner_active
        || back->spinner_base_dx <= 0 || back->spinner_base_dy <= 0)
        return false;

    target_clock_t now = target_clock();
    if (back->spinner_last && now - back->spinner_last < TARGET_CLOCKS_PER_SEC / 60)
        return false;
    back->spinner_last = now;

    double t = 0.0;
    if (now > back->spinner_start)
        t = (double)(now - back->spinner_start) / ((double)TARGET_CLOCKS_PER_SEC * SPINNER_DURATION_SEC);
    bool finished = t >= 1.0;
    double s = finished ? 0.0 : sin(3.14159265358979 * t);
    if (finished) back->spinner_active = false;

    int dim = back->spinner_vertical ? back->spinner_base_dy : back->spinner_base_dx;
    int amp_base = dim * SPINNER_AMPLITUDE_PERCENT / 100;
    if (amp_base < SPINNER_AMPLITUDE_MIN) amp_base = SPINNER_AMPLITUDE_MIN;
    // NOVO: spinner_pulse multiplica o deslocamento (1 = tamanho original).
    double amp = amp_base * spinner_pulse_multiplier;
    int off = (int)(amp * s + 0.5);

    int dx = back->spinner_base_dx;
    int dy = back->spinner_base_dy;
    int x = back->spinner_base_x + (back->spinner_vertical ? 0 : off);
    int y = back->spinner_base_y + (back->spinner_vertical ? off : 0);
    // CORRIGIDO: antes a celula era "empurrada" para dentro da tela, o que
    // deslocava a imagem sempre que ela tinha parte fora do campo visivel.
    // Agora a posicao e' mantida e o excedente e' recortado ao desenhar.

    if (x == back->spinner_cur_x && y == back->spinner_cur_y)
        return false;

    clip_box_t old_box = cell_box(index);

    // Move a celula (mesmo tamanho: mantem o bitmap em RAM sem re-decodificar).
    pos_set(index, x, y, dx, dy);
    back = &backdrop_map[index];
    back->spinner_cur_x = x;
    back->spinner_cur_y = y;
    animation_present(index, old_box);
    return true;
}

bool cell_manager::idle()
{
    if (scraper_is_running()) return false;
    for (unsigned i = 0; i < backdrop_mac; ++i)
        pulse_update((int)i);
    for (unsigned i = 0; i < backdrop_mac; ++i)
        spinner_update((int)i);       // NOVO

    if (multiclip) {
        int highlight_index = -1;
        target_clock_t start = target_clock();
        target_clock_t stop = start + TARGET_CLOCKS_PER_SEC / 100;
        for(unsigned i=0;i<backdrop_mac;++i)
            if (backdrop_map[i].highlight) highlight_index = i;
        if (highlight_index >= 0) idle_update(highlight_index);
        for(unsigned i=0;i<backdrop_mac;++i) {
            target_clock_t bbox_new = target_clock();
            if (bbox_new >= backdrop_box_last + TARGET_CLOCKS_PER_SEC/20) {
                backdrop_box_last = bbox_new;
                backdrop_box();
            }
            ++idle_iterator;
            if (idle_iterator >= backdrop_mac) idle_iterator = 0;
            if ((int)idle_iterator != highlight_index) {
                idle_update(idle_iterator);
                if (target_clock() > stop) break;
            }
        }
#ifdef USE_MULTICLIP_WHOLE
        video_write_lock();
        video_stretch(0, 0, video_size_x(), video_size_y(), video_foreground_buffer,
                      video_size_x(), video_size_y(), video_buffer_line_size,
                      video_bytes_per_pixel(), video_color_def(), 0);
        video_write_unlock(0, 0, video_size_x(), video_size_y(), 0);
#endif
    } else {
        for(unsigned i=0;i<backdrop_mac;++i) idle_update(i);
        target_clock_t bbox_new = target_clock();
        if (bbox_new >= backdrop_box_last + TARGET_CLOCKS_PER_SEC/20) {
            backdrop_box_last = bbox_new;
            backdrop_box();
        }
    }
    for(unsigned i=0;i<backdrop_mac;++i) {
        cell_t* cell = &backdrop_map[i];
        clip_data* clip = cell->cdata;
        if (clip && clip->is_old()) return false;
    }
    return true;
}

void cell_manager::clip_set(int index, const resource& res, unsigned aspectx, unsigned aspecty, bool restart)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    if (backdrop_map[index].cdata) backdrop_map[index].cdata->rewind();
    int_clip_cache->free(backdrop_map[index].cdata);
    backdrop_map[index].cdata = int_clip_cache->alloc(res);
    backdrop_map[index].caspectx = aspectx;
    backdrop_map[index].caspecty = aspecty;
    if (backdrop_map[index].cdata && restart) backdrop_map[index].cdata->rewind();
}

void cell_manager::clip_clear(int index)
{
    assert(index >= 0 && (unsigned)index < backdrop_mac);
    int_clip_cache->free(backdrop_map[index].cdata);
    backdrop_map[index].cdata = 0;
}

void cell_manager::clip_start(int index)
{
    assert(index >= 0);
    for(unsigned i=0;i<backdrop_mac;++i) {
        if (backdrop_map[i].cdata
            && ((int)i == index || backdrop_map[i].cdata->is_waiting())) {
            backdrop_map[i].cdata->start();
        }
    }
}

bool cell_manager::clip_is_active(int index)
{
    assert(index >= 0);
    if ((unsigned)index >= backdrop_mac) return false;
    if (backdrop_map[index].cdata) return backdrop_map[index].cdata->is_active();
    return false;
}

static class cell_manager* int_cell;

void int_backdrop_init(const int_color& back_color, const int_color& back_box_color, unsigned Amac, unsigned Ainc, unsigned Aoutline, unsigned Acursor, double expand_factor, bool multiclip)
{
    int_cell = new cell_manager(back_color, back_box_color, Amac, Ainc, Aoutline, Acursor, expand_factor, multiclip);
}
void int_backdrop_done()
{
    delete int_cell;
    int_cell = 0;
}
void int_backdrop_pos(int index, int x, int y, int dx, int dy) { int_cell->pos_set(index, x, y, dx, dy); }
void int_backdrop_pulse_set(int index, bool state) { if (int_cell) int_cell->pulse_set(index, state); }
// NOVO: amplitude do pulso (1 = padrao, 2 = dobro, 3 = triplo...).
void int_backdrop_pulse_size_set(int size) { if (int_cell) int_cell->pulse_size_set(size); }
void int_backdrop_carousel_set(int index, bool state) { if (int_cell) int_cell->carousel_set(index, state); }
// NOVO (v4): marca a celula do jogo selecionado (prioridade de carga).
void int_backdrop_current_set(int index, bool state) { if (int_cell) int_cell->current_set(index, state); }
// NOVO: spinner
void int_backdrop_spinner_set(int index, bool vertical) { if (int_cell) int_cell->spinner_set(index, vertical); }
void int_backdrop_spinner_kick() { if (int_cell) int_cell->spinner_kick(); }
// NOVO: tamanho do deslocamento do spinner (1 = padrao, 2 = dobro, 3 = triplo...).
void int_backdrop_spinner_pulse_set(double size) { if (int_cell) int_cell->spinner_pulse_set(size); }
// NOVO: borda cintilante do jogo selecionado na lista de texto (list_cintilar).
static int_color g_list_cintilar_color = { { 0, 0, 0, 255 }, { 0xAF, 0xFF, 0xFF, 255 }, { 0 }, { 0 } };
void int_list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width, const int_color& color) { if (int_cell) int_cell->list_cintilar_set(enabled, x, y, dx, dy, width, color); }
void int_list_cintilar_set(bool enabled, int x, int y, int dx, int dy, int width) { if (int_cell) int_cell->list_cintilar_set(enabled, x, y, dx, dy, width); }
void int_list_cintilar_color_set(const int_color& color) { g_list_cintilar_color = color; if (int_cell) int_cell->list_cintilar_color_set(color); }
const int_color& int_list_cintilar_color_get() { if (int_cell) return int_cell->list_cintilar_color_get(); return g_list_cintilar_color; }
void list_cintilar_color(const int_color& color) { int_list_cintilar_color_set(color); }
void list_cintilar_color(const std::string& color_str) {
    int_color col = COLOR_MENU_SELECT;
    if (color_cintilar_parse(col, color_str, video_color_def())) {
        int_list_cintilar_color_set(col);
    }
}
void int_backdrop_set(int index, const resource& res, bool highlight, unsigned aspectx, unsigned aspecty) { int_cell->backdrop_set(index, res, highlight, aspectx, aspecty); }
void int_backdrop_redraw_all() { if (int_cell) int_cell->backdrop_redraw_all(); }
void int_backdrop_clear(int index, bool highlight) { int_cell->backdrop_clear(index, highlight); }
void int_clip_set(int index, const resource& res, unsigned aspectx, unsigned aspecty, bool restart) { int_cell->clip_set(index, res, aspectx, aspecty, restart); }
void int_clip_clear(int index) { int_cell->clip_clear(index); }
void int_clip_clear_all()
{
    if (int_cell) {
        for (unsigned i = 0; i < int_cell->size(); ++i) {
            int_cell->clip_clear(i);
        }
    }
}
void int_clip_start(int index) { if (int_cell) int_cell->clip_start(index); }
bool int_clip_is_active(int index) { if (int_cell) return int_cell->clip_is_active(index); return true; }

// =============================================================================
// Texto (int_put / int_clear etc.)
// =============================================================================
static inline char get_char_and_advance(const string& s, unsigned& i)
{
    unsigned char c = (unsigned char)s[i];
    if (c == 0xC2 && i + 1 < s.length()) {
        unsigned char next = (unsigned char)s[i + 1];
        if (next == 0xBA || next == 0xB0) {
            ++i;
            return (char)0xBA;
        } else if (next == 0xAA) {
            ++i;
            return (char)0xAA;
        }
    } else if (c == 0xC3 && i + 1 < s.length() && (unsigned char)s[i + 1] >= 0x80 && (unsigned char)s[i + 1] <= 0xBF) {
        char ch = (char)((unsigned char)s[i + 1] + 0x40);
        ++i;
        return ch;
    }
    return (char)c;
}

unsigned int_put_width(char c)
{
    adv_bitmap* src = int_font->data[(unsigned char)c];
    return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? src->size_y : src->size_x;
}
unsigned int_put_width(const string& s)
{
    unsigned size = 0;
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        size += int_put_width(c);
    }
    return size;
}
unsigned int_put_info_width(adv_font* font, char c)
{
    adv_bitmap* src = font->data[(unsigned char)c];
    return (int_orientation & ADV_ORIENTATION_FLIP_XY) ? src->size_y : src->size_x;
}
unsigned int_put_info_width(adv_font* font, const string& s)
{
    unsigned size = 0;
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        size += int_put_info_width(font, c);
    }
    return size;
}

void int_put(int x, int y, char c, const int_color& color)
{
    if (x>=0 && y>=0 && x+(int)int_put_width(c)<=int_dx_get() && y+int_font_dy_get()<=int_dy_get()) {
        adv_bitmap* src = int_font->data[(unsigned char)c];
        if (int_orientation & ADV_ORIENTATION_FLIP_XY) swap(x, y);
        if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - src->size_x - x;
        if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - src->size_y - y;
        adv_font_put_char_map(int_font, video_foreground_bitmap, x, y, c, color.opaque);
    }
}

static adv_bitmap* get_char_scratch_bitmap(unsigned w, unsigned h, unsigned bpp)
{
    static std::vector<unsigned char> scratch_buf;
    static adv_bitmap scratch_bmp;
    unsigned scanline = (w * bpp + 3) & ~0x3;
    size_t needed = (size_t)scanline * h;
    if (scratch_buf.size() < needed)
        scratch_buf.resize(needed);
    scratch_bmp.size_x = w;
    scratch_bmp.size_y = h;
    scratch_bmp.bytes_per_pixel = bpp;
    scratch_bmp.bytes_per_scanline = scanline;
    scratch_bmp.ptr = needed ? &scratch_buf[0] : 0;
    scratch_bmp.heap = 0;
    return &scratch_bmp;
}

void int_put_alpha(int x, int y, char c, const int_color& color)
{
    if (x>=0 && y>=0 && x+(int)int_put_width(c)<=int_dx_get() && y+int_font_dy_get()<=int_dy_get()) {
        adv_bitmap* src = int_font->data[(unsigned char)c];
        if (int_orientation & ADV_ORIENTATION_FLIP_XY) swap(x, y);
        if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - src->size_x - x;
        if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - src->size_y - y;
        if (video_alpha_flag) {
            adv_bitmap* flat = get_char_scratch_bitmap(src->size_x, src->size_y, video_alpha_bytes_per_pixel);
            adv_font_put_char_map(int_font, flat, 0, 0, c, color.alpha);
            adv_bitmap_put_alphaback(video_foreground_bitmap, x, y, video_color_def(),
                                     video_background_bitmap, x, y, flat, 0, 0,
                                     flat->size_x, flat->size_y, video_alpha_color_def);
        } else {
            adv_font_put_char_map(int_font, video_foreground_bitmap, x, y, c, color.opaque);
        }
    }
}

void int_put_info_alpha(adv_font* font, int x, int y, char c, const int_color& color)
{
    if (x>=0 && y>=0 && x+(int)int_put_info_width(font, c)<=int_dx_get() && y+int_font_info_dy_get(font)<=int_dy_get()) {
        adv_bitmap* src = font->data[(unsigned char)c];
        if (int_orientation & ADV_ORIENTATION_FLIP_XY) swap(x, y);
        if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - src->size_x - x;
        if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - src->size_y - y;
        if (video_alpha_flag) {
            adv_bitmap* flat = get_char_scratch_bitmap(src->size_x, src->size_y, video_alpha_bytes_per_pixel);
            adv_font_put_char_map(font, flat, 0, 0, c, color.alpha);
            adv_bitmap_put_alphaback(video_foreground_bitmap, x, y, video_color_def(),
                                     video_background_bitmap, x, y, flat, 0, 0,
                                     flat->size_x, flat->size_y, video_alpha_color_def);
        } else {
            adv_font_put_char_map(font, video_foreground_bitmap, x, y, c, color.opaque);
        }
    }
}

void int_put_filled(int x, int y, int dx, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        if ((int)int_put_width(c) <= dx) {
            int_put(x, y, c, color);
            x += int_put_width(c);
            dx -= int_put_width(c);
        } else break;
    }
    if (dx) int_clear(x, y, dx, int_font_dy_get(), color.background);
}

void int_put_filled_alpha(int x, int y, int dx, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        if ((int)int_put_width(c) <= dx) {
            int_put_alpha(x, y, c, color);
            x += int_put_width(c);
            dx -= int_put_width(c);
        } else break;
    }
    if (dx) int_clear_alpha(x, y, dx, int_font_dy_get(), color.background);
}

void int_put_special(bool& in, int x, int y, int dx, const string& s, const int_color& c0, const int_color& c1, const int_color& c2)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        if ((int)int_put_width(c) <= dx) {
            if (c=='(' || c=='[') in = true;
            if (!in && isupper((unsigned char)c)) int_put(x, y, c, c0);
            else int_put(x, y, c, in ? c1 : c2);
            x += int_put_width(c);
            dx -= int_put_width(c);
            if (c==')' || c==']') in = false;
        } else break;
    }
    if (dx) int_clear(x, y, dx, int_font_dy_get(), c0.background);
}

void int_put_special_alpha(bool& in, int x, int y, int dx, const string& s, const int_color& c0, const int_color& c1, const int_color& c2)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        if ((int)int_put_width(c) <= dx) {
            if (c=='(' || c=='[') in = true;
            if (!in && isupper((unsigned char)c)) int_put_alpha(x, y, c, c0);
            else int_put_alpha(x, y, c, in ? c1 : c2);
            x += int_put_width(c);
            dx -= int_put_width(c);
            if (c==')' || c==']') in = false;
        } else break;
    }
    if (dx) int_clear_alpha(x, y, dx, int_font_dy_get(), c0.background);
}

void int_put(int x, int y, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        int_put(x, y, c, color);
        x += int_put_width(c);
    }
}
void int_put_alpha(int x, int y, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        int_put_alpha(x, y, c, color);
        x += int_put_width(c);
    }
}
void int_put_info_alpha(adv_font* font, int x, int y, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        char c = get_char_and_advance(s, i);
        int_put_info_alpha(font, x, y, c, color);
        x += int_put_info_width(font, c);
    }
}

unsigned int_put(int x, int y, int dx, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        unsigned start_i = i;
        char c = get_char_and_advance(s, i);
        int width = int_put_width(c);
        if (width > dx) return start_i;
        int_put(x, y, c, color);
        x += width; dx -= width;
    }
    return s.length();
}
unsigned int_put_alpha(int x, int y, int dx, const string& s, const int_color& color)
{
    for(unsigned i=0;i<s.length();++i) {
        unsigned start_i = i;
        char c = get_char_and_advance(s, i);
        int width = int_put_width(c);
        if (width > dx) return start_i;
        int_put_alpha(x, y, c, color);
        x += width; dx -= width;
    }
    return s.length();
}
unsigned int_put_right(int x, int y, int dx, const string& s, const int_color& color)
{
    unsigned size = int_put_width(s);
    return int_put(x + dx - size, y, dx, s, color);
}
unsigned int_put_right_alpha(int x, int y, int dx, const string& s, const int_color& color)
{
    unsigned size = int_put_width(s);
    return int_put_alpha(x + dx - size, y, dx, s, color);
}

void int_clear(const adv_color_rgb& color)
{
    adv_pixel background = video_pixel_get(color.red, color.green, color.blue);
    adv_pixel overscan;
    if ((video_driver_flags() & VIDEO_DRIVER_FLAGS_OUTPUT_WINDOW)!=0 && video_buffer_pixel_size > 1)
        overscan = video_pixel_get(0xff, 0xff, 0xff);
    else
        overscan = video_pixel_get(0, 0, 0);
    adv_bitmap_clear(video_foreground_bitmap, 0, 0, video_size_x(), video_size_y(), overscan);
    adv_bitmap_clear(video_background_bitmap, 0, 0, video_size_x(), video_size_y(), background);
}

void int_box(int x, int y, int dx, int dy, int width, const adv_color_rgb& color)
{
    int_clear(x, y, dx, width, color);
    int_clear(x, y+dy-width, dx, width, color);
    int_clear(x, y+width, width, dy-2*width, color);
    int_clear(x+dx-width, y+width, width, dy-2*width, color);
}

void int_clear(int x, int y, int dx, int dy, const adv_color_rgb& color)
{
    if (x < 0) { dx += x; x = 0; }
    if (y < 0) { dy += y; y = 0; }
    if (x + dx > int_dx_get()) dx = int_dx_get() - x;
    if (y + dy > int_dy_get()) dy = int_dy_get() - y;
    if (dx <= 0 || dy <= 0) return;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) { swap(x, y); swap(dx, dy); }
    if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - dx - x;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - dy - y;
    gen_clear_raw(x, y, dx, dy, color);
}

void int_clear_alpha(int x, int y, int dx, int dy, const adv_color_rgb& color)
{
    if (x < 0) { dx += x; x = 0; }
    if (y < 0) { dy += y; y = 0; }
    if (x + dx > int_dx_get()) dx = int_dx_get() - x;
    if (y + dy > int_dy_get()) dy = int_dy_get() - y;
    if (dx <= 0 || dy <= 0) return;
    if (int_orientation & ADV_ORIENTATION_FLIP_XY) { swap(x, y); swap(dx, dy); }
    if (int_orientation & ADV_ORIENTATION_FLIP_X) x = video_size_x() - dx - x;
    if (int_orientation & ADV_ORIENTATION_FLIP_Y) y = video_size_y() - dy - y;
    gen_clear_alpha(x, y, dx, dy, color);
}

bool int_clip(const string& file, bool loop)
{
    unsigned aspectx = int_dx_get();
    unsigned aspecty = int_dy_get();
    resource res = path_import(file);
    bool wait = true;
    int_backdrop_init(COLOR_MENU_BACKDROP, COLOR_MENU_BACKDROP, 1, 0, 0, 0, 1.0, false);
    int_backdrop_pos(0, 0, 0, int_dx_get(), int_dy_get());
    if (is_video_ext(file_ext(file))) {
        bool saved_loop = g_video_loop;
        g_video_loop = false;
        int_clip_set(0, res, aspectx, aspecty, false);
        int_clip_start(0);
        int_update();
        target_clock_t deadline = target_clock() + (target_clock_t)TARGET_CLOCKS_PER_SEC * 20;
        while (!int_event_waiting() && int_clip_is_active(0) && target_clock() < deadline) { }
        int_clip_clear(0);
        g_video_loop = saved_loop;
        if (loop) wait = false;
    } else {
        int_backdrop_set(0, res, false, aspectx, aspecty);
        int_update();
    }
    while (int_event_waiting()) {
        wait = false;
        int_event_get(false);
    }
    int_backdrop_done();
    return wait;
}

void int_clip_start_emu(const string& file, bool loop)
{
    start_emu = true;
    int_clip(file, loop);
    start_emu = false;
}

// NOVO: carrega e exibe uma imagem de fundo via GDI+ (jpg, gif, bmp, tif e
// PNGs que o decoder nativo nao suporta).
static bool int_image_gdiplus(const string& file, unsigned& scale_x, unsigned& scale_y)
{
        adv_bitmap* bitmap = adv_bitmap_load_gdiplus_file(cpath_export(file));
        if (!bitmap) { log_std(("ERROR:text: error reading file %s (GDI+)\n", file.c_str())); return false; }
        scale_x = bitmap->size_x;
        scale_y = bitmap->size_y;
        adv_bitmap* bmp3 = adv_bitmap_alloc(bitmap->size_x, bitmap->size_y, 3);
        if (!bmp3) { adv_bitmap_free(bitmap); return false; }
        {
            unsigned char* src = (unsigned char*)bitmap->ptr;
            unsigned char* dst = (unsigned char*)bmp3->ptr;
            int srcStride = bitmap->bytes_per_scanline;
            int dstStride = bmp3->bytes_per_scanline;
            for (unsigned y = 0; y < bitmap->size_y; ++y) {
                unsigned char* s = src + (size_t)y * srcStride;
                unsigned char* d = dst + (size_t)y * dstStride;
                for (unsigned x = 0; x < bitmap->size_x; ++x) {
                    d[x*3+0] = s[x*4+0];
                    d[x*3+1] = s[x*4+1];
                    d[x*3+2] = s[x*4+2];
                }
            }
        }
        adv_bitmap_free(bitmap);
        struct video_pipeline_struct pipeline;
        unsigned combine = VIDEO_COMBINE_X_MEAN | VIDEO_COMBINE_Y_MEAN;
        video_pipeline_init(&pipeline);
        video_pipeline_target(&pipeline, video_background_buffer, video_buffer_line_size, video_color_def());
        adv_color_def def = adv_png_color_def(3);
        video_pipeline_direct(&pipeline, video_size_x(), video_size_y(),
                              bmp3->size_x, bmp3->size_y,
                              bmp3->bytes_per_scanline, bmp3->bytes_per_pixel,
                              def, combine);
        video_pipeline_blit(&pipeline, 0, 0, bmp3->ptr);
        video_pipeline_done(&pipeline);
        adv_bitmap_free(bmp3);
        memcpy(video_foreground_buffer, video_background_buffer, video_buffer_size);
        int_backdrop_redraw_all();
        return true;
    
}

bool int_image(const string& file, unsigned& scale_x, unsigned& scale_y)
{
    string ext = file_ext(file);
    if (is_video_ext(ext)) return false;
    if (is_gdiplus_ext(ext))
        return int_image_gdiplus(file, scale_x, scale_y);
    adv_fz* f = fzopen(file.c_str(), "rb");
    if (!f) { log_std(("ERROR:text: error opening file %s\n", file.c_str())); return false; }
    adv_color_rgb rgb_map[256];
    unsigned rgb_max;
    adv_bitmap* bitmap = adv_bitmap_load_png(rgb_map, &rgb_max, f);
    if (!bitmap) {
        fzclose(f);
        // NOVO: PNG nao suportado pelo decoder nativo -> tenta o GDI+
        log_std(("text: PNG nao suportado pelo decoder nativo, tentando GDI+: %s\n", file.c_str()));
        return int_image_gdiplus(file, scale_x, scale_y);
    }
    fzclose(f);
    scale_x = bitmap->size_x;
    scale_y = bitmap->size_y;
    struct video_pipeline_struct pipeline;
    unsigned combine = VIDEO_COMBINE_X_MEAN | VIDEO_COMBINE_Y_MEAN;
    video_pipeline_init(&pipeline);
    video_pipeline_target(&pipeline, video_background_buffer, video_buffer_line_size, video_color_def());
    uint32 palette32[256];
    uint16 palette16[256];
    uint8 palette8[256];
    if (bitmap->bytes_per_pixel == 1) {
        for(unsigned i=0;i<rgb_max;++i) {
            adv_pixel p = video_pixel_get(rgb_map[i].red, rgb_map[i].green, rgb_map[i].blue);
            palette32[i] = p; palette16[i] = p; palette8[i] = p;
        }
        video_pipeline_palette8(&pipeline, video_size_x(), video_size_y(),
                                bitmap->size_x, bitmap->size_y,
                                bitmap->bytes_per_scanline, bitmap->bytes_per_pixel,
                                palette8, palette16, palette32, combine);
    } else {
        adv_color_def def = adv_png_color_def(bitmap->bytes_per_pixel);
        video_pipeline_direct(&pipeline, video_size_x(), video_size_y(),
                              bitmap->size_x, bitmap->size_y,
                              bitmap->bytes_per_scanline, bitmap->bytes_per_pixel,
                              def, combine);
    }
    video_pipeline_blit(&pipeline, 0, 0, bitmap->ptr);
    video_pipeline_done(&pipeline);
    adv_bitmap_free(bitmap);
    memcpy(video_foreground_buffer, video_background_buffer, video_buffer_size);
    int_backdrop_redraw_all();
    return true;
}

static void int_copy_partial(unsigned y0, unsigned y1)
{
    video_write_lock();
    unsigned char* buffer = video_foreground_buffer + y0 * video_buffer_line_size;
    for(unsigned y=y0;y<y1;++y) {
        memcpy(video_write_line(y), buffer, video_buffer_line_size);
        buffer += video_buffer_line_size;
    }
    video_write_unlock(0, y0, video_size_x(), y1 - y0, 0);
}

unsigned int_update_pre(bool progressive)
{
    int_updating_active = false;
    play_poll();
    int y = 0;
    if (int_cell) {
        target_clock_t start = target_clock();
        // (v3) Dreno: quando nao ha evento na fila nem tecla direcional
        // segurada, a rolagem parou e todas as imagens pendentes carregam
        // neste quadro. Enquanto a tecla esta segurada,
        // event_is_nav_held() e' verdadeiro mesmo entre as repeticoes
        // (a fila fica vazia entre elas), por isso o dreno nao dispara
        // no meio da rolagem.
        // (v4) key_poll() antes do teste: int_event_waiting() so consulta
        // o teclado a cada ~5 ms, e sem essa leitura fresca a tecla
        // solta ha pouco ainda parecia segurada — o dreno era pulado
        // naquele quadro e, como o laco estaciona na espera, a arte
        // selecionada ficava sem carregar ate a proxima tecla.
        key_poll();
        bool load_drain = !int_event_waiting() && !event_is_nav_held();
        // (v5) Primeiro a carga, em rotacao; depois o desenho, na ordem
        // dos indices. Sem a rotacao, as ultimas celulas do carrossel
        // ficavam sempre por ultimo no orcamento e travavam.
        int_cell->backdrop_load_pass(load_drain);
        for(unsigned i=0;i<int_cell->size();++i) {
            play_poll();
            if (int_orientation == 0 && progressive && (target_clock() - start > TARGET_CLOCKS_PER_SEC / 66)) {
                int yl = int_cell->backdrop_topline(i);
                if (yl > (int)video_size_y()) yl = (int)video_size_y();   // celula fora da tela
                if (yl > y) { int_copy_partial(y, yl); y = yl; }
            }
            int_cell->backdrop_update(i, &y, load_drain);
        }
        int_cell->load_pass_done();
        int_cell->reduce();
    }
    return y;
}

void int_update_post(unsigned y)
{
    play_poll();
    int_copy_partial(y, video_size_y());
    if (int_cell) int_cell->backdrop_box();
    play_poll();
    int_updating_active = true;
}

void int_update(bool progressive) { int_update_post(int_update_pre(progressive)); }

static void key_poll()
{
    if (os_is_quit()) event_push(EVENT_ESC);
    int_mouse_button_raw_poll();
    int_mouse_move_raw_poll();
    event_poll();
}

void int_idle_time_reset()
{
    int_idle_time_current = int_idle_time_exit = time(0);
    int_last = EVENT_NONE;
}
void int_idle_0_enable(bool state) { int_idle_0_state = state; }
void int_idle_1_enable(bool state) { int_idle_1_state = state; }

static void int_idle()
{
    if (scraper_is_running()) {
        int_idle_time_reset();
        play_poll();
        keyb_poll();
        mouseb_poll();
        joystickb_poll();
        return;
    }
    time_t now = time(0);
    time_t elapsed = now - int_idle_time_current;
    time_t elapsed_exit = now - int_idle_time_exit;
    if (int_idle_exit_time != 0 && elapsed_exit > (time_t)int_idle_exit_time) event_push_repeat(EVENT_IDLE_EXIT);
    if (int_idle_0_state) {
        if (int_idle_0_rep != 0 && int_last == EVENT_IDLE_0 && elapsed > (time_t)int_idle_0_rep) {
            event_push_repeat(EVENT_IDLE_0);
        } else if (int_idle_0 != 0 && elapsed > (time_t)int_idle_0) {
            event_push_repeat(EVENT_IDLE_0);
        }
    }
    if (int_idle_1_state) {
        if (int_idle_1_rep != 0 && int_last == EVENT_IDLE_1 && elapsed > (time_t)int_idle_1_rep) {
            event_push_repeat(EVENT_IDLE_1);
        } else if (int_idle_1 != 0 && elapsed > (time_t)int_idle_1) {
            event_push_repeat(EVENT_IDLE_1);
        }
    }
    if (event_peek() == EVENT_NONE) {
        if (int_updating_active) {
            if (int_cell) {
                if (int_cell->idle()) target_idle();
                else target_yield();
            } else {
                target_idle();
            }
        }
    }
    play_poll();
    keyb_poll();
    mouseb_poll();
    joystickb_poll();
}

bool int_event_waiting()
{
    while (event_peek() == EVENT_MUTE) {
        event_pop();
        play_mute_set(!play_mute_get());
    }
    if (event_peek() != EVENT_NONE) return 1;
    target_clock_t now = target_clock();
    if (now - g_key_poll_last_time >= TARGET_CLOCKS_PER_SEC / 200) {
        g_key_poll_last_time = now;
        key_poll();
        while (event_peek() == EVENT_MUTE) {
            event_pop();
            play_mute_set(!play_mute_get());
        }
        if (event_peek() != EVENT_NONE) return 1;
    }
    int_idle();
    now = target_clock();
    if (now - g_key_poll_last_time >= TARGET_CLOCKS_PER_SEC / 200) {
        g_key_poll_last_time = now;
        key_poll();
    }
    while (event_peek() == EVENT_MUTE) {
        event_pop();
        play_mute_set(!play_mute_get());
    }
    if (event_peek() != EVENT_NONE) return 1;
    return 0;
}

unsigned int_event_get(bool update_background)
{
    if (update_background) int_update();
    while (!int_event_waiting()) { }
    int_idle_time_current = time(0);
    int_last = event_pop();
    if (int_last != EVENT_IDLE_1) int_idle_time_exit = int_idle_time_current;
    return int_last;
}

unsigned int_event_clear()
{
    event_clear();
    return 0;
}
