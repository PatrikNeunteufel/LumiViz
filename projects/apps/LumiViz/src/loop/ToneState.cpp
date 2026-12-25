/**
 * @file ToneState.cpp
 * @brief Loop: the state of a tone on the computing thread (LS1 a)
 */

#include "loop/ToneState.hpp"

#include <algorithm>

namespace lumi::loop
{

namespace
{
thread_local ToneState* t_state = nullptr;
}  // namespace

ToneStateOnThread::ToneStateOnThread(ToneState* status) : m_before(t_state)
{
    t_state = status;
}

ToneStateOnThread::~ToneStateOnThread()
{
    t_state = m_before;
}

void reportToneShare(double share)
{
    if (t_state != nullptr) t_state->share.store(std::clamp(share, 0.0, 1.0), std::memory_order_relaxed);
}

bool toneCancelled()
{
    return t_state != nullptr && t_state->cancel != nullptr && t_state->cancel->load(std::memory_order_relaxed);
}

}  // namespace lumi::loop
