/**
 ****************************************************************************************
 * @file   milkdropref_main.cpp
 * @brief  MilkdropRef — Ground-Truth-Renderer um den ORIGINALEN MilkDrop3-Kern
 *         (Session 63, AvsRef-Vorbild): rendert .milk-Presets mit vis_milk2
 *         (D3D9) in ein unsichtbares Fenster, dumpt den letzten Frame als BMP
 *         und meldet Pixel-Statistik im AvsStandalone-Format.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * Aufruf:
 *   MilkdropRef <preset.milk|ordner> [--frames N] [--out DIR] [--size WxH]
 *               [--silence] [--show] [--audio-muster klassisch|musik]
 *               [--zufall-lumiviz] [--saat N] [--mesh WxH]
 *   (vollstaendige Referenz inkl. Umgebungsvariablen: README.md)
 *
 * - Fenster: `LUMIVIZ_REF_BILDSCHIRM=DISPLAYn` legt es auf einen festen
 *   Monitor (S81, RefBildschirm.hpp) — ohne Variable Standardort.
 * - Audio: synthetisch, formelgleich zu MilkdropStandalone::feedSyntheticAudio
 *   (t = frame/60, 576 Samples 8-bit-PCM, 128-Mitte) — `--silence` liefert
 *   Null-Signal (Hunger-Test).
 * - Zeit: der Kern misst WANDUHR (DoTime); EnforceMaxFPS taktet windowed auf
 *   60 fps, damit Sim-Zeit ~ frame/60 bleibt. Vergleich deshalb IMMER ueber
 *   Statistik/Montagen, nie Pixelgleichheit (§9, GPU + Wanduhr).
 * - Texturen/Sprites: m_szMilkdrop2Path wird auf den GROSSELTERN-Ordner des
 *   Presets gesetzt (Asset-Layout asset/Milkdrop3/{presets,textures,sprites}).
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

// Messzugriff (S80): `m_sound` (Wellenform + Spektrum des Kerns) ist in
// CPluginShell `protected`. Fuer die Audio-Ausgabe (MILKDROPREF_AUDIO_DUMP)
// wird die Sichtbarkeit NUR in dieser Uebersetzungseinheit geoeffnet — die
// Speicheranordnung bleibt gleich, der Kern wird nicht veraendert. Die
// Standard-Header stehen bewusst DAVOR, damit das nicht in sie hineinwirkt.
#define protected public
#include "plugin.h"
#undef protected

// Der synthetische Klang kommt seit S74 aus der GEMEINSAMEN Quelle, die auch
// die beiden LumiViz-Standalones und AvsRef einbinden — vorher stand die
// Formel hier als Kopie mit dem Kommentar "formelgleich zu ...".
#include "SynthAudio.hpp"

// Fester Monitor fuer Referenzlaeufe (S81), geteilt mit MilkdropStandalone.
#include "RefBildschirm.hpp"

// Kaltstart-Saat, geteilt mit der App (S75) — siehe saatEinspeisen().
#include "visualizers/KaltstartSaat.hpp"
#include "visualizers/milkdrop/MilkdropZufall.hpp"

// --- Globals, die der Kern erwartet (Vorbild Milkdrop2PcmVisualizer.cpp) ---------------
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

/// D3D9-Device wie in der Vorlage (windowed, COPY-SwapEffect: Backbuffer
/// bleibt nach Present lesbar — Grundlage fuer den Readback)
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
    // Welche Grafikkarte misst (S81)? Der Kern paart ps_3_0 mit vs_1_1
    // (plugin.cpp:3350) — D3D9 verlangt vs_3_0 dazu; strenge Treiber zeichnen
    // dann still nichts. Das Log nennt den Adapter, damit ein „stummes“ Preset
    // nicht dem Port angelastet wird.
    D3DADAPTER_IDENTIFIER9 id;
    if (SUCCEEDED(g_d3d9->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id)))
        std::printf("[MilkdropRef] Adapter: %s\n", id.Description);
    return true;
}

/// Synthetisches Audio aus der GEMEINSAMEN SynthAudio.hpp (S74) als 8-bit-PCM
/// mit 128-Mitte. Bis S74 stand die Formel hier als Kopie mit dem Kommentar
/// „formelgleich zu MilkdropStandalone::feedSyntheticAudio" — jetzt binden
/// beide dieselbe Datei ein. Vorgabe ergibt Bit fuer Bit dasselbe PCM.
///
/// MilkDrop rechnet seine FFT SELBST aus diesem PCM; das Spektrum, das
/// LumiViz seinem Milkdrop-Knoten fertig hinlegt, kommt hier also gar nicht
/// vor. Im Muster `musik` faellt das weniger ins Gewicht als im klassischen:
/// dort stammen Wellenform und Spektrum aus denselben Bandhuellkurven, eine
/// FFT ueber die Wellenform ergibt also dasselbe Bild.
void buildPcm(int frame, const lumi::synth::Optionen& opt, unsigned char* left,
              unsigned char* right)
{
    if (opt.silence)
    {
        // Stille = 0 (Zweierkomplement, s. unten). Bis S80 stand hier 128 —
        // der Kern las das als −128, also volles negatives Gleichsignal.
        std::memset(left, 0, kSamples);
        std::memset(right, 0, kSamples);
        return;
    }
    static lumi::synth::Frame klang;
    lumi::synth::create(frame, opt, klang);
    // BEFUND S80: Winamp liefert VORZEICHENBEHAFTETE 8-bit-Werte (das obere
    // Byte der 16-bit-Samples, `VIS.cpp:766/774`), und der Kern wandelt mit
    // `(pcm ^ 128) - 128` (pluginshell.cpp:1668) — er erwartet Zweierkomplement.
    // Bis S80 stand hier `+ 128` (Mitte 128): der Kern sah dann v-128 fuer
    // positive und v+128 fuer negative Werte, eine zerhackte Wellenform mit viel
    // Breitband — in Custom-Waves, Spektrum und bass/mid/treb. AvsRef macht es
    // richtig (`sw & 0xFF`). Alle MilkDrop-Referenzzahlen davor stehen unter
    // diesem Vorbehalt.
    const auto zuByte = [](float x) {
        const long v = std::lround(static_cast<double>(x) * 127.0);
        return static_cast<unsigned char>(static_cast<unsigned long>(v) & 0xFFu);
    };
    for (int i = 0; i < kSamples; ++i)
    {
        left[i] = zuByte(klang.wave[i * 2 + 0]);
        right[i] = zuByte(klang.wave[i * 2 + 1]);
    }
}

struct FrameStats
{
    double meanR = 0.0, meanG = 0.0, meanB = 0.0;
    double minLuma = 1.0, maxLuma = 0.0;
};

/// Backbuffer -> Systemspeicher -> BMP (32 bpp, top-down, BGRX) + Statistik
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

        // Statistik (BGRX)
        FrameStats st;
        double sumR = 0.0, sumG = 0.0, sumB = 0.0;
        const size_t n = static_cast<size_t>(w) * h;
        for (size_t p = 0; p < n; ++p)
        {
            const double b = pixels[p * 4 + 0] / 255.0;
            const double g = pixels[p * 4 + 1] / 255.0;
            const double r = pixels[p * 4 + 2] / 255.0;
            pixels[p * 4 + 3] = 0;  // Alpha nullen wie AvsRef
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
 * @brief Streut die Kaltstart-Saat in BEIDE Feedback-Texturen des Kerns.
 *
 * Warum ueberhaupt (S75): LumiViz saet beim Kaltstart Rauschen ein, der
 * Original-Kern startet mit genulltem VRAM. Presets ohne eigene Energiequelle
 * zuenden deshalb nur bei uns — `Starfield`, `Helix`, `The Beauty and the Math`
 * bleiben in der Referenz schwarz. Bis S74 fiel das nicht auf, weil der
 * Vergleich als Stapel lief und jedes Preset das Bild des Vorgaengers erbte.
 *
 * `m_lpVS` ist ein Render-Target in D3DPOOL_DEFAULT und damit nicht direkt
 * lockbar. Weg: lockbare Offscreen-Plain-Surface fuellen, dann `StretchRect`
 * auf die Textur-Surface.
 *
 * @param seed  Startwert; `lumi::saat::kSeedAus` (0) laesst die Puffer in Ruhe.
 * @param outW,outH  gemessene Puffergroesse — der Aufrufer meldet sie, damit
 *        `compare_milkref.py` pruefen kann, ob beide Seiten gleich gross sind.
 *        Sind sie es NICHT, ergibt derselbe Seed verschiedene Startbilder und
 *        jedes rueckgekoppelte Preset meldet einen Scheinbefund (Frage Patrik,
 *        S75) — der Vergleich ist dann im Saat-Modus ungueltig.
 */
