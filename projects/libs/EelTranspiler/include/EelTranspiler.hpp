/**
 ****************************************************************************************
 * @file   EelTranspiler.hpp
 * @brief  Public API: EEL source -> Lua 5.4 source (one-shot import-time transpile)
 *
 * @author LumiPulse Team
 * @date   July 2026 (1.3.0: August 2026 — EEL division as eel.div, S67;
 *         lagging header versions 1.0→1.2 evened out, for the status see the docs)
 * @version 1.3.0
 *
 * @details
 * Header-only library (no Qt, no app dependencies). Translates EEL scripts
 * (AVS Superscope slots, MilkDrop per_frame/per_vertex) into Lua source for
 * the LuaScriptEngine sandbox (eel-Prelude). Contract and dialect semantics:
 * projects/apps/LumiViz/docs/visuals/Import_Analyse_AVS_MilkDrop.md §7 + §10.
 *
 * Error philosophy (Import-Analyse §4.3): a syntax error yields ok=false with
 * a positioned message — the caller treats the script slot as empty (AVS
 * behavior) and reports it; transpilation never throws.
 ****************************************************************************************
 */

#pragma once

#include "EelTranspilerCodeGen.hpp"
#include "EelTranspilerLexer.hpp"
#include "EelTranspilerParser.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::eel {

namespace detail {

/**
 * @brief Track down assignments that AVS rejects as a SUBEXPRESSION (S74)
 *
 * In AVS EEL an assignment is only allowed as a statement of its own —
 * never as a function argument, in parentheses or in the body of `loop`. Measured
 * on the running pair: `AvsRef` does NOT compile such a script AT ALL,
 * and the affected effect renders **nothing** there. We translate it and
 * draw — our result is not faulty, but it is a different one.
 *
 * For MilkDrop this does NOT hold: ns-eel2 knows `_set` as an operator, and
 * `while(exec2(q=q+1, below(q,5)))` yields the same on both sides there
 * (also measured, S74). The check therefore runs only in the AVS dialect.
 *
 * @param statement true if @p node is in a statement position
 */
inline void findInvalidAssignments(const Node& node, bool statement,
                                         std::vector<std::string>& warnings)
{
    if (node.kind == NodeKind::Assign && !statement)
    {
        warnings.push_back(
            "Zeile " + std::to_string(node.line) +
            ": Zuweisung innerhalb eines Ausdrucks (z. B. als Funktionsargument"
            " oder im Rumpf von loop). AVS laesst das NICHT zu — dort scheitert"
            " die Uebersetzung des ganzen Skripts, und der Effekt bleibt"
            " unsichtbar. LumiViz fuehrt ihn aus; das Bild weicht damit vom"
            " Original ab. Gleichstand erreicht man, indem man die Zuweisung"
            " als eigene Anweisung davorzieht — oder den Knoten abschaltet,"
            " denn genau das tut AVS.");
    }
    // Only the children of a statement list are in a statement
    // position again; everything else (arguments, operands, parentheses,
    // assignment value) is an expression position.
    const bool childStatement = node.kind == NodeKind::StmtList;
    for (const NodePtr& kid : node.kids)
    {
        if (kid != nullptr) findInvalidAssignments(*kid, childStatement, warnings);
    }
}

} // namespace detail

/**
 * @brief Result of a transpilation run
 */
struct TranspileResult
{
    bool ok = false;
    std::string lua;                     ///< generated Lua source (empty on failure)
    std::string error;                   ///< first fatal error with position ("" if ok)
    std::vector<std::string> warnings;   ///< non-fatal findings (aliasing, unknown fns)
};

/**
 * @brief Translate one EEL script into Lua source
 * @param source  EEL source (one slot: init/frame/beat/point or per_frame/...)
 * @param dialect Source dialect (Avs: loop cap 4096 + 8-char aliasing warning;
 *                Milkdrop: loop cap 2^20)
 *
 * Empty/whitespace-only input yields ok=true with empty Lua source.
 */
inline TranspileResult transpile(std::string_view source, Dialect dialect)
{
    TranspileResult result;

    detail::Lexer lexer(source);
    std::vector<detail::Token> tokens;
    if (!lexer.tokenize(tokens))
    {
        result.error = lexer.error();
        return result;
    }

    detail::Parser parser(std::move(tokens));
    const detail::NodePtr program = parser.parseProgram();
    if (program == nullptr)
    {
        result.error = parser.error();
        return result;
    }

    // AVS rejects assignments in subexpressions (S74) — report before the
    // codegen runs, so that the line comes before the codegen warnings.
    if (dialect == Dialect::Avs)
    {
        detail::findInvalidAssignments(*program, true, result.warnings);
    }

    detail::CodeGen codegen(dialect, result.warnings);
    result.lua = codegen.generate(*program);
    result.ok = true;
    return result;
}

} // namespace lumi::eel
