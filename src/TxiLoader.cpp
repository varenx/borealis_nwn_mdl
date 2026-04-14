/*
 * This file is part of Borealis MDL Library.
 * Copyright (C) 2020-2026 Varenx
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include "borealis/nwn/mdl/Txi.hpp"

#include <cctype>
#include <charconv>
#include <fstream>
#include <sstream>

namespace borealis::nwn::mdl
{

    namespace
    {
        auto iequals(std::string_view a, std::string_view b) -> bool
        {
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); ++i)
            {
                const char ca = static_cast<char>(
                    std::tolower(static_cast<unsigned char>(a[i])));
                const char cb = static_cast<char>(
                    std::tolower(static_cast<unsigned char>(b[i])));
                if (ca != cb)
                    return false;
            }
            return true;
        }

        auto trim(std::string_view s) -> std::string_view
        {
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
                s.remove_prefix(1);
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
                s.remove_suffix(1);
            return s;
        }

        std::vector<std::string_view> tokenize(std::string_view line)
        {
            std::vector<std::string_view> out;
            size_t i = 0;
            while (i < line.size())
            {
                while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i])))
                    ++i;
                if (i >= line.size())
                    break;
                const size_t start = i;
                while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i])))
                    ++i;
                out.emplace_back(line.substr(start, i - start));
            }
            return out;
        }

        auto parseFloat(std::string_view s) -> float
        {
            float v = 0.0f;
            std::from_chars(s.data(), s.data() + s.size(), v);
            return v;
        }

        auto parseInt(std::string_view s, int def = 0) -> int
        {
            int v = def;
            std::from_chars(s.data(), s.data() + s.size(), v);
            return v;
        }

        auto parseBool(std::string_view s) -> bool
        {
            return s == "1" || iequals(s, "true") || iequals(s, "yes");
        }

        /** @brief Pull the next line from `text` starting at `pos`, advancing `pos`. */
        auto readLine(std::string_view text, size_t& pos) -> std::string_view
        {
            if (pos >= text.size())
                return {};
            size_t end = text.find('\n', pos);
            if (end == std::string_view::npos)
                end = text.size();
            std::string_view line = text.substr(pos, end - pos);
            pos = end + 1;
            // Strip trailing \r if any.
            if (!line.empty() && line.back() == '\r')
                line.remove_suffix(1);
            return line;
        }
    } // namespace

    auto TxiLoader::loadFromFile(const std::filesystem::path& path) -> Result<TxiData>
    {
        std::ifstream file(path);
        if (!file)
        {
            return std::unexpected(Error("Failed to open TXI file: " + path.string()));
        }
        std::stringstream buf;
        buf << file.rdbuf();
        return parse(buf.str());
    }

    auto TxiLoader::loadFromMemory(std::span<const std::byte> data) -> Result<TxiData>
    {
        std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
        return parse(text);
    }

    auto TxiLoader::parse(std::string_view text) -> Result<TxiData>
    {
        TxiData txi;
        size_t pos = 0;

        while (pos < text.size())
        {
            std::string_view line = trim(readLine(text, pos));
            if (line.empty() || line[0] == '#' || line[0] == '/')
            {
                continue;
            }

            auto tokens = tokenize(line);
            if (tokens.empty())
                continue;

            std::string_view key = tokens[0];

            auto arg1 = [&](size_t n = 1) -> std::string_view
            {
                return tokens.size() > n ? tokens[n] : std::string_view{};
            };

            // --- Procedural / animated fields ---
            if (iequals(key, "proceduretype"))
            {
                if (tokens.size() >= 2)
                    txi.procedureType = std::string(arg1());
            }
            else if (iequals(key, "channelscale"))
            {
                if (tokens.size() >= 5)
                    txi.channelScale = TxiChannelVector{parseFloat(tokens[1]),
                                                        parseFloat(tokens[2]),
                                                        parseFloat(tokens[3]),
                                                        parseFloat(tokens[4])};
            }
            else if (iequals(key, "channeltranslate"))
            {
                if (tokens.size() >= 5)
                    txi.channelTranslate = TxiChannelVector{parseFloat(tokens[1]),
                                                            parseFloat(tokens[2]),
                                                            parseFloat(tokens[3]),
                                                            parseFloat(tokens[4])};
            }
            else if (iequals(key, "distort"))
            {
                if (tokens.size() >= 2)
                    txi.distort = parseBool(arg1());
            }
            else if (iequals(key, "distortionamplitude"))
            {
                if (tokens.size() >= 2)
                    txi.distortionAmplitude = parseFloat(arg1());
            }
            else if (iequals(key, "speed"))
            {
                if (tokens.size() >= 2)
                    txi.speed = parseFloat(arg1());
            }
            else if (iequals(key, "arturowidth"))
            {
                if (tokens.size() >= 2)
                    txi.arturoWidth = parseInt(arg1());
            }
            else if (iequals(key, "arturoheight"))
            {
                if (tokens.size() >= 2)
                    txi.arturoHeight = parseInt(arg1());
            }
            else if (iequals(key, "defaultwidth"))
            {
                if (tokens.size() >= 2)
                    txi.defaultWidth = parseInt(arg1());
            }
            else if (iequals(key, "defaultheight"))
            {
                if (tokens.size() >= 2)
                    txi.defaultHeight = parseInt(arg1());
            }
            else if (iequals(key, "downsamplemin"))
            {
                if (tokens.size() >= 2)
                    txi.downsampleMin = parseInt(arg1());
            }
            else if (iequals(key, "downsamplemax"))
            {
                if (tokens.size() >= 2)
                    txi.downsampleMax = parseInt(arg1());
            }
            else if (iequals(key, "alphamean"))
            {
                if (tokens.size() >= 2)
                    txi.alphaMean = parseFloat(arg1());
            }
            else if (iequals(key, "mipmap"))
            {
                if (tokens.size() >= 2)
                    txi.mipmap = parseInt(arg1());
            }
            else if (iequals(key, "filter"))
            {
                if (tokens.size() >= 2)
                    txi.filter = parseInt(arg1());
            }
            // --- Composite / overlay textures ---
            else if (iequals(key, "bumpmaptexture"))
            {
                if (tokens.size() >= 2)
                    txi.bumpMapTexture = std::string(arg1());
            }
            else if (iequals(key, "bumpyshinytexture"))
            {
                if (tokens.size() >= 2)
                    txi.bumpyShinyTexture = std::string(arg1());
            }
            else if (iequals(key, "envmaptexture"))
            {
                if (tokens.size() >= 2)
                    txi.envMapTexture = std::string(arg1());
            }
            else if (iequals(key, "bumpreplacementtexture"))
            {
                if (tokens.size() >= 2)
                    txi.bumpReplacementTexture = std::string(arg1());
            }
            // --- Font sheet scalars ---
            else if (iequals(key, "fontheight"))
            {
                if (tokens.size() >= 2)
                    txi.fontHeight = parseInt(arg1());
            }
            else if (iequals(key, "fontwidth"))
            {
                if (tokens.size() >= 2)
                    txi.fontWidth = parseInt(arg1());
            }
            else if (iequals(key, "baselineheight"))
            {
                if (tokens.size() >= 2)
                    txi.baselineHeight = parseInt(arg1());
            }
            else if (iequals(key, "texturewidth"))
            {
                if (tokens.size() >= 2)
                    txi.textureWidth = parseInt(arg1());
            }
            else if (iequals(key, "numy"))
            {
                if (tokens.size() >= 2)
                    txi.numY = parseInt(arg1());
            }
            else if (iequals(key, "numchars"))
            {
                if (tokens.size() >= 2)
                    txi.numChars = parseInt(arg1());
            }
            else if (iequals(key, "numcharspersheet"))
            {
                if (tokens.size() >= 2)
                    txi.numCharsPerSheet = parseInt(arg1());
            }
            else if (iequals(key, "spacingr"))
            {
                if (tokens.size() >= 2)
                    txi.spacingR = parseFloat(arg1());
            }
            else if (iequals(key, "spacingb"))
            {
                if (tokens.size() >= 2)
                    txi.spacingB = parseFloat(arg1());
            }
            else if (iequals(key, "caretindent"))
            {
                if (tokens.size() >= 2)
                    txi.caretIndent = parseFloat(arg1());
            }
            else if (iequals(key, "isdoublebyte"))
            {
                if (tokens.size() >= 2)
                    txi.isDoubleByte = parseBool(arg1());
            }
            else if (iequals(key, "codepage"))
            {
                if (tokens.size() >= 2)
                    txi.codepage = parseInt(arg1());
            }
            // --- Multi-line / bulk font data ---
            else if (iequals(key, "upperleftcoords"))
            {
                // Format: `upperleftcoords N` followed by N lines of `x y`.
                int count = tokens.size() >= 2 ? parseInt(tokens[1]) : 0;
                txi.upperLeftCoords.reserve(count);
                for (int i = 0; i < count; ++i)
                {
                    std::string_view ln = trim(readLine(text, pos));
                    auto t = tokenize(ln);
                    if (t.size() >= 2)
                    {
                        txi.upperLeftCoords.push_back(
                            {parseFloat(t[0]), parseFloat(t[1])});
                    }
                }
            }
            else if (iequals(key, "lowerrightcoords"))
            {
                int count = tokens.size() >= 2 ? parseInt(tokens[1]) : 0;
                txi.lowerRightCoords.reserve(count);
                for (int i = 0; i < count; ++i)
                {
                    std::string_view ln = trim(readLine(text, pos));
                    auto t = tokenize(ln);
                    if (t.size() >= 2)
                    {
                        txi.lowerRightCoords.push_back(
                            {parseFloat(t[0]), parseFloat(t[1])});
                    }
                }
            }
            else if (iequals(key, "rows") || iequals(key, "cols") ||
                     iequals(key, "dbmapping"))
            {
                // `rows N`, `cols N`, `dbmapping N` — each followed by N
                // verbatim lines that the engine consumes.
                int count = tokens.size() >= 2 ? parseInt(tokens[1]) : 0;
                auto& target = iequals(key, "rows")
                                   ? txi.rowSpecs
                                   : (iequals(key, "cols") ? txi.colSpecs : txi.dbMapping);
                target.reserve(count);
                for (int i = 0; i < count; ++i)
                {
                    target.emplace_back(trim(readLine(text, pos)));
                }
            }
            else if (iequals(key, "filerange"))
            {
                if (tokens.size() >= 3)
                {
                    txi.fileRange = std::array<std::string, 2>{
                        std::string(tokens[1]), std::string(tokens[2])};
                }
            }
            // Unknown keys are silently ignored (per spec).
        }

        return txi;
    }

} // namespace borealis::nwn::mdl
