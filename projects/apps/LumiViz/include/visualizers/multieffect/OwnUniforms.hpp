/**
 ****************************************************************************************
 * @file   OwnUniforms.hpp
 * @brief  Uniforms that a GLSL module declares itself — as script variables
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Block E of the formula fields (decision Patrik S79, 1a): anyone who writes
 * `uniform float wobble;` in the code of a Shadertoy, pixel filter, mesh warp or
 * GPU particle node has the variable `wobble` in the parameter script. The same
 * principle as with ISF: the name in the shader IS the name in the
 * script.
 *
 * Detected are `float`, `int`, `bool` and `vec2`/`vec3`/`vec4` (vectors in the
 * script as `<name>_x/_y/_z/_w`), also several names per line
 * (`uniform float a, b;`). Samplers, arrays and matrices are left out —
 * a script delivers numbers. Comments are removed first, so that a
 * commented-out line does not occupy a name.
 *
 * Header-only and GL-free: testable in isolation (test_OwnUniforms.cpp).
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
    int components = 1;  ///< 1, for Vec 2..4
};

namespace detail {

/// Replace `//` and `/* * /` comments by spaces (lines stay).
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

/// All number uniforms declared by the code itself, in order, without duplicates.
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

        // Split into words: skip the precision (lowp/mediump/highp),
        // then the type, then the list of names.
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
        else continue;  // sampler2D, mat4, … — not a script value

        // List of names: everything after the type word, separated by commas; an
        // initializer (`= 1.0`) does not belong to the name.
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
            if (n.find('[') != std::string::npos) continue;  // Arrays are left out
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
