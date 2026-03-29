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
 * @file Material.hpp
 * @brief Material data structures for NWN MTR files.
 *
 * This file defines data structures for storing material data parsed from
 * MTR (material) files, including texture references, shader settings,
 * and rendering flags. Also defines the resolved material structure used
 * by renderers after material resolution.
 */

#include <array>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Render hint for shader selection.
     *
     * Hints to the renderer about what shader features are needed.
     */
    enum class RenderHint
    {
        None, ///< No special rendering required.
        NormalAndSpecMapped, ///< Use normal and specular mapping.
        NormalTangents ///< Generate tangent data for normal mapping.
    };

    /**
     * @brief Shader parameter value type.
     *
     * Can hold float, int, or Vec4 values for shader uniforms.
     */
    using ShaderParamValue = std::variant<float, int, glm::vec4>;

    /**
     * @brief Named shader parameter.
     *
     * Represents a uniform variable to pass to custom shaders.
     */
    struct ShaderParameter
    {
        std::string name; ///< Parameter name (uniform name in shader).
        ShaderParamValue value; ///< Parameter value.
    };

    /**
     * @brief Standard texture slots as defined by NWN:EE.
     *
     * Identifies which texture slot a texture is assigned to.
     * Slots 0-5 have standard meanings; slots 6-10 are custom.
     */
    enum class TextureSlot : uint8_t
    {
        Diffuse = 0, ///< texture0 - Base color/diffuse.
        Normal = 1, ///< texture1 - Normal map.
        Specular = 2, ///< texture2 - Specular map.
        Roughness = 3, ///< texture3 - Roughness/glossiness.
        Height = 4, ///< texture4 - Height/displacement map.
        Illumination = 5, ///< texture5 - Self-illumination/emissive.
        Custom6 = 6, ///< texture6 - Custom use.
        Custom7 = 7, ///< texture7 - Custom use.
        Custom8 = 8, ///< texture8 - Custom use.
        Custom9 = 9, ///< texture9 - Custom use.
        Custom10 = 10, ///< texture10 - Custom use.
        Count = 11 ///< Number of texture slots.
    };

    /**
     * @brief Material data parsed from MTR file.
     *
     * Contains all data that can be specified in a NWN MTR material file,
     * including texture references, rendering hints, and shader parameters.
     */
    struct MtrMaterial
    {
        /// @name Texture References
        /// @{

        /**
         * @brief Texture names for each slot.
         *
         * Empty string means not set; "null" means explicit null.
         * Indexed by TextureSlot values.
         */
        std::array<std::string, 11> textures{};

        /// @}

        /// @name Rendering Hints and Flags
        /// @{

        RenderHint renderHint{RenderHint::None}; ///< Shader selection hint.
        bool transparency{false}; ///< Force render after opaque geometry.
        bool twoSided{false}; ///< Render both front and back faces.
        int sampleFramebuffer{0}; ///< 0=off, 1=before shadows, 2=after.
        bool volumetric{false}; ///< Backface-to-frontface depth rendering.

        /// @}

        /// @name Custom Shaders
        /// Shader resource references (resrefs).
        /// @{

        std::string customShaderVS; ///< Vertex shader resref.
        std::string customShaderFS; ///< Fragment shader resref.
        std::string customShaderGS; ///< Geometry shader resref.

        /// @}

        /// @name Shader Parameters
        /// @{

        std::vector<ShaderParameter> parameters; ///< Uniform values.

        /// @}

        /// @name Legacy Support
        /// @{

        std::string bitmap; ///< Legacy bitmap reference.

        /// @}

        /// @name Query Methods
        /// @{

        /**
         * @brief Check if a texture slot is set.
         * @param slot Texture slot to check.
         * @return True if the slot has a texture assigned (not empty, not "null").
         */
        [[nodiscard]] auto hasTexture(TextureSlot slot) const -> bool
        {
            auto idx = static_cast<size_t>(slot);
            return idx < textures.size() && !textures[idx].empty() && textures[idx] != "null";
        }

        /**
         * @brief Get a texture name for a slot.
         * @param slot Texture slot to query.
         * @return Texture name, or empty string if not set.
         */
        [[nodiscard]] auto getTexture(TextureSlot slot) const -> const std::string&
        {
            static constexpr std::string empty;
            if (const auto idx = static_cast<size_t>(slot);
                idx < textures.size() && textures[idx] != "null")
            {
                return textures[idx];
            }
            return empty;
        }

        /// @}
    };

    /**
     * @brief Resolved material ready for rendering.
     *
     * After material resolution, this structure contains all texture names
     * with extensions and rendering flags determined. This is what the
     * renderer uses for drawing meshes.
     */
    struct ResolvedMaterial
    {
        /// @name Resolved Textures
        /// @{

        /**
         * @brief Resolved texture names for each slot.
         *
         * Names include extension (e.g., "armor.dds") and are ready to load.
         * Empty string means no texture for that slot.
         */
        std::array<std::string, 11> textureNames{};

        /**
         * @brief Flags indicating which slots have textures.
         */
        std::array<bool, 11> hasTexture{};

        /// @}

        /// @name Material Properties
        /// @{

        RenderHint renderHint{RenderHint::None}; ///< Shader selection hint.
        bool transparency{false}; ///< Render after opaque geometry.
        bool twoSided{false}; ///< Render both faces.
        bool hasNormalMap{false}; ///< True if normal map is present.
        bool hasSpecularMap{false}; ///< True if specular map is present.
        bool hasRoughnessMap{false}; ///< True if roughness map is present.
        bool hasHeightMap{false}; ///< True if height map is present.
        bool hasIlluminationMap{false}; ///< True if illumination map is present.

        /// @}

        /// @name Shader Parameters
        /// @{

        std::vector<ShaderParameter> parameters; ///< Uniform values for shaders.

        /// @}

        /// @name Debug Information
        /// @{

        std::string sourceMaterialName; ///< Original material name.
        std::string sourceMtrFile; ///< MTR file used (empty if none).

        /// @}

        /// @name Query Methods
        /// @{

        /**
         * @brief Check if material uses PBR textures.
         * @return True if normal, specular, or roughness map is present.
         */
        [[nodiscard]] auto isPBR() const -> bool
        {
            return hasNormalMap || hasSpecularMap || hasRoughnessMap;
        }

        /// @}
    };

    /**
     * @brief Non-owning view into raw material file data.
     *
     * Used for passing material data from archives without copying.
     */
    struct RawMaterialData
    {
        const std::byte* data{nullptr}; ///< Pointer to raw bytes.
        std::size_t size{0}; ///< Size in bytes.
    };

    /**
     * @brief Map of material filenames to raw data.
     *
     * Keys should be lowercase filename with extension (e.g., "armor.mtr").
     */
    using MaterialDataMap = std::unordered_map<std::string, RawMaterialData>;

    /**
     * @brief Result of material resolution with dependency tracking.
     *
     * Can represent three states:
     * - Success: material is resolved and ready to use
     * - Needs more data: dependencies are missing (listed in missing arrays)
     * - Failed: a parse or format error occurred
     */
    struct MaterialLoadResult
    {
        std::optional<ResolvedMaterial> material; ///< Resolved material (if successful).
        std::vector<std::string>
            missingMtrFiles; ///< Missing MTR files (lowercase, .mtr extension).
        std::vector<std::string> missingTextures; ///< Missing textures (lowercase, no extension).
        std::optional<Error> error; ///< Error details (if failed).

        /// @name State Queries
        /// @{

        /**
         * @brief Check if resolution succeeded.
         * @return True if material is resolved with all textures present.
         */
        [[nodiscard]] auto success() const -> bool
        {
            return material.has_value() && missingTextures.empty();
        }

        /**
         * @brief Check if more data is needed.
         * @return True if MTR files or textures are missing.
         */
        [[nodiscard]] auto needsMoreData() const -> bool
        {
            return !missingMtrFiles.empty() || !missingTextures.empty();
        }

        /**
         * @brief Check if resolution failed with an error.
         * @return True if an error occurred.
         */
        [[nodiscard]] auto failed() const -> bool
        {
            return error.has_value();
        }

        /// @}

        /**
         * @brief Get all missing resources.
         * @return Combined list of missing MTR files and textures.
         */
        [[nodiscard]] auto allMissing() const -> std::vector<std::string>
        {
            std::vector<std::string> result;
            result.reserve(missingMtrFiles.size() + missingTextures.size());
            result.insert(result.end(), missingMtrFiles.begin(), missingMtrFiles.end());
            result.insert(result.end(), missingTextures.begin(), missingTextures.end());
            return result;
        }

        /**
         * @brief Convert to Result<ResolvedMaterial>.
         *
         * Converts this result to a standard Result type. Missing dependencies
         * are converted to an error message.
         *
         * @return Result containing the material or an error.
         */
        auto toResult() && -> Result<ResolvedMaterial>
        {
            if (material)
            {
                return std::move(*material);
            }
            if (error)
            {
                return std::unexpected(*error);
            }
            if (!missingMtrFiles.empty() || !missingTextures.empty())
            {
                std::string msg = "Missing dependencies:";
                for (const auto& mtr : missingMtrFiles)
                {
                    msg += " " + mtr;
                }
                for (const auto& tex : missingTextures)
                {
                    msg += " " + tex;
                }
                return std::unexpected(Error(msg));
            }
            return std::unexpected(Error("Unknown error"));
        }
    };

} // namespace borealis::nwn::mdl