static bool saatEinspeisen(unsigned int seed, int& outW, int& outH)
{
    outW = outH = 0;
    // g_device statt g_plugin.GetDevice() — letzteres ist protected in
    // CPluginShell; der Host haelt das Device ohnehin selbst.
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
        if (seed == lumi::saat::kSeedAus) continue;  // nur vermessen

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
                lumi::saat::basis(static_cast<int>(desc.Width),
                                  static_cast<int>(desc.Height), seed);
            // Saat liegt als RGBA vor, D3DFMT_A8R8G8B8/X8R8G8B8 als BGRA.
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
// --zufall-lumiviz (S80): dieselben Zufallsdaten wie LumiViz in den Kern
// =============================================================================
//
// Das Original wuerfelt Rausch-Texturen aus der UHR und rand_preset/rot_* aus
// rand() — zwei Referenzlaeufe zeigen dann verschiedene Bilder, und ein
// Vergleich mit LumiViz misst vor allem den Wuerfel (Befund S80, `martin -
// stratospheric turbulences`). Der Host schreibt deshalb nach dem Hochfahren
// bzw. vor jedem Frame genau die Werte hinein, die LumiViz benutzt
// (MilkdropZufall.hpp). Der Kern selbst bleibt unangetastet — derselbe Weg
// wie --saat. Grenze: rand_frame wuerfelt der Kern MITTEN im Frame neu.

// Zug-Zaehler des EEL-rand() (Messkopie patched/nseel-cfunc.c, S80)
extern "C" unsigned int lumi_rand_zaehler;
extern "C" void lumi_rand_reset(void);

/// Rausch-Texturen des Kerns mit den LumiViz-Bytes ueberschreiben.
/// Liefert die Zahl der ersetzten Texturen (erwartet: 6).
static int zufallTexturenSchreiben()
{
    static const wchar_t* kNames[6] = {L"noise_lq", L"noise_lq_lite", L"noise_mq",
                                       L"noise_hq", L"noisevol_lq", L"noisevol_hq"};
    const auto images = lumi::zufall::rauschbilder();
    int ersetzt = 0;
    for (TexInfo& t : g_plugin.m_textures)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (wcscmp(t.texname, kNames[i]) != 0 || t.texptr == nullptr) continue;
            const lumi::zufall::Rauschbild& b = images[static_cast<size_t>(i)];
            const int n = b.size;
            // RGBA (LumiViz, Byte 0 = R) -> A8R8G8B8 im Speicher: B, G, R, A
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
            ++ersetzt;
        }
    }
    return ersetzt;
}

