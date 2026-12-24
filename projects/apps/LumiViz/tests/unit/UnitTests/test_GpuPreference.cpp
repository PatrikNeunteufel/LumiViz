/**
 ****************************************************************************************
 * @file   test_GpuPreference.cpp
 * @brief  Tests for the GpuPreference token logic (Session 62) — pure, without the
 *         registry: parseToken/upsertToken on the Windows data format
 *         "GpuPreference=N;" incl. foreign tokens in the same value
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "core/GpuPreference.hpp"

using Mode = GpuPreference::Mode;

TEST_CASE("GpuPreference: parseToken reads the three Windows levels")
{
    CHECK(GpuPreference::parseToken("GpuPreference=0;") == Mode::Automatic);
    CHECK(GpuPreference::parseToken("GpuPreference=1;") == Mode::PowerSaving);
    CHECK(GpuPreference::parseToken("GpuPreference=2;") == Mode::HighPerformance);
}

TEST_CASE("GpuPreference: parseToken without or with an unknown token -> nullopt")
{
    CHECK_FALSE(GpuPreference::parseToken("").has_value());
    CHECK_FALSE(GpuPreference::parseToken("SwapEffectUpgradeEnable=1;").has_value());
    // unknown level: do not guess (Windows could introduce new values)
    CHECK_FALSE(GpuPreference::parseToken("GpuPreference=7;").has_value());
    CHECK_FALSE(GpuPreference::parseToken("GpuPreference=;").has_value());
    // a similar but foreign token must not match
    CHECK_FALSE(GpuPreference::parseToken("XGpuPreference=2;").has_value());
}

TEST_CASE("GpuPreference: parseToken finds the token between foreign tokens")
{
    CHECK(GpuPreference::parseToken(
              "SwapEffectUpgradeEnable=1;GpuPreference=2;DirectXUserGlobalSettings=1;")
          == Mode::HighPerformance);
    // also without a closing semicolon (defensive reading)
    CHECK(GpuPreference::parseToken("GpuPreference=1") == Mode::PowerSaving);
}

TEST_CASE("GpuPreference: upsertToken on an empty value creates exactly the token")
{
    CHECK(GpuPreference::upsertToken("", Mode::HighPerformance)
          == "GpuPreference=2;");
    CHECK(GpuPreference::upsertToken("", Mode::Automatic)
          == "GpuPreference=0;");
}

TEST_CASE("GpuPreference: upsertToken replaces in place and keeps foreign tokens")
{
    CHECK(GpuPreference::upsertToken("GpuPreference=1;", Mode::HighPerformance)
          == "GpuPreference=2;");
    CHECK(GpuPreference::upsertToken(
              "SwapEffectUpgradeEnable=1;GpuPreference=0;", Mode::PowerSaving)
          == "SwapEffectUpgradeEnable=1;GpuPreference=1;");
    // token missing: append, existing content untouched
    CHECK(GpuPreference::upsertToken("SwapEffectUpgradeEnable=1;",
                                     Mode::HighPerformance)
          == "SwapEffectUpgradeEnable=1;GpuPreference=2;");
}

TEST_CASE("GpuPreference: upsert/parse round trip over all levels")
{
    for (const Mode mode :
         {Mode::Automatic, Mode::PowerSaving, Mode::HighPerformance})
    {
        const std::string value = GpuPreference::upsertToken(
            "SwapEffectUpgradeEnable=1;", mode);
        CHECK(GpuPreference::parseToken(value) == mode);
    }
}
