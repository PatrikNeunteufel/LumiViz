/**
 * @file Tonstand.cpp
 * @brief Loop: der Stand eines Tons am rechnenden Thread (LS1 a)
 */

#include "loop/ToneState.hpp"

#include <algorithm>

namespace lumi::loop
{

namespace
{
thread_local Tonstand* t_stand = nullptr;
}  // namespace

TonstandAmThread::TonstandAmThread(Tonstand* stand) : m_vorher(t_stand)
{
    t_stand = stand;
}

TonstandAmThread::~TonstandAmThread()
{
    t_stand = m_vorher;
}

void meldeTonAnteil(double anteil)
{
    if (t_stand != nullptr) t_stand->anteil.store(std::clamp(anteil, 0.0, 1.0), std::memory_order_relaxed);
}

bool tonAbgebrochen()
{
    return t_stand != nullptr && t_stand->abbruch != nullptr && t_stand->abbruch->load(std::memory_order_relaxed);
}

}  // namespace lumi::loop
