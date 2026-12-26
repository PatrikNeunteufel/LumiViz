/**
 ****************************************************************************************
 * @file   CorpusFolder.hpp
 * @brief  Guard for test cases that read a corpus from a local, unversioned folder
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * The preset packs and reference clones are not in the repo. Until S310 a case whose folder was missing printed a
 * message and stayed green with zero checks; after the clones had been renamed, the corpus runs were empty unnoticed.
 * Now a missing or empty folder fails the case. Machines that cannot have the folders (GitHub) set
 * `LUMIVIZ_CORPUS_OPTIONAL=1`; the case then only reports the gap.
 ****************************************************************************************
 */

#pragma once

#include <doctest.h>

#include <QtGlobal>

#include <filesystem>
#include <string>
#include <system_error>

namespace testcorpus
{

/// Is there at least one file with this extension in the folder or below it?
inline bool hasFiles(const std::filesystem::path& folder, const std::string& extension)
{
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        if (it->path().extension() == extension) return true;
    }
    return false;
}

/// True if the corpus can be read. Otherwise the case fails, or only reports with `LUMIVIZ_CORPUS_OPTIONAL=1`.
inline bool available(const std::string& name, const std::filesystem::path& folder, const std::string& extension)
{
    if (hasFiles(folder, extension)) return true;
    const std::string text = "corpus " + name + ": no " + extension + " files in " + folder.string();
    if (qEnvironmentVariableIntValue("LUMIVIZ_CORPUS_OPTIONAL") == 1)
        MESSAGE(text);
    else
        FAIL_CHECK(text);
    return false;
}

}  // namespace testcorpus
