/**
 ****************************************************************************************
 * @file   milkdropref_main.cpp
 * @brief  MilkdropRef — ground truth renderer around the ORIGINAL MilkDrop3 core
 *         (Session 63, modelled on AvsRef): renders .milk presets with vis_milk2
 *         (D3D9) into an invisible window, dumps the last frame as BMP
 *         and reports pixel statistics in the AvsStandalone format.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * Usage:
 *   MilkdropRef <preset.milk|folder> [--frames N] [--out DIR] [--size WxH]
 *               [--silence] [--show] [--audio-muster klassisch|musik]
 *               [--zufall-lumiviz] [--saat N] [--mesh WxH]
 *   (full reference incl. environment variables: README.md)
 *
 * - Window: `LUMIVIZ_REF_BILDSCHIRM=DISPLAYn` puts it on a fixed
 *   monitor (S81, RefScreen.hpp) — default place without the variable.
 * - Audio: synthetic, same formula as MilkdropStandalone::feedSyntheticAudio
 *   (t = frame/60, 576 samples 8-bit PCM, center 128) — `--silence` delivers
 *   a zero signal (starvation test).
 * - Time: the core measures the WALL CLOCK (DoTime); EnforceMaxFPS paces windowed to
 *   60 fps so that sim time stays ~ frame/60. Therefore ALWAYS compare via
 *   statistics/montages, never pixel equality (§9, GPU + wall clock).
 * - Textures/sprites: m_szMilkdrop2Path is set to the GRANDPARENT folder of the
 *   preset (asset layout asset/Milkdrop3/{presets,textures,sprites}).
 ****************************************************************************************
 */

#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

// Measurement access (S80): `m_sound` (waveform + spectrum of the core) is
// `protected` in CPluginShell. For the audio output (MILKDROPREF_AUDIO_DUMP)
// the visibility is opened ONLY in this translation unit — the
// memory layout stays the same, the core is not changed. The
// standard headers deliberately come BEFORE it, so that this does not affect them.
#define protected public
#include "plugin.h"
#undef protected

// Since S74 the synthetic sound comes from the SHARED source that the
// two LumiViz standalones and AvsRef include as well — before, the
// formula was here as a copy with the comment "same formula as ...".
#include "SynthAudio.hpp"

// Fixed monitor for reference runs (S81), shared with MilkdropStandalone.
#include "RefScreen.hpp"

// Cold start seed, shared with the app (S75) — see injectSeed().
#include "visualizers/KaltstartSaat.hpp"
#include "visualizers/milkdrop/MilkdropZufall.hpp"

// --- Globals that the core expects (modelled on Milkdrop2PcmVisualizer.cpp) ------------
CPlugin g_plugin;
HINSTANCE api_orig_hinstance = nullptr;
_locale_t g_use_C_locale;
char keyMappings[8];

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr int kSamples = 576;

IDirect3D9* g_d3d9 = nullptr;
IDirect3DDevice9* g_device = nullptr;
D3DPRESENT_PARAMETERS g_pp;

/// D3D9 device as in the template (windowed, COPY swap effect: the back buffer
/// stays readable after Present — the basis for the readback)
bool initD3d(HWND hwnd, int width, int height)
{
    g_d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (g_d3d9 == nullptr) return false;

    D3DDISPLAYMODE mode;
    g_d3d9->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode);

    ZeroMemory(&g_pp, sizeof(g_pp));
    g_pp.BackBufferCount = 1;
    g_pp.BackBufferFormat = mode.Format;
    g_pp.BackBufferWidth = width;
    g_pp.BackBufferHeight = height;
    g_pp.SwapEffect = D3DSWAPEFFECT_COPY;
    g_pp.EnableAutoDepthStencil = TRUE;
    g_pp.AutoDepthStencilFormat = D3DFMT_D24X8;
    g_pp.Windowed = TRUE;
    g_pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    g_pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    g_pp.hDeviceWindow = hwnd;

    const HRESULT hr = g_d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                            D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_pp,
                                            &g_device);
    if (FAILED(hr))
    {
        std::fprintf(stderr, "FEHLER: CreateDevice 0x%08lx\n", hr);
        return false;
    }
    // Which graphics card is measuring (S81)? The core pairs ps_3_0 with vs_1_1
    // (plugin.cpp:3350) — D3D9 requires vs_3_0 with it; strict drivers then
    // silently draw nothing. The log names the adapter so that a "mute" preset
    // is not blamed on the port.
    D3DADAPTER_IDENTIFIER9 id;
    if (SUCCEEDED(g_d3d9->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id)))
        std::printf("[MilkdropRef] Adapter: %s\n", id.Description);
    return true;
}