/// rand_preset und rot_*-Parameter des aktuellen Zustands auf die LumiViz-Werte
/// setzen. Vor JEDEM Frame gerufen: LoadPreset laedt verzoegert (Shader-Compile
/// ueber mehrere Frames) und wuerfelt erst beim Umschalten des Zustands.
static void zufallZustandSetzen(unsigned int ladungsSeed)
{
    CState* s = g_plugin.m_pState;
    if (s == nullptr) return;
    const auto rp = lumi::zufall::randPreset(ladungsSeed);
    s->m_rand_preset = D3DXVECTOR4(rp[0], rp[1], rp[2], rp[3]);
    const auto rot = lumi::zufall::rotWerte(ladungsSeed);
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
    unsigned int seed = lumi::saat::kSeedAus;  // Vorgabe: wie bisher ohne Saat
    bool zufallLumiviz = false;  // S80: Zufallsdaten wie LumiViz (s. oben)
    int meshX = 0;               // S80: 0 = Kern-Vorgabe (64x64)
    int meshY = 0;
    // --audio-muster (S74): klassisch = Sinus+Beat-Puls wie bisher, musik =
    // aus einer Aufnahme abgeleitete Huellkurven. Beides aus SynthAudio.hpp,
    // die MilkdropStandalone genauso einbindet.
    lumi::synth::Muster pattern = lumi::synth::Muster::Klassisch;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (arg == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (arg == "--silence") silence = true;
        else if (arg == "--show") show = true;
        else if (arg == "--zufall-lumiviz") zufallLumiviz = true;
        else if (arg == "--mesh" && i + 1 < argc)
        {
            // Warp-Mesh (S80): MilkDrop3 legt 64x64 fest im Code fest
            // (plugin.cpp:1205), das Winamp-Original und LumiViz rechnen 32x24.
            // Bei per_pixel-Code mit rand() zieht jeder Gitterpunkt einen Wert
            // — verschiedene Meshes ergeben dann verschiedene Bilder.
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
            // Startwert des Feedback-Puffers; 0 = aus (Bestandsverhalten).
            // Basis 0 => "0x..." wird als hex gelesen, wie auf unserer Seite.
            seed = static_cast<unsigned int>(std::strtoul(argv[++i], nullptr, 0));
        }
        else if (arg == "--audio-muster" && i + 1 < argc)
        {
            if (!lumi::synth::musterAusText(argv[++i], pattern))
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

    // --- Preset-Liste ----------------------------------------------------------------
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

    // --- Fenster (unsichtbar, exakte Client-Groesse) ----------------------------------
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
    // Fester Monitor (S81): LUMIVIZ_REF_BILDSCHIRM, oben links im
    // Arbeitsbereich; ohne Variable der Standardort wie bisher
    int posX = CW_USEDEFAULT;
    int posY = CW_USEDEFAULT;
    lumi::werkzeug::RefMonitor refMon;
    if (lumi::werkzeug::refBildschirmSuchen(refMon, "[MilkdropRef]"))
    {
        posX = refMon.arbeit.left;
        posY = refMon.arbeit.top;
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

    // --- Kern hochfahren ---------------------------------------------------------------
    // Shell-Settings (protected, per ini gesteuert): "Press F1"-Overlay aus,
    // sonst stuende Text in den Screenshots. Versions-Gate noetig, sonst
    // verwirft ReadConfig die ini (INT_VERSION/INT_SUBVERSION, defines.h)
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

    // Batch-Verhalten erzwingen (Werte NACH PreInitialize ueberschreiben — die
    // milk2.ini neben der Exe bleibt damit irrelevant fuer den Messlauf)
    g_plugin.m_bPresetLockedByUser = true;   // kein Auto-Wechsel
    g_plugin.m_fTimeBetweenPresets = 1e9f;
    g_plugin.m_fTimeBetweenPresetsRand = 0.0f;
    g_plugin.m_bHardCutsDisabled = true;
    g_plugin.m_bSequentialPresetOrder = true;
    // Shader-Obergrenze (S81): der Kern setzt m_nMaxPSVersion_ConfigPanel = 3
    // vor (plugin.cpp:982, Kommentar „3 = ps_3_0") — im Enum ist 3 aber
    // MD2_PS_2_X (plugin.h:95). Jedes Preset mit PSVERSION=4 (= ps_3_0) blieb
    // dadurch schwarz: `Helix`, `The Beauty and the Math`, die Starfield-edit-
    // Familie — die „stummen“ Presets seit S75. -1 = auto: die Grafikkarte
    // entscheidet (hier ps_3_0), wie es die Autoren unter MilkDrop3 sahen.
    g_plugin.m_nMaxPSVersion_ConfigPanel = -1;
    if (meshX > 0 && meshY > 0)
    {
        g_plugin.m_nGridX = meshX;  // vor PluginInitialize: dort wird allokiert
        g_plugin.m_nGridY = meshY;
    }
    std::printf("[MilkdropRef] Warp-Mesh %dx%d\n", g_plugin.m_nGridX, g_plugin.m_nGridY);

    // Asset-Layout: <basis>/presets/*.milk mit <basis>/{textures,sprites} —
    // der Kern sucht unter m_szMilkdrop2Path\textures und m_szPresetDir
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
    if (zufallLumiviz)
    {
        const int n = zufallTexturenSchreiben();
        std::printf("[MilkdropRef] Zufall wie LumiViz: %d von 6 Rausch-Texturen "
                    "ersetzt\n", n);
        std::fflush(stdout);
        if (n != 6) return 7;  // Messgeraet nicht im zugesagten Zustand
    }
    // Ladungs-Seed wie LumiViz: je Ladung ein LCG-Schritt ab kRandSeedInit
    unsigned int ladungsSeed = lumi::zufall::kRandSeedInit;

    // --- Batch -------------------------------------------------------------------------
    unsigned char pcmL[kSamples];
    unsigned char pcmR[kSamples];
    int rc2 = 0;
    for (const fs::path& preset : presets)
    {
        std::printf("\n[MilkdropRef] === %s ===\n", preset.filename().string().c_str());
        std::fflush(stdout);
        g_plugin.m_bInitialPresetSelected = true;  // kein Zufalls-Startpreset
        g_plugin.m_UI_mode = UI_REGULAR;
        std::printf("[MilkdropRef] EEL-rand: %u Zuege vor LoadPreset\n", lumi_rand_zaehler);
        // Strom auf den Prozessstart: „frischer Prozess, dieses Preset zuerst"
        // (das Startpreset beim Hochfahren hat schon gezogen, S80)
        if (zufallLumiviz) lumi_rand_reset();
        g_plugin.LoadPreset(preset.wstring().c_str(), 0.0f);
        std::printf("[MilkdropRef] EEL-rand: %u Zuege nach LoadPreset\n", lumi_rand_zaehler);
        ladungsSeed = lumi::zufall::lcg(ladungsSeed);
        if (zufallLumiviz)
        {
            const auto rp = lumi::zufall::randPreset(ladungsSeed);
            std::printf("[MilkdropRef] Zufall: Ladungs-Seed 0x%08x, rand_preset "
                        "%.6f %.6f %.6f %.6f\n", ladungsSeed, rp[0], rp[1], rp[2], rp[3]);
            std::fflush(stdout);
        }

        // Abnahme des Messmittels (S75): scheitert LoadPreset, faellt der Kern
        // in seinen Preset-BROWSER — und der zeichnet ein Verzeichnis-Overlay
        // ins Bild. Ein Vergleich dagegen liefert eine Zahl, die wie ein
        // Messwert aussieht und keiner ist (Kalibrier-Regel 8: die Referenz ist
        // selbst ein Messgeraet). Statt das Overlay stehen zu lassen: melden
        // und den UI-Modus zuruecksetzen, damit wenigstens das Bild sauber ist.
        // Der Aufrufer (compare_milkref.py) urteilt dann REF-STUMM.
        if (g_plugin.m_UI_mode != UI_REGULAR)
        {
            std::printf("[MilkdropRef] PRESET-NICHT-GELADEN (Kern im UI-Modus %d)\n",
                        static_cast<int>(g_plugin.m_UI_mode));
            std::fflush(stdout);
            g_plugin.m_UI_mode = UI_REGULAR;
            rc2 = 5;
        }

        // Groesse des Feedback-Puffers melden (S75): der Kern haelt `m_lpVS` in
        // m_nTexSizeX/Y, NICHT in Fenstergroesse. Weicht das von unserem
        // Puffer ab, ist eine gemeinsame Kaltstart-Saat nur dann gueltig, wenn
        // sie POSITIONSBASIERT definiert ist — ein sequentieller Rauschstrom
        // ergaebe bei anderer Breite ein voellig anderes Startbild und damit
        // einen Scheinbefund ueber jedes rueckgekoppelte Preset (Frage Patrik).
        int saatW = 0;
        int saatH = 0;
        // Saat VOR dem ersten Frame (S81; bis dahin nach Frame 0, einen Frame
        // spaeter als LumiViz). Der Kern loescht VS0 im ersten Frame nach einem
        // Resize selbst, MITTEN in RenderFrame und direkt vor dem Warp
        // (`milkdropfs.cpp:971`, m_nFramesSinceResize == 0) — eine vorher
        // gestreute Saat waere weg. Deshalb den Zaehler auf 1: der erste Warp
        // liest die Saat wie bei LumiViz. Sonst haengt am Zaehler nur
        // ClearErrors in LoadPreset (> 4, plugin.cpp:7206) — kein Einfluss aufs
        // Bild.
        const bool saatOk = saatEinspeisen(seed, saatW, saatH);
        if (seed != lumi::saat::kSeedAus)
        {
            if (!saatOk)
            {
                std::fprintf(stderr, "[MilkdropRef] FEHLER: Saat nicht eingespeist\n");
                return 8;  // Messgeraet nicht im zugesagten Zustand
            }
            g_plugin.m_nFramesSinceResize = 1;
        }
        std::printf("[MilkdropRef] Feedback-Puffer: %dx%d (Fenster %dx%d), "
                    "Saat 0x%X%s\n", saatW, saatH, width, height, seed,
                    seed != lumi::saat::kSeedAus ? " eingespeist" : "");
        std::fflush(stdout);

        int uiKipp = 0;
        for (int f = 0; f < frames; ++f)
        {
            // Der Kern kippt auch MITTEN im Lauf in den Preset-Browser (S75:
            // erst nach dem Reset vor LoadPreset gesehen — das Overlay stand
            // wieder im Bild und machte aus einem Scheinbefund ein
            // Schein-OK). Deshalb je Frame zuruecksetzen und zaehlen.
            if (g_plugin.m_UI_mode != UI_REGULAR)
            {
                ++uiKipp;
                g_plugin.m_UI_mode = UI_REGULAR;
            }
            lumi::synth::Optionen synthOpt;
            synthOpt.pattern = pattern;
            synthOpt.geschmack = lumi::synth::Geschmack::Milkdrop;
            synthOpt.silence = silence;
            buildPcm(f, synthOpt, pcmL, pcmR);
            if (zufallLumiviz) zufallZustandSetzen(ladungsSeed);
            const unsigned int zuegeVorher = lumi_rand_zaehler;
            if (g_plugin.PluginRender(pcmL, pcmR) == 0)
            {
                std::fprintf(stderr, "[MilkdropRef] RENDER-ABBRUCH bei Frame %d\n", f);
                rc2 = 4;
                break;
            }
            if (f < 5)
                std::printf("[MilkdropRef] EEL-rand: Frame %d zog %u (Stand %u)\n", f,
                            lumi_rand_zaehler - zuegeVorher, lumi_rand_zaehler);
            // Audio-Folge (S80): PCM aller Frames < N, im letzten zusaetzlich die
            // ausgerichtete Welle (AlignWaves) und mysound.imm — Sollwerte fuer
            // MilkdropAudio (Ausrichtung haengt am Vorframe, darum eine FOLGE)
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
            // Audio-Ausgabe (S80): Wellenform + Spektrum des Kerns fuer einen
            // Frame — Sollwerte fuer den MilkdropFft-Port
            {
                static const int dumpFrame = [] {
                    const char* e = std::getenv("MILKDROPREF_AUDIO_DUMP");
                    return e ? std::atoi(e) : -1;
                }();
                if (f == dumpFrame)
                {
                    // Eingang des FFT = das PCM dieses Frames (vorzeichenbehaftet).
                    // NICHT m_sound.fWaveform: das hat AlignWaves() nach der
                    // Analyse schon verschoben (pluginshell.cpp:1324).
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
            // Shader-Diagnose (S81): welche Stufe hat der Kern gewaehlt, und
            // sind Warp-/Comp-Shader uebersetzt? Nach Frame 2, weil der Kern
            // Presets ueber LoadPresetTick in mehreren Frames laedt.
            if (f == 2)
            {
                // Stufen als MD2_PS_*: 2 = ps_2_0, 3 = ps_2_x, 4 = ps_3_0.
                // „karte" = was das Geraet meldet, „max" = was der Kern nutzt
                std::printf("[MilkdropRef] Shader: karte %d, max %d, Preset warp %d "
                            "comp %d, warp %s comp %s\n", g_plugin.m_nMaxPSVersion_DX9,
                            g_plugin.m_nMaxPSVersion,
                            g_plugin.m_pState->m_nWarpPSVersion,
                            g_plugin.m_pState->m_nCompPSVersion,
                            g_plugin.m_shaders.warp.ptr ? "ok" : "FEHLT",
                            g_plugin.m_shaders.comp.ptr ? "ok" : "FEHLT");
                std::fflush(stdout);
            }
            // (Bis S81 stand hier die Saat NACH Frame 0 — einen Frame spaeter als
            // bei LumiViz, deren erster Warp die Saat schon liest. Jetzt vor
            // der Schleife, mit uebersprungener Erstloeschung, s. oben.)
            pumpMessages();
        }

        if (uiKipp)
        {
            std::printf("[MilkdropRef] UI-MENUE-KIPP in %d von %d Frames "
                        "(zurueckgesetzt)\n", uiKipp, frames);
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
