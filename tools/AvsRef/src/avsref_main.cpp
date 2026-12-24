/**
 ****************************************************************************************
 * @file   avsref_main.cpp
 * @brief  AvsRef — reference renderer around the ORIGINAL vis_avs render core
 *         (C_RenderListClass::render on a memory framebuffer, without Winamp/
 *         window/DDraw). Counterpart of AvsStandalone for side-by-side
 *         and diff comparisons (Session 46).
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Usage:
 *   AvsRef <presetFileOrFolder> [--frames N] [--out DIR] [--size WxH]
 *          [--save-every M] [--beat-period N] [--tick-hz N]
 *
 * - Audio is synthetic and BYTE-IDENTICAL to the LumiViz side:
 *   signal as in AvsStandalone::feedSyntheticAudio (sine 220 Hz + beat pulse
 *   ~120 BPM, frame-paced with t = frame/60) and float->byte mapping as in
 *   MultiEffectVisualizer::buildVisData (kSpecGain=8 + AVS log curve,
 *   waveform int(w*127)&0xFF).
 * - Beat: original onset logic from main.cpp:290-329 (byte waveform) +
 *   refineBeat (bpm.cpp, cfg_smartbeat=0 = original default, deterministic).
 *   --beat-period N instead forces a beat exactly every N frames.
 * - Output per preset: last frame as a 32 bpp BMP (memory layout 0x00RRGGBB
 *   = BGRX, top-down) + luma statistics in the AvsStandalone format.
 ****************************************************************************************
 */

#include <windows.h>

#include "r_defs.h"
#include "rlib.h"
#include "r_list.h"
#include "avs_eelif.h"
#include "bpm.h"
#include "timing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Get rid of the windows.h macros min/max — the AVS headers above are
// already parsed with them, from here on std:: applies
#undef min
#undef max

#include <algorithm>
#include <string>
#include <vector>

// Since S74 the synthetic sound comes from the SHARED source that the two
// standalones include as well — before, the formula was here as a copy
// with the comment "same formula as …". The header is deliberately Qt-free and
// C++14-capable, so that this 32-bit legacy project can compile it.
#include "SynthAudio.hpp"

namespace
{
// std::clamp would need C++17 — the legacy code stays on the MSVC default
inline float clampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/// Fixed start value of the CRT random stream per preset — makes the reference
/// reproducible (see the comment at the call site after __LoadPreset).
constexpr unsigned int kRandSeed = 1u;
} // namespace

/// Diagnosis from the patched ns-eel (S74): fragment sizes of the JIT table
extern "C" void nseel_dumpFragmentSizes(void);

// Render core globals (counterpart of render.cpp, which we do not compile)
C_RenderListClass* g_render_effects = NULL;
C_RLibrary* g_render_library = NULL;

namespace
{

// --- Synthetic audio: from the shared SynthAudio.hpp (S74) -------------------------------
// The flavour is `Avs` — one beat factor over all bins, just as
// AvsStandalone feeds it. Bit for bit the same signal as before S74.
typedef lumi::synth::Frame SyntheticFrame;

// --- Float->byte: EXACTLY MultiEffectVisualizer::buildVisData ----------------------------
unsigned char specByte(const float* chan, int i)
{
    constexpr float kSpecGain = 8.0f;
    constexpr int kWinampRealBands = 512;
    if (i >= kWinampRealBands) return 0;
    const float s = chan[static_cast<size_t>(i) * 512 / kWinampRealBands];
    const float lin = clampF(s * kSpecGain, 0.0f, 1.0f);
    const float logv = logf(lin * 60.0f + 1.0f) / logf(60.0f);
    return static_cast<unsigned char>(clampF(logv, 0.0f, 1.0f) * 255.0f);
}

unsigned char waveByte(const float* chan, int i)
{
    const float w = chan[i];  // 576 entries per channel -> index 1:1
    const int sw = clampI(static_cast<int>(w * 127.0f), -128, 127);
    return static_cast<unsigned char>(sw & 0xFF);
}

/// visdata[0]=spectrum L/R (log-scaled), visdata[1]=waveform L/R (signed bytes)
void buildVisData(const SyntheticFrame& in, char visdata[2][2][576])
{
    float chanW[2][576];
    float chanS[2][512];
    for (int i = 0; i < 576; ++i)
    {
        chanW[0][i] = in.wave[i * 2 + 0];
        chanW[1][i] = in.wave[i * 2 + 1];
    }
    for (int b = 0; b < 512; ++b)
    {
        chanS[0][b] = in.spec[b * 2 + 0];
        chanS[1][b] = in.spec[b * 2 + 1];
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < 576; ++i)
        {
            visdata[0][ch][i] = static_cast<char>(specByte(chanS[ch], i));
            visdata[1][ch][i] = static_cast<char>(waveByte(chanW[ch], i));
        }
    }
}