/// Synthetic audio from the SHARED SynthAudio.hpp (S74) as 8-bit PCM
/// with center 128. Until S74 the formula was here as a copy with the comment
/// "same formula as MilkdropStandalone::feedSyntheticAudio" — now both
/// include the same file. The default yields the same PCM bit for bit.
///
/// MilkDrop computes its FFT ITSELF from this PCM; the spectrum that
/// LumiViz hands finished to its Milkdrop node does not occur here at
/// all. In the `music` pattern this matters less than in the classic one:
/// there, waveform and spectrum come from the same band envelopes, so an
/// FFT over the waveform yields the same image.
void buildPcm(int frame, const lumi::synth::Options& opt, unsigned char* left,
              unsigned char* right)
{
    if (opt.silence)
    {
        // Silence = 0 (two's complement, see below). Until S80 there was 128 here —
        // the core read that as −128, i.e. a full negative DC signal.
        std::memset(left, 0, kSamples);
        std::memset(right, 0, kSamples);
        return;
    }
    static lumi::synth::Frame sound;
    lumi::synth::create(frame, opt, sound);
    // FINDING S80: Winamp delivers SIGNED 8-bit values (the upper
    // byte of the 16-bit samples, `VIS.cpp:766/774`), and the core converts with
    // `(pcm ^ 128) - 128` (pluginshell.cpp:1668) — it expects two's complement.
    // Until S80 there was `+ 128` here (center 128): the core then saw v-128 for
    // positive and v+128 for negative values, a chopped-up waveform with a lot of
    // broadband — in custom waves, spectrum and bass/mid/treb. AvsRef does it
    // right (`sw & 0xFF`). All MilkDrop reference numbers before that are subject to
    // this reservation.
    const auto zuByte = [](float x) {
        const long v = std::lround(static_cast<double>(x) * 127.0);
        return static_cast<unsigned char>(static_cast<unsigned long>(v) & 0xFFu);
    };
    for (int i = 0; i < kSamples; ++i)
    {
        left[i] = zuByte(sound.wave[i * 2 + 0]);
        right[i] = zuByte(sound.wave[i * 2 + 1]);
    }
}

struct FrameStats
{
    double meanR = 0.0, meanG = 0.0, meanB = 0.0;
    double minLuma = 1.0, maxLuma = 0.0;
};

/// Back buffer -> system memory -> BMP (32 bpp, top-down, BGRX) + statistics
bool dumpBackbuffer(const std::wstring& bmpPath, FrameStats* outStats)
{
    IDirect3DSurface9* back = nullptr;
    if (FAILED(g_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
        return false;
    D3DSURFACE_DESC desc;
    back->GetDesc(&desc);

    IDirect3DSurface9* sys = nullptr;
    if (FAILED(g_device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format,
                                                     D3DPOOL_SYSTEMMEM, &sys, nullptr)))
    {
        back->Release();
        return false;
    }
    bool ok = SUCCEEDED(g_device->GetRenderTargetData(back, sys));
    back->Release();

    D3DLOCKED_RECT lr;
    if (ok) ok = SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY));
    if (ok)
    {
        const int w = static_cast<int>(desc.Width);
        const int h = static_cast<int>(desc.Height);
        std::vector<unsigned char> pixels(static_cast<size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y)
        {
            const unsigned char* src =
                static_cast<const unsigned char*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch;
            unsigned char* dst = pixels.data() + static_cast<size_t>(y) * w * 4;
            std::memcpy(dst, src, static_cast<size_t>(w) * 4);
        }
        sys->UnlockRect();

        // Statistics (BGRX)
        FrameStats st;
        double sumR = 0.0, sumG = 0.0, sumB = 0.0;
        const size_t n = static_cast<size_t>(w) * h;
        for (size_t p = 0; p < n; ++p)
        {
            const double b = pixels[p * 4 + 0] / 255.0;
            const double g = pixels[p * 4 + 1] / 255.0;
            const double r = pixels[p * 4 + 2] / 255.0;
            pixels[p * 4 + 3] = 0;  // Zero the alpha like AvsRef
            sumR += r;
            sumG += g;
            sumB += b;
            const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            st.minLuma = (std::min)(st.minLuma, luma);
            st.maxLuma = (std::max)(st.maxLuma, luma);
        }
        st.meanR = sumR / n;
        st.meanG = sumG / n;
        st.meanB = sumB / n;
        if (outStats != nullptr) *outStats = st;

        BITMAPFILEHEADER bfh;
        BITMAPINFOHEADER bih;
        ZeroMemory(&bfh, sizeof(bfh));
        ZeroMemory(&bih, sizeof(bih));
        bfh.bfType = 0x4D42;
        bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
        bfh.bfSize = bfh.bfOffBits + static_cast<DWORD>(pixels.size());
        bih.biSize = sizeof(bih);
        bih.biWidth = w;
        bih.biHeight = -h;  // top-down
        bih.biPlanes = 1;
        bih.biBitCount = 32;
        bih.biCompression = BI_RGB;

        FILE* f = _wfopen(bmpPath.c_str(), L"wb");
        if (f != nullptr)
        {
            std::fwrite(&bfh, sizeof(bfh), 1, f);
            std::fwrite(&bih, sizeof(bih), 1, f);
            std::fwrite(pixels.data(), 1, pixels.size(), f);
            std::fclose(f);
        }
        else
        {
            ok = false;
        }
    }
    sys->Release();
    return ok;
}

