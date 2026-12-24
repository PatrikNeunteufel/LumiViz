/**
 ****************************************************************************************
 * @file   test_Shortcuts.cpp
 * @brief  Gates for the hotkey layer (S51): registry contract,
 *         reservation rule and the browsing logic of the import browser
 *
 * Concept: docs/ui/Hotkey_Konzept.md. Checked is what can be checked without
 * a window — the table (SSOT of the assignment), the reservation of the
 * transport keys and the selection of the next preset row. The
 * event filter itself needs a running qApp with focus and remains a
 * visual test.
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/panels/ImportBrowserPanel.hpp"
#include "services/ShortcutRegistry.hpp"

#include <QKeySequence>
#include <QList>
#include <QString>

#include <set>
#include <string>

using namespace lumi::services;

TEST_SUITE("Shortcuts")
{
    TEST_CASE("Registry: identifiers and default bindings are unique")
    {
        std::set<std::string> ids;
        std::set<std::string> sequences;
        for (const ShortcutAction& a : shortcutActions())
        {
            CHECK(ids.insert(std::string(a.id)).second);  // no duplicate name
            CHECK_FALSE(a.id.empty());
            CHECK_FALSE(a.label.empty());
            if (!a.defaultSequence.empty())
            {
                // Two actions with the same default binding would be a conflict
                // that the user could never resolve.
                CHECK(sequences.insert(std::string(a.defaultSequence)).second);
            }
            // Identifiers are dotted (category.action) — that keeps them sortable.
            CHECK(a.id.find('.') != std::string_view::npos);
        }
    }

    TEST_CASE("Registry: every default binding can be read by Qt")
    {
        // The find from Session 52: "PageDown" LOOKS right but is not a
        // QKeySequence name (Qt knows "PgDown"). Such a text gives
        // Key_unknown — the default binding is dead, and two dead default bindings
        // are even equal. Comparing the string with itself can never
        // see that; only the way through Qt and back can.
        for (const ShortcutAction& a : shortcutActions())
        {
            if (a.defaultSequence.empty()) continue;
            const QString text = QString::fromUtf8(
                a.defaultSequence.data(), static_cast<int>(a.defaultSequence.size()));
            const QKeySequence seq(text, QKeySequence::PortableText);
            CAPTURE(a.id.data());
            REQUIRE(seq.count() == 1);
            CHECK((seq[0].key() != Qt::Key_unknown));
            // Way back: only then is the table also the notation that the
            // editor later stores in QSettings and reads back.
            CHECK(seq.toString(QKeySequence::PortableText) == text);
        }
    }

    TEST_CASE("Registry: Transport is reserved and Presets avoid Space")
    {
        bool sawTransport = false;
        for (const ShortcutAction& a : shortcutActions())
        {
            if (a.category == ShortcutCategory::Transport)
            {
                sawTransport = true;
                CHECK(a.reserved);  // §2: permanently for the player
                CHECK(a.wired);     // Stage 2: wired to IAudioPlayer
            }
            if (a.category == ShortcutCategory::Preset)
            {
                // Space belongs to the transport — a preset key must not have
                // it, not even as a default binding (§2).
                CHECK(a.defaultSequence != "Space");
            }
        }
        CHECK(sawTransport);
        // The stage 1 actions must exist and be wired.
        const ShortcutAction* next = shortcutAction("preset.next");
        REQUIRE(next != nullptr);
        CHECK(next->wired);
        CHECK(next->defaultSequence == "PgDown");
        const ShortcutAction* prev = shortcutAction("preset.previous");
        REQUIRE(prev != nullptr);
        CHECK(prev->wired);
        CHECK(prev->defaultSequence == "PgUp");
        CHECK(shortcutAction("gibtsnicht") == nullptr);
    }

    TEST_CASE("Reservation rule: a foreign category is turned away")
    {
        // Space holds transport.playPause and is reserved.
        CHECK(shortcutSequenceReservedFor("Space", "preset.next"));
        // Within the transport, reassigning is allowed (that is where it belongs).
        CHECK_FALSE(shortcutSequenceReservedFor("Space", "transport.next"));
        // The holding action itself may keep its own key.
        CHECK_FALSE(shortcutSequenceReservedFor("Space", "transport.playPause"));
        // Non-reserved and empty sequences are free.
        CHECK_FALSE(shortcutSequenceReservedFor("PgDown", "view.fullscreen"));
        CHECK_FALSE(shortcutSequenceReservedFor("", "preset.next"));
    }

    TEST_CASE("Import browser: the next preset row skips folders")
    {
        using P = ImportBrowserPanel;
        // ".." , folder, folder, AVS, LVFX, MilkDrop
        const QList<int> types{P::Type_Up, P::Type_Dir, P::Type_Dir, P::Type_Avs,
                               P::Type_Lvfx, P::Type_Milk};

        // Without a selection it starts at the respective end, so that the first
        // key press loads something.
        CHECK(P::nextPresetRow(types, -1, 1) == 3);
        CHECK(P::nextPresetRow(types, -1, -1) == 5);

        CHECK(P::nextPresetRow(types, 3, 1) == 4);
        CHECK(P::nextPresetRow(types, 4, 1) == 5);
        CHECK(P::nextPresetRow(types, 5, -1) == 4);
        // Forward from a folder: the first preset after it.
        CHECK(P::nextPresetRow(types, 1, 1) == 3);
        // Wrap around at the end (decision Patrik S60, §9.3): before the first preset
        // comes the last, after the last the first — folders are left out.
        CHECK(P::nextPresetRow(types, 3, -1) == 5);
        CHECK(P::nextPresetRow(types, 5, 1) == 3);
        // delta 0 moves nothing; an empty list gives nothing.
        CHECK(P::nextPresetRow(types, 3, 0) == -1);
        CHECK(P::nextPresetRow({}, -1, 1) == -1);
        // A larger step size acts like one step in its direction — the
        // rows are not a uniform scale.
        CHECK(P::nextPresetRow(types, 3, 5) == 4);
    }

    TEST_CASE("Import browser: folder without presets")
    {
        using P = ImportBrowserPanel;
        const QList<int> foldersOnly{P::Type_Up, P::Type_Dir, P::Type_Dir};
        CHECK(P::nextPresetRow(foldersOnly, -1, 1) == -1);
        CHECK(P::nextPresetRow(foldersOnly, -1, -1) == -1);
        CHECK(P::nextPresetRow(foldersOnly, 1, 1) == -1);

        // A selection outside the range (the list has changed) must not
        // crash but starts at the end.
        const QList<int> withPreset{P::Type_Up, P::Type_Avs};
        CHECK(P::nextPresetRow(withPreset, 99, -1) == 1);
        CHECK(P::nextPresetRow(withPreset, 99, 1) == 1);

        // The only preset is already selected: no wrapping around to itself —
        // it is not loaded once more.
        CHECK(P::nextPresetRow(withPreset, 1, 1) == -1);
        CHECK(P::nextPresetRow(withPreset, 1, -1) == -1);
    }
}
