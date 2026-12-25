/**
 ****************************************************************************************
 * @file   avsref_stubs.cpp
 * @brief  Stubs for the vis_avs globals from main/wnd/draw/cfgwin/render, which
 *         AvsRef does not compile (Session 46). Values = original defaults.
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 ****************************************************************************************
 */

#include <windows.h>

// r_defs.h provides the extern declarations — needed so that the const MMX
// constants get EXTERNAL linkage here (C++ const is TU-internal otherwise)
#include "r_defs.h"

// --- render.cpp: blend table + MMX constants (values adopted identically) ---
unsigned char g_blendtable[256][256];
unsigned int const mmx_blend4_revn[2] = {0xff00ff, 0xff00ff};
int const mmx_blendadj_mask[2] = {0xff00ff, 0xff00ff};
int const mmx_blend4_zero = 0;

// --- main.cpp ---
char g_path[1024];
HINSTANCE g_hInstance = NULL;
CRITICAL_SECTION g_render_cs;

// --- r_list.cpp: SMP off (deterministic, single-threaded) ---
int g_config_smp_mt = 0;
int g_config_smp = 0;
int config_reuseonresize = 1;

// --- bpm.cpp: title buffer + fake init (wnd.cpp/main.cpp) ---
CRITICAL_SECTION g_title_cs;
char g_title[2048];
int g_fakeinit = 0;
namespace
{
struct CritSecInit
{
    CritSecInit()
    {
        InitializeCriticalSection(&g_title_cs);
        InitializeCriticalSection(&g_render_cs);
    }
} s_critSecInit;
} // namespace

// --- r_text.cpp / avs_eelif.cpp: no Winamp window present ---
HWND hwnd_WinampParent = NULL;

// --- avs_eelif.cpp: mouse coordinate conversion (draw.cpp) — no window ---
double DDraw_translatePoint(POINT p, int isY)
{
    return 0.0;
}

// --- cfgwin.cpp ---
int g_reset_vars_on_recompile = 0;

// --- undo.cpp: r_list.cpp references only C_UndoItem::set (undo.cpp itself
// would pull in transition + a second render list) — implementation taken
// verbatim from undo.cpp:83-93 ---
#include "undo.h"
void C_UndoItem::set(void* _data, int _length, bool _isdirty)
{
    length = _length;
    isdirty = _isdirty;
    if (data)
    {
        GlobalFree(data);
    }
    data = GlobalAlloc(GPTR, length);
    memcpy(data, _data, length);
}