LRESULT CALLBACK refWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void pumpMessages()
{
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE) != 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

} // namespace

/**
 * @brief Scatters the cold start seed into BOTH feedback textures of the core.
 *
 * Why at all (S75): LumiViz seeds noise on a cold start, the
 * original core starts with zeroed VRAM. Presets without an energy source of their
 * own therefore ignite only on our side — `Starfield`, `Helix`, `The Beauty and the Math`
 * stay black in the reference. Until S74 this went unnoticed because the
 * comparison ran as a batch and each preset inherited its predecessor's image.
 *
 * `m_lpVS` is a render target in D3DPOOL_DEFAULT and thus not directly
 * lockable. The way: fill a lockable offscreen plain surface, then `StretchRect`
 * onto the texture surface.
 *
 * @param seed  start value; `lumi::seed::kSeedOff` (0) leaves the buffers alone.
 * @param outW,outH  measured buffer size — the caller reports it so that
 *        `compare_milkref.py` can check whether both sides have the same size.
 *        If they do NOT, the same seed yields different start images and
 *        every feedback preset reports a false finding (question by Patrik,
 *        S75) — the comparison is then invalid in seed mode.
 */
static bool injectSeed(unsigned int seed, int& outW, int& outH)
{
    outW = outH = 0;
    // g_device instead of g_plugin.GetDevice() — the latter is protected in
    // CPluginShell; the host holds the device itself anyway.
    IDirect3DDevice9* dev = g_device;
    if (dev == nullptr) return false;

    bool ok = true;
    for (int i = 0; i < 2; ++i)
    {
        IDirect3DTexture9* tex = g_plugin.m_lpVS[i];
        if (tex == nullptr) continue;

        D3DSURFACE_DESC desc;
        if (tex->GetLevelDesc(0, &desc) != D3D_OK) { ok = false; continue; }
        outW = static_cast<int>(desc.Width);
        outH = static_cast<int>(desc.Height);
        if (seed == lumi::seed::kSeedAus) continue;  // only measured

        IDirect3DSurface9* src = nullptr;
        if (dev->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format,
                                             D3DPOOL_DEFAULT, &src, nullptr) != D3D_OK)
        {
            ok = false;
            continue;
        }

        D3DLOCKED_RECT lr;
        if (src->LockRect(&lr, nullptr, 0) == D3D_OK)
        {
            const std::vector<unsigned char> noise =
                lumi::seed::basis(static_cast<int>(desc.Width),
                                  static_cast<int>(desc.Height), seed);
            // The seed is in RGBA, D3DFMT_A8R8G8B8/X8R8G8B8 is BGRA.
            for (UINT y = 0; y < desc.Height; ++y)
            {
                unsigned char* d =
                    static_cast<unsigned char*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch;
                const unsigned char* s =
                    noise.data() + static_cast<size_t>(y) * desc.Width * 4;
                for (UINT x = 0; x < desc.Width; ++x)
                {
                    d[x * 4 + 0] = s[x * 4 + 2];
                    d[x * 4 + 1] = s[x * 4 + 1];
                    d[x * 4 + 2] = s[x * 4 + 0];
                    d[x * 4 + 3] = s[x * 4 + 3];
                }
            }
            src->UnlockRect();

            IDirect3DSurface9* dst = nullptr;
            if (tex->GetSurfaceLevel(0, &dst) == D3D_OK)
            {
                if (dev->StretchRect(src, nullptr, dst, nullptr, D3DTEXF_NONE) != D3D_OK)
                {
                    ok = false;
                }
                dst->Release();
            }
            else
            {
                ok = false;
            }
        }
        else
        {
            ok = false;
        }
        src->Release();
    }
    return ok;
}

