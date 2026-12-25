/**
 ****************************************************************************************
 * @file   test_MilkdropAudio.cpp
 * @brief  MilkdropAudio against the original core: wave alignment (AlignWaves) and
 *         the band energies for bass/mid/treb (DoCustomSoundAnalysis) over a
 *         sequence of frames
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * Expected values: MilkdropAudioExpected.inc (MilkdropRef, MILKDROPREF_AUDIO_SEQ). The
 * alignment depends on the previous frame — that is why the whole sequence is replayed.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/milkdrop/MilkdropAudio.hpp"

#include <algorithm>
#include <cmath>

#include "MilkdropAudioExpected.inc"

using lumi::milkdrop::MilkdropAudio;

namespace
{
/// The reference passed on lround(x*127); x = pcm/127 leads back exactly there.
MilkdropAudio replayed()
{
    MilkdropAudio audio;
    float l[576];
    float r[576];
    for (int f = 0; f < kSeqFrames; ++f)
    {
        for (int i = 0; i < 576; ++i)
        {
            l[i] = static_cast<float>(kSeqPcm[f][0][i]) / 127.0f;
            r[i] = static_cast<float>(kSeqPcm[f][1][i]) / 127.0f;
        }
        audio.frame(l, r);
    }
    return audio;
}
}  // namespace

TEST_CASE("MilkdropAudio: aligned waveform like the original core (AlignWaves)")
{
    const MilkdropAudio audio = replayed();
    for (int ch = 0; ch < 2; ++ch)
    {
        int deviating = 0;
        for (int i = 0; i < 576; ++i)
            if (audio.waveform(ch)[static_cast<std::size_t>(i)] != kExpectedAligned[ch][i])
                ++deviating;
        INFO("channel " << ch);
        CHECK(deviating == 0);
    }
}

TEST_CASE("MilkdropAudio: band energies imm (source of bass/mid/treb) like the original core")
{
    const MilkdropAudio audio = replayed();
    for (int i = 0; i < 3; ++i)
    {
        INFO("Band " << i << ": " << audio.imm()[static_cast<std::size_t>(i)] << " against "
                     << kExpectedImm[i]);
        CHECK(audio.imm()[static_cast<std::size_t>(i)] ==
              doctest::Approx(kExpectedImm[i]).epsilon(1e-5));
    }
}
