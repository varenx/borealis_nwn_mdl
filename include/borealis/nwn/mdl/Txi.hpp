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
#pragma once

/**
 * @file Txi.hpp
 * @brief Texture Info (.txi) sidecar file data structures and loader.
 *
 * `.txi` files are pure-ASCII sidecars for a texture. They carry extra
 * attributes that would otherwise have no home in the texture format itself:
 * procedural animation parameters, composite texture overlays (bump/env maps),
 * and font-sheet metadata. The NWN engine treats the file content as a flat
 * key/value stream and silently ignores unrecognised keys, so files may freely
 * mix procedural and font-sheet entries.
 *
 * See the NWN MDL v5 spec §Texture Info Files (.txi).
 */

#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Per-channel RGBA vector used by `channelscale` / `channeltranslate`.
     */
    struct TxiChannelVector
    {
        float r{0.0f};
        float g{0.0f};
        float b{0.0f};
        float a{0.0f};
    };

    /**
     * @brief A single glyph cell's UV bounds (font sheets).
     */
    struct TxiGlyphCoords
    {
        float x{0.0f};
        float y{0.0f};
    };

    /**
     * @brief Parsed .txi file contents.
     *
     * All fields are optional; absent keys mean "use renderer/engine default".
     * Procedural-texture keys and font-sheet keys coexist in the same struct
     * because the engine permits mixing them.
     */
    struct TxiData
    {
        /// @name Procedural / Animated Texture
        /// @{
        std::optional<std::string> procedureType; ///< `proceduretype` — algorithm id.
        std::optional<TxiChannelVector> channelScale; ///< `channelscale`.
        std::optional<TxiChannelVector> channelTranslate; ///< `channeltranslate`.
        std::optional<bool> distort; ///< `distort`.
        std::optional<float> distortionAmplitude; ///< `distortionamplitude`.
        std::optional<float> speed; ///< `speed`.
        std::optional<int> arturoWidth; ///< `arturowidth`.
        std::optional<int> arturoHeight; ///< `arturoheight`.
        std::optional<int> defaultWidth; ///< `defaultwidth`.
        std::optional<int> defaultHeight; ///< `defaultheight`.
        std::optional<int> downsampleMin; ///< `downsamplemin`.
        std::optional<int> downsampleMax; ///< `downsamplemax`.
        std::optional<float> alphaMean; ///< `alphamean`.
        std::optional<int> mipmap; ///< `mipmap`.
        std::optional<int> filter; ///< `filter`.
        /// @}

        /// @name Composite / Overlay Textures
        /// @{
        std::optional<std::string> bumpMapTexture; ///< `bumpmaptexture`.
        std::optional<std::string> bumpyShinyTexture; ///< `bumpyshinytexture`.
        std::optional<std::string> envMapTexture; ///< `envmaptexture`.
        std::optional<std::string> bumpReplacementTexture; ///< `bumpreplacementtexture`.
        /// @}

        /// @name Font Sheet
        /// @{
        std::optional<int> fontHeight;
        std::optional<int> fontWidth;
        std::optional<int> baselineHeight;
        std::optional<int> textureWidth;
        std::optional<int> numY;
        std::optional<int> numChars;
        std::optional<int> numCharsPerSheet;
        std::optional<float> spacingR;
        std::optional<float> spacingB;
        std::optional<float> caretIndent;
        std::optional<bool> isDoubleByte;
        std::optional<int> codepage;

        /// Rows of UV coordinates for glyphs (one row per `upperleftcoords` line).
        std::vector<TxiGlyphCoords> upperLeftCoords;
        std::vector<TxiGlyphCoords> lowerRightCoords;

        /// Row / column control strings for DBCS fonts. Stored verbatim —
        /// the engine consumes them line-by-line.
        std::vector<std::string> rowSpecs;
        std::vector<std::string> colSpecs;
        std::vector<std::string> dbMapping;

        /// @brief `filerange <start> <end>` for multi-file font sets.
        std::optional<std::array<std::string, 2>> fileRange;
        /// @}
    };

    /**
     * @brief Parser / loader for .txi texture info sidecars.
     *
     * All methods are stateless static helpers; create-and-use is the only
     * pattern.
     */
    class TxiLoader
    {
    public:
        /** @brief Parse a .txi file from disk. */
        static auto loadFromFile(const std::filesystem::path& path) -> Result<TxiData>;

        /** @brief Parse a .txi file from a raw byte buffer. */
        static auto loadFromMemory(std::span<const std::byte> data) -> Result<TxiData>;

        /** @brief Parse a .txi file from an in-memory string. */
        static auto parse(std::string_view text) -> Result<TxiData>;
    };

} // namespace borealis::nwn::mdl