// =============================================================================
// --zufall-lumiviz (S80): the same random data as LumiViz into the core
// =============================================================================
//
// The original rolls noise textures from the CLOCK and rand_preset/rot_* from
// rand() — two reference runs then show different images, and a
// comparison with LumiViz mostly measures the dice (finding S80, `martin -
// stratospheric turbulences`). Therefore, after start-up and
// before every frame respectively, the host writes in exactly the values that
// LumiViz uses (MilkdropRandom.hpp). The core itself stays untouched — the same way
// as --saat. Limit: the core rolls rand_frame anew IN THE MIDDLE of the frame.

// Draw counter of the EEL rand() (measurement copy patched/nseel-cfunc.c, S80)
extern "C" unsigned int lumi_rand_zaehler;
extern "C" void lumi_rand_reset(void);

/// Overwrite the core's noise textures with the LumiViz bytes.
/// Returns the number of textures replaced (expected: 6).
static int writeRandomTextures()
{
    static const wchar_t* kNames[6] = {L"noise_lq", L"noise_lq_lite", L"noise_mq",
                                       L"noise_hq", L"noisevol_lq", L"noisevol_hq"};
    const auto images = lumi::randomness::rauschbilder();
    int replaced = 0;
    for (TexInfo& t : g_plugin.m_textures)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (wcscmp(t.texname, kNames[i]) != 0 || t.texptr == nullptr) continue;
            const lumi::randomness::Rauschbild& b = images[static_cast<size_t>(i)];
            const int n = b.size;
            // RGBA (LumiViz, byte 0 = R) -> A8R8G8B8 in memory: B, G, R, A
            const auto kopiere = [&](unsigned char* dst, const unsigned char* src,
                                     int pixel) {
                for (int p = 0; p < pixel; ++p)
                {
                    dst[p * 4 + 0] = src[p * 4 + 2];
                    dst[p * 4 + 1] = src[p * 4 + 1];
                    dst[p * 4 + 2] = src[p * 4 + 0];
                    dst[p * 4 + 3] = src[p * 4 + 3];
                }
            };
            if (i < 4)
            {
                auto* tex = static_cast<IDirect3DTexture9*>(t.texptr);
                D3DLOCKED_RECT r;
                if (tex->LockRect(0, &r, nullptr, D3DLOCK_DISCARD) != D3D_OK) continue;
                for (int y = 0; y < n; ++y)
                    kopiere(static_cast<unsigned char*>(r.pBits) + y * r.Pitch,
                            b.rgba.data() + static_cast<size_t>(y) * n * 4, n);
                tex->UnlockRect(0);
                tex->GenerateMipSubLevels();
            }
            else
            {
                auto* vol = static_cast<IDirect3DVolumeTexture9*>(t.texptr);
                D3DLOCKED_BOX box;
                if (vol->LockBox(0, &box, nullptr, D3DLOCK_DISCARD) != D3D_OK) continue;
                for (int z = 0; z < n; ++z)
                    for (int y = 0; y < n; ++y)
                        kopiere(static_cast<unsigned char*>(box.pBits) + z * box.SlicePitch +
                                    y * box.RowPitch,
                                b.rgba.data() + (static_cast<size_t>(z) * n + y) * n * 4, n);
                vol->UnlockBox(0);
            }
            ++replaced;
        }
    }
    return replaced;
}

/// Set rand_preset and rot_* parameters of the current state to the LumiViz
/// values. Called before EVERY frame: LoadPreset loads with a delay (shader compile
/// over several frames) and only rolls when the state is switched.
static void setRandomState(unsigned int loadSeed)
{
    CState* s = g_plugin.m_pState;
    if (s == nullptr) return;
    const auto rp = lumi::randomness::randPreset(loadSeed);
    s->m_rand_preset = D3DXVECTOR4(rp[0], rp[1], rp[2], rp[3]);
    const auto rot = lumi::randomness::rotWerte(loadSeed);
    for (int k = 0; k < 20; ++k)
    {
        s->m_xlate[k] = D3DXVECTOR3(rot[k].xlate[0], rot[k].xlate[1], rot[k].xlate[2]);
        s->m_rot_base[k] = D3DXVECTOR3(rot[k].base[0], rot[k].base[1], rot[k].base[2]);
        s->m_rot_speed[k] = D3DXVECTOR3(rot[k].speed[0], rot[k].speed[1], rot[k].speed[2]);
    }
}

