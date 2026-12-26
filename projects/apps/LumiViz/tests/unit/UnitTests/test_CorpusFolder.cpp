/**
 ****************************************************************************************
 * @file   test_CorpusFolder.cpp
 * @brief  The guard of the corpus cases: a missing or empty folder must not stay green
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "CorpusFolder.hpp"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <filesystem>

namespace
{

constexpr const char* kVariable = "LUMIVIZ_CORPUS_OPTIONAL";

/// Sets the variable for one case and puts the old value back.
class Optional
{
public:
    explicit Optional(bool on) : m_was(qgetenv(kVariable)), m_set(qEnvironmentVariableIsSet(kVariable))
    {
        if (on) qputenv(kVariable, "1");
        else qunsetenv(kVariable);
    }
    ~Optional()
    {
        if (m_set) qputenv(kVariable, m_was);
        else qunsetenv(kVariable);
    }
    Optional(const Optional&) = delete;
    Optional& operator=(const Optional&) = delete;

private:
    QByteArray m_was;
    bool m_set;
};

}  // namespace

TEST_CASE("CorpusFolder: only a folder with matching files counts, also below")
{
    QTemporaryDir temp;
    REQUIRE(temp.isValid());
    const std::filesystem::path folder = temp.path().toStdU16String();
    CHECK_FALSE(testcorpus::hasFiles(folder / "missing", ".milk"));
    CHECK_FALSE(testcorpus::hasFiles(folder, ".milk"));
    REQUIRE(QDir(temp.path()).mkpath(QStringLiteral("a/b")));
    QFile file(temp.filePath(QStringLiteral("a/b/preset.milk")));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.close();
    CHECK(testcorpus::hasFiles(folder, ".milk"));
    CHECK_FALSE(testcorpus::hasFiles(folder, ".avs"));
    const Optional off(false);
    CHECK(testcorpus::available("temporary", folder, ".milk"));
}

TEST_CASE("CorpusFolder: a missing folder fails the case" * doctest::should_fail())
{
    const Optional off(false);
    (void)testcorpus::available("missing", "does/not/exist", ".milk");
}

TEST_CASE("CorpusFolder: with LUMIVIZ_CORPUS_OPTIONAL=1 a missing folder is only reported")
{
    const Optional on(true);
    CHECK_FALSE(testcorpus::available("missing", "does/not/exist", ".milk"));
}