// --- Beat onset: EXACTLY vis_avs main.cpp:290-329 (on the waveform BYTES) ----------------
struct BeatState
{
    int peak1 = 0, peak2 = 0, cnt = 0, peak1_peak = 0;

    int onset(const char visdata[2][2][576])
    {
        int lt[2] = {0, 0};
        for (int ch = 0; ch < 2; ++ch)
        {
            const unsigned char* f = reinterpret_cast<const unsigned char*>(&visdata[1][ch][0]);
            for (int x = 0; x < 576; ++x)
            {
                int r = *f++ ^ 128;
                r -= 128;
                if (r < 0) r = -r;
                lt[ch] += r;
            }
        }
        lt[0] = std::max(lt[0], lt[1]);

        peak1 = (peak1 * 125 + peak2 * 3) / 128;
        ++cnt;
        int avs_beat = 0;
        if (lt[0] >= (peak1 * 34) / 32 && lt[0] > (576 * 16))
        {
            if (cnt > 0)
            {
                cnt = 0;
                avs_beat = 1;
            }
            peak1 = (lt[0] + peak1_peak) / 2;
            peak1_peak = lt[0];
        }
        else if (lt[0] > peak2)
        {
            peak2 = lt[0];
        }
        else
        {
            peak2 = (peak2 * 14) / 16;
        }
        return avs_beat;
    }
};

// --- Output ------------------------------------------------------------------------------
struct FrameStats
{
    double meanR = 0.0, meanG = 0.0, meanB = 0.0;
    double minLuma = 1.0, maxLuma = 0.0;
};

FrameStats computeStats(const int* fb, int w, int h)
{
    FrameStats st;
    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
    const size_t pixels = static_cast<size_t>(w) * h;
    for (size_t p = 0; p < pixels; ++p)
    {
        const unsigned int px = static_cast<unsigned int>(fb[p]);
        const double r = ((px >> 16) & 0xFF) / 255.0;
        const double g = ((px >> 8) & 0xFF) / 255.0;
        const double b = (px & 0xFF) / 255.0;
        sumR += r;
        sumG += g;
        sumB += b;
        const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        st.minLuma = std::min(st.minLuma, luma);
        st.maxLuma = std::max(st.maxLuma, luma);
    }
    st.meanR = sumR / pixels;
    st.meanG = sumG / pixels;
    st.meanB = sumB / pixels;
    return st;
}

/// 32 bpp BMP, top-down (negative biHeight); the ints in memory are directly BGRX
bool writeBmp(const char* path, const int* fb, int w, int h)
{
    BITMAPFILEHEADER bfh = {};
    BITMAPINFOHEADER bih = {};
    const DWORD imageSize = static_cast<DWORD>(w) * h * 4;
    bfh.bfType = 0x4D42;  // 'BM'
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bfh.bfSize = bfh.bfOffBits + imageSize;
    bih.biSize = sizeof(bih);
    bih.biWidth = w;
    bih.biHeight = -h;  // top-down like the AVS framebuffer
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = imageSize;

    FILE* f = fopen(path, "wb");
    if (!f) return false;
    fwrite(&bfh, sizeof(bfh), 1, f);
    fwrite(&bih, sizeof(bih), 1, f);
    // Zero the alpha byte (FBO alpha is not image content — rule to remember, S45)
    std::vector<int> row(static_cast<size_t>(w));
    for (int y = 0; y < h; ++y)
    {
        memcpy(row.data(), fb + static_cast<size_t>(y) * w, static_cast<size_t>(w) * 4);
        for (int x = 0; x < w; ++x) row[static_cast<size_t>(x)] &= 0x00FFFFFF;
        fwrite(row.data(), 4, static_cast<size_t>(w), f);
    }
    fclose(f);
    return true;
}

std::string baseNameWithSuffix(const std::string& path)
{
    size_t slash = path.find_last_of("\\/");
    std::string name = (slash == std::string::npos) ? path : path.substr(slash + 1);
    // Dot -> underscore, like AvsStandalone (the extension stays part of the name)
    for (char& c : name)
        if (c == '.') c = '_';
    return name;
}

} // namespace