int main(int argc, char** argv)
{
    namespace fs = std::filesystem;

    std::string target;
    int frames = 240;
    fs::path outDir = "out_milkdropref";
    int width = 640, height = 480;
    bool silence = false;
    bool show = false;
    unsigned int seed = lumi::seed::kSeedAus;  // Default: without a seed as before
    bool randomLumiviz = false;  // S80: random data like LumiViz (see above)
    int meshX = 0;               // S80: 0 = core default (64x64)
    int meshY = 0;
    // --audio-muster (S74): klassisch = sine + beat pulse as before, musik =
    // envelopes derived from a recording. Both from SynthAudio.hpp,
    // which MilkdropStandalone includes in the same way.
    lumi::synth::Pattern pattern = lumi::synth::Pattern::Classic;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (arg == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (arg == "--silence") silence = true;
        else if (arg == "--show") show = true;
        else if (arg == "--zufall-lumiviz") randomLumiviz = true;
        else if (arg == "--mesh" && i + 1 < argc)
        {
            // Warp mesh (S80): MilkDrop3 hard-codes 64x64
            // (plugin.cpp:1205), the Winamp original and LumiViz compute 32x24.
            // In per_pixel code with rand(), every grid point draws a value
            // — different meshes then yield different images.
            const std::string wh = argv[++i];
            const size_t x = wh.find('x');
            if (x != std::string::npos)
            {
                meshX = std::atoi(wh.substr(0, x).c_str());
                meshY = std::atoi(wh.substr(x + 1).c_str());
            }
        }
        else if (arg == "--saat" && i + 1 < argc)
        {
            // Start value of the feedback buffer; 0 = off (existing behaviour).
            // Base 0 => "0x..." is read as hex, as on our side.
            seed = static_cast<unsigned int>(std::strtoul(argv[++i], nullptr, 0));
        }
        else if (arg == "--audio-muster" && i + 1 < argc)
        {
            if (!lumi::synth::patternFromText(argv[++i], pattern))
            {
                std::fprintf(stderr,
                             "FEHLER: --audio-muster erwartet klassisch|musik\n");
                return 2;
            }
        }
        else if (arg == "--size" && i + 1 < argc)
        {
            const std::string wh = argv[++i];
            const size_t x = wh.find('x');
            if (x != std::string::npos)
            {
                width = (std::max)(64, std::atoi(wh.substr(0, x).c_str()));
                height = (std::max)(64, std::atoi(wh.substr(x + 1).c_str()));
            }
        }
        else if (target.empty()) target = arg;
    }
    if (target.empty())
    {
        std::fprintf(stderr,
                     "Aufruf: MilkdropRef <preset.milk|ordner> [--frames N] [--out DIR] "
                     "[--size WxH] [--silence] [--show] "
                     "[--audio-muster klassisch|musik] [--zufall-lumiviz] "
                     "[--saat N] [--mesh WxH]\n"
                     "Umgebung: LUMIVIZ_REF_BILDSCHIRM=DISPLAYn|Index (fester Monitor), "
                     "MILKDROPREF_AUDIO_DUMP=N, MILKDROPREF_AUDIO_SEQ=N\n");
        return 2;
    }

    // --- Preset list -----------------------------------------------------------------
    std::vector<fs::path> presets;
    const fs::path targetPath = fs::absolute(target);
    if (fs::is_directory(targetPath))
    {
        for (const auto& e : fs::directory_iterator(targetPath))
        {
            if (e.is_regular_file() && e.path().extension() == L".milk")
                presets.push_back(e.path());
        }
        std::sort(presets.begin(), presets.end());
    }
    else if (fs::is_regular_file(targetPath))
    {
        presets.push_back(targetPath);
    }
    if (presets.empty())
    {
        std::fprintf(stderr, "FEHLER: keine .milk-Presets unter '%s'\n", target.c_str());
        return 2;
    }
    fs::create_directories(outDir);

    std::printf("[MilkdropRef] %d Preset(s), %d Frames, %dx%d%s\n",
                static_cast<int>(presets.size()), frames, width, height,
                silence ? ", STILLE" : "");

    // --- Window (invisible, exact client size) ----------------------------------------
    const HINSTANCE inst = GetModuleHandleW(nullptr);
    api_orig_hinstance = inst;
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = refWndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = L"MilkdropRefWindow";
    RegisterClassW(&wc);

    RECT rc;
    SetRect(&rc, 0, 0, width, height);
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    // Fixed monitor (S81): LUMIVIZ_REF_BILDSCHIRM, top left in the
    // work area; without the variable the default place as before
    int posX = CW_USEDEFAULT;
    int posY = CW_USEDEFAULT;
    lumi::tool::RefMonitor refMon;
    if (lumi::tool::findRefScreen(refMon, "[MilkdropRef]"))
    {
        posX = refMon.workArea.left;
        posY = refMon.workArea.top;
    }
    HWND hwnd = CreateWindowW(L"MilkdropRefWindow", L"MilkdropRef", WS_OVERLAPPEDWINDOW,
                              posX, posY, rc.right - rc.left,
                              rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    if (hwnd == nullptr)
    {
        std::fprintf(stderr, "FEHLER: CreateWindow\n");
        return 3;
    }
    if (show) ShowWindow(hwnd, SW_SHOWNOACTIVATE);

    // --- Start up the core -------------------------------------------------------------
    // Shell settings (protected, controlled via ini): "Press F1" overlay off,
    // otherwise there would be text in the screenshots. Version gate needed, otherwise
    // ReadConfig discards the ini (INT_VERSION/INT_SUBVERSION, defines.h)
    {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring ini(exePath);
        ini = ini.substr(0, ini.find_last_of(L'\\') + 1) + L"milk2.ini";
        WritePrivateProfileStringW(L"settings", L"version", L"200", ini.c_str());
        WritePrivateProfileStringW(L"settings", L"subversion", L"5", ini.c_str());
        WritePrivateProfileStringW(L"settings", L"show_press_f1_msg", L"0", ini.c_str());
        WritePrivateProfileStringW(L"settings", L"max_fps_w", L"60", ini.c_str());
    }
    g_plugin.PluginPreInitialize(nullptr, nullptr);

    // Enforce batch behaviour (override values AFTER PreInitialize — the
    // milk2.ini next to the exe thus stays irrelevant for the measurement run)
    g_plugin.m_bPresetLockedByUser = true;   // no automatic change
    g_plugin.m_fTimeBetweenPresets = 1e9f;
    g_plugin.m_fTimeBetweenPresetsRand = 0.0f;
    g_plugin.m_bHardCutsDisabled = true;
    g_plugin.m_bSequentialPresetOrder = true;
    // Shader upper limit (S81): the core presets m_nMaxPSVersion_ConfigPanel = 3
    // (plugin.cpp:982, comment "3 = ps_3_0") — but in the enum 3 is
    // MD2_PS_2_X (plugin.h:95). Every preset with PSVERSION=4 (= ps_3_0) thus
    // stayed black: `Helix`, `The Beauty and the Math`, the Starfield edit
    // family — the "mute" presets since S75. -1 = auto: the graphics card
    // decides (here ps_3_0), as the authors saw it under MilkDrop3.
    g_plugin.m_nMaxPSVersion_ConfigPanel = -1;
    if (meshX > 0 && meshY > 0)
    {
        g_plugin.m_nGridX = meshX;  // before PluginInitialize: allocation happens there
        g_plugin.m_nGridY = meshY;
    }
    std::printf("[MilkdropRef] Warp-Mesh %dx%d\n", g_plugin.m_nGridX, g_plugin.m_nGridY);

    // Asset layout: <base>/presets/*.milk with <base>/{textures,sprites} —
    // the core searches under m_szMilkdrop2Path\textures and m_szPresetDir
    const fs::path presetDir = presets.front().parent_path();
    const fs::path baseDir = presetDir.parent_path();
    swprintf(g_plugin.m_szMilkdrop2Path, L"%s\\", baseDir.wstring().c_str());
    swprintf(g_plugin.m_szPresetDir, L"%s\\", presetDir.wstring().c_str());

    if (!initD3d(hwnd, width, height)) return 3;
    if (g_plugin.PluginInitialize(g_device, &g_pp, hwnd, width, height) == 0)
    {
        std::fprintf(stderr, "FEHLER: PluginInitialize\n");
        return 3;
    }
    if (randomLumiviz)
    {
        const int n = writeRandomTextures();
        std::printf("[MilkdropRef] Zufall wie LumiViz: %d von 6 Rausch-Texturen "
                    "ersetzt\n", n);
        std::fflush(stdout);
        if (n != 6) return 7;  // Measuring device not in the guaranteed state
    }
    // Load seed as in LumiViz: per load one LCG step from kRandSeedInit
    unsigned int loadSeed = lumi::randomness::kRandSeedInit;

    // --- Batch -------------------------------------------------------------------------
    unsigned char pcmL[kSamples];
    unsigned char pcmR[kSamples];
    int rc2 = 0;
    for (const fs::path& preset : presets)
    {
        std::printf("\n[MilkdropRef] === %s ===\n", preset.filename().string().c_str());
        std::fflush(stdout);
        g_plugin.m_bInitialPresetSelected = true;  // no random start preset
        g_plugin.m_UI_mode = UI_REGULAR;
        std::printf("[MilkdropRef] EEL-rand: %u Zuege vor LoadPreset\n", lumi_rand_zaehler);
        // Stream to the process start: "fresh process, this preset first"
        // (the start preset has already drawn during start-up, S80)
        if (randomLumiviz) lumi_rand_reset();
        g_plugin.LoadPreset(preset.wstring().c_str(), 0.0f);
        std::printf("[MilkdropRef] EEL-rand: %u Zuege nach LoadPreset\n", lumi_rand_zaehler);
        loadSeed = lumi::randomness::lcg(loadSeed);
        if (randomLumiviz)
        {
            const auto rp = lumi::randomness::randPreset(loadSeed);
            std::printf("[MilkdropRef] Zufall: Ladungs-Seed 0x%08x, rand_preset "
                        "%.6f %.6f %.6f %.6f\n", loadSeed, rp[0], rp[1], rp[2], rp[3]);
            std::fflush(stdout);
        }

        // Acceptance of the measuring device (S75): if LoadPreset fails, the core falls
        // into its preset BROWSER — which draws a directory overlay
        // into the image. A comparison against it yields a number that looks like a
        // measured value and is not one (calibration rule 8: the reference is
        // itself a measuring device). Instead of leaving the overlay: report it
        // and reset the UI mode, so that at least the image is clean.
        // The caller (compare_milkref.py) then gives the verdict REF-STUMM.
        if (g_plugin.m_UI_mode != UI_REGULAR)
        {
            std::printf("[MilkdropRef] PRESET-NICHT-GELADEN (Kern im UI-Modus %d)\n",
                        static_cast<int>(g_plugin.m_UI_mode));
            std::fflush(stdout);
            g_plugin.m_UI_mode = UI_REGULAR;
            rc2 = 5;
        }

        // Report the size of the feedback buffer (S75): the core keeps `m_lpVS` in
        // m_nTexSizeX/Y, NOT in window size. If that deviates from our
        // buffer, a shared cold start seed is only valid if it is
        // defined BY POSITION — with a different width, a sequential noise stream
        // would yield a completely different start image and thus
        // a false finding for every feedback preset (question by Patrik).
        int seedW = 0;
        int seedH = 0;
        // Seed BEFORE the first frame (S81; until then after frame 0, one frame
        // later than LumiViz). The core clears VS0 itself in the first frame after a
        // resize, IN THE MIDDLE of RenderFrame and directly before the warp
        // (`milkdropfs.cpp:971`, m_nFramesSinceResize == 0) — a seed scattered
        // earlier would be gone. Hence the counter to 1: the first warp
        // reads the seed as in LumiViz. Otherwise only
        // ClearErrors in LoadPreset depends on the counter (> 4, plugin.cpp:7206) — no
        // influence on the image.
        const bool seedOk = injectSeed(seed, seedW, seedH);
        if (seed != lumi::seed::kSeedAus)
        {
            if (!seedOk)
            {
                std::fprintf(stderr, "[MilkdropRef] FEHLER: Saat nicht eingespeist\n");
                return 8;  // Measuring device not in the guaranteed state
            }
            g_plugin.m_nFramesSinceResize = 1;
        }
        std::printf("[MilkdropRef] Feedback-Puffer: %dx%d (Fenster %dx%d), "
                    "Saat 0x%X%s\n", seedW, seedH, width, height, seed,
                    seed != lumi::seed::kSeedAus ? " eingespeist" : "");
        std::fflush(stdout);

        int uiToggles = 0;
        for (int f = 0; f < frames; ++f)
        {
            // The core also tips into the preset browser IN THE MIDDLE of a run (S75:
            // only seen after the reset before LoadPreset — the overlay was
            // in the image again and turned a false finding into a
            // false OK). Therefore reset and count per frame.
            if (g_plugin.m_UI_mode != UI_REGULAR)
            {
                ++uiToggles;
                g_plugin.m_UI_mode = UI_REGULAR;
            }
            lumi::synth::Options synthOpt;
            synthOpt.pattern = pattern;
            synthOpt.flavor = lumi::synth::Flavor::Milkdrop;
            synthOpt.silence = silence;
            buildPcm(f, synthOpt, pcmL, pcmR);
            if (randomLumiviz) setRandomState(loadSeed);
            const unsigned int drawsBefore = lumi_rand_zaehler;
            if (g_plugin.PluginRender(pcmL, pcmR) == 0)
            {
                std::fprintf(stderr, "[MilkdropRef] RENDER-ABBRUCH bei Frame %d\n", f);
                rc2 = 4;
                break;
            }
            if (f < 5)
                std::printf("[MilkdropRef] EEL-rand: Frame %d zog %u (Stand %u)\n", f,
                            lumi_rand_zaehler - drawsBefore, lumi_rand_zaehler);
            // Audio sequence (S80): PCM of all frames < N, in the last one additionally the
            // aligned wave (AlignWaves) and mysound.imm — expected values for
            // MilkdropAudio (the alignment depends on the previous frame, hence a SEQUENCE)
            {
                static const int seqFrames = [] {
                    const char* e = std::getenv("MILKDROPREF_AUDIO_SEQ");
                    return e ? std::atoi(e) : 0;
                }();
                if (f < seqFrames)
                {
                    std::printf("[MilkdropRef] SEQ f%d pcmL:", f);
                    for (int i = 0; i < 576; ++i)
                        std::printf(" %d", static_cast<int>(static_cast<signed char>(pcmL[i])));
                    std::printf("\n[MilkdropRef] SEQ f%d pcmR:", f);
                    for (int i = 0; i < 576; ++i)
                        std::printf(" %d", static_cast<int>(static_cast<signed char>(pcmR[i])));
                    std::printf("\n");
                    if (f == seqFrames - 1)
                    {
                        for (int ch = 0; ch < 2; ++ch)
                        {
                            std::printf("[MilkdropRef] SEQ aligned%d:", ch);
                            for (int i = 0; i < 576; ++i)
                                std::printf(" %.0f", g_plugin.m_sound.fWaveform[ch][i]);
                            std::printf("\n");
                        }
                        std::printf("[MilkdropRef] SEQ imm: %.6f %.6f %.6f\n",
                                    g_plugin.mysound.imm[0], g_plugin.mysound.imm[1],
                                    g_plugin.mysound.imm[2]);
                    }
                }
            }
            // Audio output (S80): waveform + spectrum of the core for one
            // frame — expected values for the MilkdropFft port
            {
                static const int dumpFrame = [] {
                    const char* e = std::getenv("MILKDROPREF_AUDIO_DUMP");
                    return e ? std::atoi(e) : -1;
                }();
                if (f == dumpFrame)
                {
                    // Input of the FFT = the PCM of this frame (signed).
                    // NOT m_sound.fWaveform: AlignWaves() has already shifted that after
                    // the analysis (pluginshell.cpp:1324).
                    std::printf("[MilkdropRef] AUDIO f%d wave0:", f);
                    for (int i = 0; i < 576; ++i)
                        std::printf(" %d", static_cast<int>(static_cast<signed char>(pcmL[i])));
                    std::printf("\n[MilkdropRef] AUDIO f%d aligned0:", f);
                    for (int i = 0; i < 576; ++i)
                        std::printf(" %.0f", g_plugin.m_sound.fWaveform[0][i]);
                    std::printf("\n[MilkdropRef] AUDIO f%d spec0:", f);
                    for (int i = 0; i < 512; ++i)
                        std::printf(" %.6f", g_plugin.m_sound.fSpectrum[0][i]);
                    std::printf("\n");
                }
            }
            // Shader diagnosis (S81): which level did the core choose, and
            // are the warp/comp shaders compiled? After frame 2, because the core
            // loads presets over several frames via LoadPresetTick.
            if (f == 2)
            {
                // Levels as MD2_PS_*: 2 = ps_2_0, 3 = ps_2_x, 4 = ps_3_0.
                // "karte" = what the device reports, "max" = what the core uses
                std::printf("[MilkdropRef] Shader: karte %d, max %d, Preset warp %d "
                            "comp %d, warp %s comp %s\n", g_plugin.m_nMaxPSVersion_DX9,
                            g_plugin.m_nMaxPSVersion,
                            g_plugin.m_pState->m_nWarpPSVersion,
                            g_plugin.m_pState->m_nCompPSVersion,
                            g_plugin.m_shaders.warp.ptr ? "ok" : "FEHLT",
                            g_plugin.m_shaders.comp.ptr ? "ok" : "FEHLT");
                std::fflush(stdout);
            }
            // (Until S81 the seed was here AFTER frame 0 — one frame later than
            // in LumiViz, whose first warp already reads the seed. Now before
            // the loop, with the first clear skipped, see above.)
            pumpMessages();
        }

        if (uiToggles)
        {
            std::printf("[MilkdropRef] UI-MENUE-KIPP in %d von %d Frames "
                        "(zurueckgesetzt)\n", uiToggles, frames);
            std::fflush(stdout);
        }

        FrameStats st;
        const std::wstring bmp =
            (fs::absolute(outDir) / (preset.stem().wstring() + L"_ref.bmp")).wstring();
        if (dumpBackbuffer(bmp, &st))
        {
            std::printf("[MilkdropRef] Screenshot: %ls — mean RGB=(%.3f, %.3f, %.3f), "
                        "Luma min=%.3f max=%.3f\n",
                        bmp.c_str(), st.meanR, st.meanG, st.meanB, st.minLuma, st.maxLuma);
        }
        else
        {
            std::fprintf(stderr, "[MilkdropRef] READBACK FEHLGESCHLAGEN\n");
            rc2 = 4;
        }
        std::fflush(stdout);
    }

    g_plugin.PluginQuit();
    if (g_device != nullptr) g_device->Release();
    if (g_d3d9 != nullptr) g_d3d9->Release();
    DestroyWindow(hwnd);
    return rc2;
}
