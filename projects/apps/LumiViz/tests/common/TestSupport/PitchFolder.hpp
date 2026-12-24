/**
 * @file PitchFolder.hpp
 * @brief Tests: the store of the pitch contours (`loop/Tonhoehenspeicher`) in a
 *        throwaway folder, for the duration of a case (stage 15i)
 *
 * A Wave editor measures the pitch of its file in the background and remembers it under the
 * **content** of the file — not under the decoder. Tests give small files with the same
 * content different sounds; without clearing, the next case would see the contour of the previous one. Create it
 * first in the case: then it dies after the editor (which waits for its measurement to finish when it is destroyed).
 */
#pragma once

#include "loop/PitchCache.hpp"

#include <QTemporaryDir>

#include <doctest.h>

struct PitchFolder
{
    QTemporaryDir folder;

    PitchFolder()
    {
        REQUIRE(folder.isValid());
        lumi::loop::setPitchFolderForTests(folder.path());
        lumi::loop::forgetPitchContours();
    }
    ~PitchFolder()
    {
        lumi::loop::forgetPitchContours();
        lumi::loop::setPitchFolderForTests({});
    }
    PitchFolder(const PitchFolder&) = delete;
    PitchFolder& operator=(const PitchFolder&) = delete;
};
