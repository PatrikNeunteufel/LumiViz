/**
 ****************************************************************************************
 * @file   EigeneUniforms.hpp
 * @brief  Uniforms, die ein GLSL-Modul selbst deklariert — als Skriptvariablen
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Block E der Formelfelder (Entscheid Patrik S79, 1a): Wer im Code eines
 * Shadertoy-, Pixel-Filter-, Mesh-Warp- oder GPU-Partikel-Knotens
 * `uniform float wobble;` schreibt, hat im Parameter-Skript die Variable
 * `wobble`. Derselbe Grundsatz wie bei ISF: der Name im Shader IST der Name im
 * Skript.
 *
 * Erkannt werden `float`, `int`, `bool` und `vec2`/`vec3`/`vec4` (Vektoren im
 * Skript als `<name>_x/_y/_z/_w`), auch mehrere Namen je Zeile
 * (`uniform float a, b;`). Sampler, Arrays und Matrizen bleiben aussen vor —
 * ein Skript liefert Zahlen. Kommentare werden vorher entfernt, damit eine
 * auskommentierte Zeile keinen Namen belegt.
 *
 * Header-only und GL-frei: pur testbar (test_EigeneUniforms.cpp).
 ****************************************************************************************
 */
#pragma once

#include <cctype>
#include <string>
#include <vector>

namespace lumi::multieffect {

struct OwnUniform
{
    enum class Type
    {
        Float,
        Int,
        Bool,
        Vec
    };
    std::string name;
    Type type = Type::Float;
    int components = 1;  ///< 1, bei Vec 2..4
};

namespace detail {

/// `//`- und `/* */`-Kommentare durch Leerzeichen ersetzen (Zeilen bleiben).
inline std::string withoutComments(const std::string& s)
{
    std::string out = s;
    for (std::size_t i = 0; i + 1 < out.size(); ++i)
    {
        if (out[i] == '/' && out[i + 1] == '/')
        {
            while (i < out.size() && out[i] != '\n') out[i++] = ' ';
        }
        else if (out[i] == '/' && out[i + 1] == '*')
        {
            while (i + 1 < out.size() && !(out[i] == '*' && out[i + 1] == '/'))
            {
                if (out[i] != '\n') out[i] = ' ';
                ++i;
            }
            if (i + 1 < out.size()) out[i] = out[i + 1] = ' ';
        }
    }
    return out;
}

inline bool isNameCharacter(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

}  // namespace detail

/// Alle vom Code selbst deklarierten Zahl-Uniforms, in Reihenfolge, ohne Doppelte.
[[nodiscard]] inline std::vector<OwnUniform> ownUniforms(const std::string& code)
{
    std::vector<OwnUniform> out;
    const std::string s = detail::withoutComments(code);
    std::size_t pos = 0;
    while ((pos = s.find("uniform", pos)) != std::string::npos)
    {
        const bool wordStart = pos == 0 || !detail::isNameCharacter(s[pos - 1]);
        std::size_t i = pos + 7;
        pos = i;
        if (!wordStart || i >= s.size() || detail::isNameCharacter(s[i])) continue;
        const std::size_t end = s.find(';', i);
        if (end == std::string::npos) break;
        const std::string decl = s.substr(i, end - i);
        pos = end + 1;

        // Woerter zerlegen: Praezision (lowp/mediump/highp) ueberspringen,
        // dann Typ, dann die Namensliste.
        std::vector<std::string> words;
        std::string word;
        for (char c : decl + ' ')
        {
            if (detail::isNameCharacter(c) || c == '[' || c == ']')
            {
                word += c;
            }
            else
            {
                if (!word.empty()) words.push_back(word);
                word.clear();
            }
        }
        std::size_t w = 0;
        while (w < words.size() &&
               (words[w] == "lowp" || words[w] == "mediump" || words[w] == "highp"))
            ++w;
        if (w >= words.size()) continue;
        const std::string& type = words[w++];
        OwnUniform proto;
        if (type == "float") proto.type = OwnUniform::Type::Float;
        else if (type == "int") proto.type = OwnUniform::Type::Int;
        else if (type == "bool") proto.type = OwnUniform::Type::Bool;
        else if (type == "vec2" || type == "vec3" || type == "vec4")
        {
            proto.type = OwnUniform::Type::Vec;
            proto.components = type[3] - '0';
        }
        else continue;  // sampler2D, mat4, … — kein Skriptwert

        // Namensliste: alles hinter dem Typwort, an Kommas getrennt; ein
        // Initialisierer (`= 1.0`) gehoert nicht zum Namen.
        const std::string rest = decl.substr(decl.find(type) + type.size());
        std::size_t start = 0;
        while (start <= rest.size())
        {
            std::size_t comma = rest.find(',', start);
            if (comma == std::string::npos) comma = rest.size();
            std::string part = rest.substr(start, comma - start);
            part = part.substr(0, part.find('='));
            std::string n;
            for (char c : part)
                if (!std::isspace(static_cast<unsigned char>(c))) n += c;
            start = comma + 1;
            if (n.empty() || std::isdigit(static_cast<unsigned char>(n[0])) != 0) continue;
            if (n.find('[') != std::string::npos) continue;  // Arrays aussen vor
            bool valid = true;
            for (char c : n) valid = valid && detail::isNameCharacter(c);
            if (!valid) continue;
            bool doubled = false;
            for (const auto& e : out) doubled = doubled || e.name == n;
            if (doubled) continue;
            OwnUniform u = proto;
            u.name = n;
            out.push_back(u);
        }
    }
    return out;
}

}  // namespace lumi::multieffect
