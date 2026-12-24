/**
 ****************************************************************************************
 * @file   ref_msgbox.h
 * @brief  MilkdropRef: MessageBox → stderr (S67) — the original error dialogs
 *         ("MILKDROP ERROR", e.g. "Unable to read the data file") blocked
 *         batch runs with a wrong preset base. Forced into ALL
 *         translation units via /FI; the boxes become stderr lines,
 *         return value IDOK, the behaviour afterwards remains that of the reference.
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 ****************************************************************************************
 */
#pragma once
#include <windows.h>
// C header, NOT <cstdio> (S74): this header is forced via /FI into ALL
// translation units — including the nine .c files of the
// ns-eel2 core. A C++ header fails there with
// "STL1003: Unexpected compiler, expected C++ compiler". Latent since S67:
// as long as only our own .cpp was recompiled it did not show; at the
// first full build after that, the project is stuck.
#include <stdio.h>
#include <wchar.h>

// Parameters NAMED (S74): unnamed parameters are C++ syntax, and this
// header is also forced into C translation units (C2055).
static inline int lumiRefMsgBoxW(HWND hwnd, const wchar_t* text,
                                 const wchar_t* title, UINT art)
{
    (void)hwnd;
    (void)art;
    fwprintf(stderr, L"[MilkdropRef] %ls: %ls\n", title ? title : L"",
             text ? text : L"");
    fflush(stderr);
    return IDOK;
}
static inline int lumiRefMsgBoxA(HWND hwnd, const char* text, const char* title,
                                 UINT art)
{
    (void)hwnd;
    (void)art;
    fprintf(stderr, "[MilkdropRef] %s: %s\n", title ? title : "",
            text ? text : "");
    fflush(stderr);
    return IDOK;
}

// OBJECT-like macros: the reference has #ifdef directives INSIDE
// MessageBox argument lists (utility.cpp:307) — in function-like macro
// arguments that would be illegal (C2121), as a plain name replacement it is not.
#undef MessageBox
#undef MessageBoxW
#undef MessageBoxA
#define MessageBoxW lumiRefMsgBoxW
#define MessageBoxA lumiRefMsgBoxA
#define MessageBox lumiRefMsgBoxA