int main(int argc, char** argv)
{
    // Unbuffered: on a crash/redirect all printf lines are lost otherwise
    setvbuf(stdout, NULL, _IONBF, 0);

    // --- Arguments -----------------------------------------------------------------------
    std::string target;
    std::string outDir = ".";
    int frames = 120;
    int width = 800, height = 600;
    int saveEvery = 0;    // 0 = last frame only
    int beatPeriod = 0;   // 0 = original detector
    int tickHz = 0;       // --tick-hz N: gettime() as a frame clock (0 = wall clock)
    bool silence = false; // --silence: silence instead of the calibration signal
    std::string apeDir;   // --ape-dir: real APE collection (empty = no APEs)
    // --audio-muster (S74): klassisch = sine + beat pulse as before, musik =
    // envelopes derived from a recording plus a beat track. Both come
    // from SynthAudio.hpp, which LumiViz includes in the same way — therefore the
    // comparisons stay valid in BOTH patterns.
    lumi::synth::Pattern pattern = lumi::synth::Pattern::Classic;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&](int& v) { if (i + 1 < argc) v = atoi(argv[++i]); };
        if (a == "--frames") next(frames);
        else if (a == "--save-every") next(saveEvery);
        else if (a == "--beat-period") next(beatPeriod);
        else if (a == "--tick-hz") next(tickHz);
        else if (a == "--silence") silence = true;
        else if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--ape-dir" && i + 1 < argc) apeDir = argv[++i];
        else if (a == "--audio-muster" && i + 1 < argc)
        {
            if (!lumi::synth::patternFromText(argv[++i], pattern))
            {
                fprintf(stderr, "FEHLER: --audio-muster erwartet klassisch|musik\n");
                return 2;
            }
        }
        else if (a == "--size" && i + 1 < argc)
        {
            if (sscanf(argv[++i], "%dx%d", &width, &height) != 2 || width < 64 || height < 64)
            {
                fprintf(stderr, "FEHLER: --size erwartet WxH (min 64x64)\n");
                return 2;
            }
        }
        else if (target.empty()) target = a;
        else
        {
            fprintf(stderr, "FEHLER: unbekanntes Argument '%s'\n", a.c_str());
            return 2;
        }
    }
    if (target.empty())
    {
        fprintf(stderr,
                "Aufruf: AvsRef <preset.avs|ordner> [--frames N] [--out DIR]\n"
                "        [--size WxH] [--save-every M] [--beat-period N]\n"
                "        [--tick-hz N: gettime() als Frame-Uhr statt Wanduhr]\n");
        return 2;
    }

    // --- Preset list -----------------------------------------------------------------------
    std::vector<std::string> presets;
    const DWORD attr = GetFileAttributesA(target.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES)
    {
        fprintf(stderr, "FEHLER: '%s' nicht gefunden\n", target.c_str());
        return 2;
    }
    if (attr & FILE_ATTRIBUTE_DIRECTORY)
    {
        WIN32_FIND_DATAA fd;
        const std::string mask = target + "\\*.avs";
        HANDLE h = FindFirstFileA(mask.c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                presets.push_back(target + "\\" + fd.cFileName);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        std::sort(presets.begin(), presets.end());
    }
    else
    {
        presets.push_back(target);
    }
    if (presets.empty())
    {
        fprintf(stderr, "FEHLER: keine .avs-Presets unter '%s'\n", target.c_str());
        return 2;
    }
    printf("[AvsRef] %d Preset(s), %dx%d, %d Frames\n",
           static_cast<int>(presets.size()), width, height, frames);

    // Fixed monitor (S81): MilkdropRef and the two standalones put their
    // window on a fixed monitor according to LUMIVIZ_REF_BILDSCHIRM. AvsRef
    // renders WITHOUT A WINDOW into a memory framebuffer — there is nothing to
    // place. The variable is only read so that a harness run with the
    // variable set says in the log why nothing moves here. The name
    // is a literal: RefScreen.hpp needs C++17 (inline variable),
    // this legacy project builds with the MSVC default.
    {
        const char* refScreen = getenv("LUMIVIZ_REF_BILDSCHIRM");
        if (refScreen != NULL && *refScreen != '\0')
            printf("[AvsRef] LUMIVIZ_REF_BILDSCHIRM=%s ohne Wirkung: AvsRef "
                   "rendert fensterlos\n", refScreen);
    }

    CreateDirectoryA(outDir.c_str(), NULL);

    // --- Core init (counterpart of Render_Init, without Winamp) ----------------------------
    // g_path: APE directory for the registry scan. The default is a (usually
    // nonexistent) subdirectory, so that no foreign DLLs are loaded;
    // --ape-dir deliberately points to a real collection, so that presets WITH APEs
    // become comparable (otherwise you measure our APE replicas against nothing).
    if (!apeDir.empty())
    {
        strncpy(g_path, apeDir.c_str(), 1023);
        g_path[1023] = 0;
        printf("[AvsRef] APE-Verzeichnis: %s\n", g_path);
    }
    else
    {
        GetModuleFileNameA(NULL, g_path, 1024);  // g_path[1024], r_defs.h unbounded
        char* p = g_path + strlen(g_path);
        while (p > g_path && *p != '\\') --p;
        *p = 0;
        strcat(g_path, "\\ape");
    }

    timingInit();
    {
        for (int j = 0; j < 256; ++j)
            for (int i = 0; i < 256; ++i)
                g_blendtable[i][j] = static_cast<unsigned char>((i / 255.0) * (float)j);
    }
    AVS_EEL_IF_init();
    initBpm();
    g_render_library = new C_RLibrary();
    g_render_effects = new C_RenderListClass(1);

    // EEL self-test (AVSREF_DEBUG only): compile + JIT execute of a trivial
    // expression — checks the complete ns-eel path isolated from the renderer
    if (getenv("AVSREF_DEBUG"))
    {
        NSEEL_VMCTX vm = NSEEL_VM_alloc();
        double* nvar = NSEEL_VM_regvar(vm, "n");
        const int handle = AVS_EEL_IF_Compile((int)vm, "n=200");
        if (handle == 0)
        {
            fprintf(stderr, "[dbg] EEL-Compile FEHLER: %s\n", last_error_string);
        }
        else
        {
            char zeroVis[2][2][576] = {};
            AVS_EEL_IF_Execute((void*)handle, zeroVis);
            fprintf(stderr, "[dbg] EEL-Selbsttest: n=%f (erwartet 200)\n", *nvar);
            NSEEL_code_free((NSEEL_CODEHANDLE)handle);
        }
        AVS_EEL_IF_VM_free(vm);

    }

    // FUNCTION SELF-TEST (S74) — its own switch AVSREF_EELTEST, NOT
    // AVSREF_DEBUG: the test crashes the process at `atan`
    // (STATUS_BREAKPOINT), and AVSREF_DEBUG must stay usable for
    // everything else.
    if (getenv("AVSREF_EELTEST"))
    {
        // First the fragment sizes of the JIT table — they show
        // linker damage before the execution test dies of it.
        nseel_dumpFragmentSizes();

        // Each function of the ns-eel table individually
        // through compile + JIT execute and checked against the C library.
        //
        // Occasion: presets whose script contains `atan` or `log` render
        // NOTHING in this tool — regardless of which slot the
        // function is in and whether its result is used at all. The
        // question that decides it: is it THIS build (JIT fragments
        // under modern MSVC — the original was built with VC6) or
        // ns-eel itself? If a function already fails here, it is the
        // build, and the tool is blind at this point. If it computes
        // correctly here and still fails in the preset, the cause lies further up.
        struct FnProbe { const char* expression; double expected; double tolerance; };
        static const FnProbe proben[] = {
            {"r=sin(0.5)",    0.479425538604203, 1e-9},
            {"r=cos(0.5)",    0.877582561890373, 1e-9},
            {"r=tan(0.5)",    0.546302489843790, 1e-9},
            {"r=asin(0.5)",   0.523598775598299, 1e-9},
            {"r=acos(0.5)",   1.047197551196598, 1e-9},
            {"r=atan(0.5)",   0.463647609000806, 1e-9},
            {"r=atan2(1,2)",  0.463647609000806, 1e-9},
            {"r=sqr(3)",      9.0,               1e-9},
            {"r=sqrt(9)",     3.0,               1e-9},
            {"r=pow(2,10)",   1024.0,            1e-9},
            {"r=exp(1)",      2.718281828459045, 1e-9},
            {"r=log(10)",     2.302585092994046, 1e-9},
            {"r=log10(100)",  2.0,               1e-9},
            {"r=abs(-3)",     3.0,               1e-9},
            {"r=min(3,5)",    3.0,               1e-9},
            {"r=max(3,5)",    5.0,               1e-9},
            {"r=sign(-2)",   -1.0,               1e-9},
            {"r=floor(2.7)",  2.0,               1e-9},
            // invsqrt is the fast approximation (bit trick + ONE
            // Newton iteration, `nseel_asm_invsqrt`) — 0.49915 instead of 0.5 is
            // the expected behaviour of the original, not an error. Whoever
            // tightens this is chasing an intention.
            {"r=invsqrt(4)",  0.5,               2e-3},
            // Flow control — the same fragment trap as atan/log (S74):
            // these three only came to light in the full pass over all 40
            // functions, because `atan`/`log` had held the attention
            // before.
            {"r=assign(q,7)",             7.0,   1e-9},
            // Simple form WITHOUT an assignment in the argument …
            {"r=exec2(1,2)",              2.0,   1e-9},
            {"r=exec3(1,2,3)",            3.0,   1e-9},
            {"q=0;loop(8,q=q+2);r=q",    16.0,   1e-9},
            // … and the same function WITH an assignment in the argument. If only
            // this one deviates, the problem is not the function but what ns-eel
            // allows as an argument (S74).
            {"r=exec2(q=3,q+1)",          4.0,   1e-9},
            {"r=exec3(q=3,q=q*2,q+1)",    7.0,   1e-9},
            {"q=0;r=exec2(loop(8,q=q+2),q)", 16.0, 1e-9},
            // Narrow down the limit of the grammar
            {"q=5;r=exec2(q,q+1)",        6.0,   1e-9},   // assignment BEFORE it
            {"q=0;loop(4,q);r=9",         9.0,   1e-9},   // loop WITHOUT assignment
            {"q=0;r=(q=3)+1",             4.0,   1e-9},   // assignment in parentheses
            {"q=0;r=if(1,q=3,0)+1",       4.0,   1e-9},   // assignment as an if argument
            // variables instead of constants as argument
            {"t=2;r=exec2(t,t*0.5)",      1.0,   1e-9},
            {"t=2;r=exec3(t,t*2,t*0.25)", 0.5,   1e-9},
            {"t=3;r=exec2(loop(4,t),t)",  3.0,   1e-9},
            {"t=3;r=exec2(t,t)",          3.0,   1e-9},   // no calculation in the argument
        };
        int errorText = 0;
        for (const FnProbe& probe : proben)
        {
            // Print and flush BEFORE the compile: if the JIT runs into
            // 0xCC fill bytes (STATUS_BREAKPOINT), the process dies without any
            // further message — then the last line printed is the culprit.
            fprintf(stderr, "[eel] pruefe %s ...\n", probe.expression);
            fflush(stderr);
            NSEEL_VMCTX fvm = NSEEL_VM_alloc();
            double* rvar = NSEEL_VM_regvar(fvm, "r");
            *rvar = -12345.0;
            const int fh = AVS_EEL_IF_Compile((int)fvm, (char*)probe.expression);
            if (fh == 0)
            {
                fprintf(stderr, "[eel] %-14s COMPILE-FEHLER: %s\n", probe.expression,
                        last_error_string);
                ++errorText;
            }
            else
            {
                char zv[2][2][576] = {};
                AVS_EEL_IF_Execute((void*)fh, zv);
                const double deviation = fabs(*rvar - probe.expected);
                if (deviation > probe.tolerance)
                {
                    fprintf(stderr, "[eel] %-14s FALSCH: %.15g statt %.15g\n",
                            probe.expression, *rvar, probe.expected);
                    ++errorText;
                }
                NSEEL_code_free((NSEEL_CODEHANDLE)fh);
            }
            AVS_EEL_IF_VM_free(fvm);
        }
        fprintf(stderr, "[eel] Funktions-Selbsttest: %d von %d fehlerhaft\n", errorText,
                (int)(sizeof(proben) / sizeof(proben[0])));
    }

    // --- Render loop ----------------------------------------------------------------------
    // Small safety margin after w*h (legacy code; only w*h is read)
    std::vector<int> fb1(static_cast<size_t>(width) * (height + 4), 0);
    std::vector<int> fb2(static_cast<size_t>(width) * (height + 4), 0);
    int rc = 0;

    for (const std::string& preset : presets)
    {
        printf("\n[AvsRef] === %s ===\n", preset.c_str());
        g_render_effects->__LoadPreset(const_cast<char*>(preset.c_str()), 1);
        // Set the random stream to a fixed value AFTER loading (S52).
        // Reason: `r_chanshift.cpp:340` calls `srand((unsigned int)time(0))` in
        // its load_config — so every preset with a Channel Shift reseeds the
        // global CRT stream with the current SECOND, and the
        // reference would deliver a different image from run to run.
        // Measured (four runs, each renderer compared with itself):
        // AvsStandalone MAE 0.0000, AvsRef 0.055-0.064 — the spread came
        // entirely from here. A comparison against a non-reproducible
        // reference has a noise limit below which nobody can measure.
        // The value itself is arbitrary, it only has to be constant; it is
        // set AFTER loading so that it overrides every load_config.
        srand(kRandSeed);
        if (getenv("AVSREF_DEBUG")) fprintf(stderr, "[dbg] __LoadPreset zurueck\n");
        if (g_render_effects->getNumRenders() == 0)
        {
            fprintf(stderr, "[AvsRef] LADEN FEHLGESCHLAGEN (leere Renderliste)\n");
            rc = 1;
            continue;
        }

        // Fresh state per preset (framebuffer + beat); EEL reg/megabuf
        // persist process-wide as in the original
        std::fill(fb1.begin(), fb1.end(), 0);
        std::fill(fb2.begin(), fb2.end(), 0);
        BeatState beatState;
        int s = 0;
        char visdata[2][2][576];

        for (int frame = 0; frame < frames; ++frame)
        {
            // Virtual frame clock for EEL gettime() (patched/avs_eelif.cpp):
            // without it, a self-measuring preset (gettime FPS
            // counting window) measures the batch render speed instead of a
            // frame rate — not comparable with any other renderer (S59).
            if (tickHz > 0)
            {
                extern int g_avsref_tick_ms;
                g_avsref_tick_ms = (int)((long long)frame * 1000 / tickHz);
            }
            lumi::synth::Options synthOpt;
            synthOpt.pattern = pattern;
            synthOpt.flavor = lumi::synth::Flavor::Avs;
            synthOpt.silence = silence;
            SyntheticFrame synth;
            lumi::synth::create(frame, synthOpt, synth);
            buildVisData(synth, visdata);

            // Precedence: an explicit --beat-period overrides everything. Only this
            // way can the beat be kept CONSTANT between the patterns — and
            // exactly that is needed for the question whether a finding is due to the
            // render path or merely to the test signal (S74).
            int isBeat;
            if (beatPeriod > 0)
                isBeat = (frame % beatPeriod) == 0 ? 1 : 0;
            else if (pattern == lumi::synth::Pattern::Music)
                // Beat TRACK of the template — the same flags that LumiViz gets via
                // setBeatTrackOverride (S74)
                isBeat = lumi::synth::isBeat(frame, synthOpt) ? 1 : 0;
            else
                isBeat = refineBeat(beatState.onset(visdata));

            int* fb = s ? fb2.data() : fb1.data();
            int* fbout = s ? fb1.data() : fb2.data();
            if (getenv("AVSREF_DEBUG")) fprintf(stderr, "[dbg] render frame %d...\n", frame);
            const int t = g_render_effects->render(visdata, isBeat, fb, fbout, width, height);
            if (t & 1) s ^= 1;

            const bool last = frame == frames - 1;
            if (last || (saveEvery > 0 && frame % saveEvery == 0))
            {
                const int* result = s ? fb2.data() : fb1.data();
                char file[MAX_PATH * 2];
                _snprintf(file, sizeof(file), "%s\\%s_f%04d_ref.bmp", outDir.c_str(),
                          baseNameWithSuffix(preset).c_str(), frame + 1);
                const FrameStats st = computeStats(result, width, height);
                if (!writeBmp(file, result, width, height))
                {
                    fprintf(stderr, "[AvsRef] BMP-Schreibfehler: %s\n", file);
                    rc = 1;
                }
                printf("[AvsRef] Frame %d: %s — mean RGB=(%.3f, %.3f, %.3f), "
                       "Luma min=%.3f max=%.3f\n",
                       frame + 1, file, st.meanR, st.meanG, st.meanB, st.minLuma, st.maxLuma);
            }
        }
    }

    delete g_render_effects;
    g_render_effects = NULL;
    delete g_render_library;
    g_render_library = NULL;
    AVS_EEL_IF_quit();
    printf("\n[AvsRef] fertig, rc=%d\n", rc);
    return rc;
}
