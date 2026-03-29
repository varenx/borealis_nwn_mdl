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
 * @file Texture.hpp
 * @brief Texture loading and data structures.
 *
 * This file defines texture data structures and the TextureLoader class
 * for loading textures in TGA, DDS, and PLT formats. All textures are
 * converted to RGBA8 format after loading for uniform handling.
 */

#include <array>
#include <filesystem>
#include <span>
#include <unordered_map>
#include <vector>
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Loaded texture data in RGBA8 format.
     *
     * Represents a decoded texture with pixels converted to 32-bit RGBA.
     */
    struct TextureData
    {
        uint32_t width{0}; ///< Texture width in pixels.
        uint32_t height{0}; ///< Texture height in pixels.
        TextureFormat format{TextureFormat::RGBA8}; ///< Always RGBA8 after loading.
        std::vector<uint8_t> pixels; ///< Pixel data (RGBA, 4 bytes per pixel).
        bool hasAlpha{false}; ///< True if texture has meaningful alpha.

        /**
         * @brief Get total pixel count.
         * @return width * height
         */
        [[nodiscard]] auto pixelCount() const -> size_t
        {
            return width * height;
        }

        /**
         * @brief Get expected byte size of pixel data.
         * @return width * height * 4
         */
        [[nodiscard]] auto expectedSize() const -> size_t
        {
            return width * height * 4;
        }
    };

    /**
     * @brief PLT texture data before palette conversion.
     *
     * PLT (palette) textures store layer and color indices that are
     * converted to RGBA using a palette selection.
     */
    struct PltTextureData
    {
        uint32_t width{0}; ///< Texture width in pixels.
        uint32_t height{0}; ///< Texture height in pixels.

        /**
         * @brief Single pixel in PLT format.
         */
        struct Pixel
        {
            uint8_t paletteIndex; ///< Color index within the palette row (0-255).
            uint8_t layerIndex; ///< Which palette layer this pixel uses (0-9).
        };

        std::vector<Pixel> pixels; ///< Pixel data.
    };

    /**
     * @brief Non-owning view into raw texture data.
     *
     * Used for passing texture data from archives without copying.
     */
    struct RawTextureData
    {
        const std::byte* data{nullptr}; ///< Pointer to raw bytes.
        std::size_t size{0}; ///< Size in bytes.
    };

    /**
     * @brief Map of texture names to raw data.
     *
     * Keys should be lowercase filename with extension (e.g., "armor.dds").
     */
    using TextureDataMap = std::unordered_map<std::string, RawTextureData>;

    /**
     * @brief PLT palette layer indices.
     *
     * Identifies which of the 10 color layers a PLT pixel belongs to.
     */
    enum class PltLayer : uint8_t
    {
        Skin = 0, ///< Skin tone layer.
        Hair = 1, ///< Hair color layer.
        Metal1 = 2, ///< Primary metal layer.
        Metal2 = 3, ///< Secondary metal layer.
        Cloth1 = 4, ///< Primary cloth layer.
        Cloth2 = 5, ///< Secondary cloth layer.
        Leather1 = 6, ///< Primary leather layer.
        Leather2 = 7, ///< Secondary leather layer.
        Tattoo1 = 8, ///< Primary tattoo layer.
        Tattoo2 = 9 ///< Secondary tattoo layer.
    };

    /**
     * @brief Texture loader for TGA, DDS, and PLT formats.
     *
     * Handles loading textures from files or memory, auto-detecting format,
     * and converting all formats to RGBA8 for uniform handling.
     *
     * @note Instances are not thread-safe. Create separate loaders per thread.
     */
    class TextureLoader
    {
    public:
        /// @name File Loading
        /// @{

        /**
         * @brief Load texture from file, auto-detecting format.
         * @param path Path to the texture file.
         * @return Loaded texture data or error.
         */
        [[nodiscard]] auto loadFromFile(const std::filesystem::path& path) const
            -> Result<TextureData>;

        /// @}

        /// @name Memory Loading
        /// @{

        /**
         * @brief Load texture from raw data, auto-detecting format.
         * @param data Raw texture file data.
         * @return Loaded texture data or error.
         */
        [[nodiscard]] auto loadFromMemory(std::span<const std::byte> data) const
            -> Result<TextureData>;

        /**
         * @brief Load texture from raw data with format hint.
         * @param data Raw texture file data.
         * @param formatHint Expected format (Unknown to auto-detect).
         * @return Loaded texture data or error.
         */
        [[nodiscard]] auto loadFromMemory(std::span<const std::byte> data,
                                          TextureFormat formatHint) const -> Result<TextureData>;

        /// @}

        /// @name Search and Load
        /// @{

        /**
         * @brief Search for texture in directory and load.
         *
         * Tries different extensions (TGA, DDS, PLT) and performs
         * case-insensitive filename matching.
         *
         * @param textureName Base texture name (without extension).
         * @param searchPath Directory to search in.
         * @return Loaded texture data or error.
         */
        [[nodiscard]] auto findAndLoad(const std::string& textureName,
                                       const std::filesystem::path& searchPath) const
            -> Result<TextureData>;

        /**
         * @brief Search for texture in data map and load.
         *
         * Tries different extensions (TGA, DDS, PLT) to find the texture.
         *
         * @param textureName Base texture name (without extension).
         * @param rawTextures Map of texture filename to raw data.
         * @return Loaded texture data or error.
         */
        [[nodiscard]] auto findAndLoadFromMemory(const std::string& textureName,
                                                 const TextureDataMap& rawTextures) const
            -> Result<TextureData>;

        /// @}

        /// @name Texture Existence Checking
        /// @{

        /**
         * @brief Check if texture exists in data map.
         *
         * Checks for the texture with any supported extension.
         *
         * @param textureName Base texture name (without extension).
         * @param rawTextures Map of texture filename to raw data.
         * @return True if texture is found.
         */
        static auto existsInMap(const std::string& textureName, const TextureDataMap& rawTextures)
            -> bool;

        /**
         * @brief Find texture name with extension in data map.
         *
         * Searches for the texture and returns the full filename if found.
         *
         * @param textureName Base texture name (without extension).
         * @param rawTextures Map of texture filename to raw data.
         * @return Full filename with extension, or empty if not found.
         */
        static auto findNameInMap(const std::string& textureName, const TextureDataMap& rawTextures)
            -> std::string;

        /// @}

        /// @name PLT Texture Handling
        /// @{

        /**
         * @brief Load PLT texture from file without conversion.
         * @param path Path to the PLT file.
         * @return PLT texture data or error.
         */
        static auto loadPltFromFile(const std::filesystem::path& path) -> Result<PltTextureData>;

        /**
         * @brief Load PLT texture from memory without conversion.
         * @param data Raw PLT file data.
         * @return PLT texture data or error.
         */
        static auto loadPltFromMemory(std::span<const std::byte> data) -> Result<PltTextureData>;

        /**
         * @brief Convert PLT texture to RGBA using palette selection.
         * @param plt PLT texture data.
         * @param paletteSelection Palette row (0-255) for each of 10 layers.
         * @return Converted RGBA texture data.
         */
        static auto convertPltToRGBA(const PltTextureData& plt,
                                     const std::array<uint8_t, 10>& paletteSelection)
            -> TextureData;

        /**
         * @brief Set PLT palette selection for automatic conversion.
         *
         * Used when loading PLT textures via findAndLoad methods.
         *
         * @param selections Palette row (0-255) for each of 10 layers.
         */
        void setPltPalette(const std::array<uint8_t, 10>& selections)
        {
            m_PltPaletteSelections = selections;
        }

        /**
         * @brief Get the current PLT palette selection.
         * @return Current palette selection array.
         */
        [[nodiscard]] auto getPltPalette() const -> const std::array<uint8_t, 10>&
        {
            return m_PltPaletteSelections;
        }

        /**
         * @brief Get default PLT palettes.
         *
         * Returns grayscale fallback palettes for use when no
         * game palettes are available.
         *
         * @return Array of 10 palettes, each with 256 RGBA colors.
         */
        static auto getDefaultPalettes() -> std::array<std::array<uint32_t, 256>, 10>;

        /// @}

    private:
        static auto readFile(const std::filesystem::path& path) -> std::vector<std::byte>;
        static auto detectFormat(std::span<const std::byte> data) -> TextureFormat;
        static auto toLower(const std::string& str) -> std::string;
        static auto findFileIgnoreCase(const std::filesystem::path& dir,
                                       const std::string& filename) -> std::filesystem::path;

        std::array<uint8_t, 10> m_PltPaletteSelections{}; ///< Current PLT palette selection.
    };

} // namespace borealis::nwn::mdl
