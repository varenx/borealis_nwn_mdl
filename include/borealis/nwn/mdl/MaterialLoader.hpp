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
 * @file MaterialLoader.hpp
 * @brief MTR material file loading and resolution.
 *
 * This file defines the MaterialLoader class which handles parsing MTR files,
 * resolving material dependencies, and finding textures with fallback logic.
 * Supports both filesystem loading and in-memory loading from archives.
 */

#include <filesystem>
#include <functional>
#include <span>
#include "Material.hpp"
#include "Texture.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Callback for checking resource existence.
     *
     * Used during material resolution to check if textures exist in
     * an archive or other resource system.
     *
     * @param name Resource name to check (lowercase, with extension).
     * @return True if the resource exists, false otherwise.
     */
    using ResourceExistsCallback = std::function<bool(const std::string& name)>;

    /**
     * @brief Material file loader and resolver.
     *
     * Handles loading MTR (material) files from filesystem or memory,
     * parsing their contents, and resolving materials with proper texture
     * fallback logic.
     *
     * Material resolution follows this order:
     * 1. If materialName is set, look for materialName.mtr
     * 2. Otherwise, look for diffuseTexture.mtr
     * 3. If no MTR found, look for diffuseTexture.dds
     * 4. If no DDS found, look for diffuseTexture.tga
     *
     * @note Instances are not thread-safe. Create separate loaders per thread.
     */
    class MaterialLoader
    {
    public:
        /// @name MTR Parsing
        /// Methods for parsing MTR material files.
        /// @{

        /**
         * @brief Load and parse MTR file from filesystem.
         * @param path Path to the MTR file.
         * @return Parsed material data or error.
         */
        static auto loadMtrFromFile(const std::filesystem::path& path) -> Result<MtrMaterial>;

        /**
         * @brief Parse MTR from raw data.
         * @param data Raw MTR file data.
         * @return Parsed material data or error.
         */
        static auto loadMtrFromMemory(std::span<const std::byte> data) -> Result<MtrMaterial>;

        /**
         * @brief Parse MTR from text string.
         * @param text MTR file contents as text.
         * @return Parsed material data or error.
         */
        static auto parseMtr(std::string_view text) -> Result<MtrMaterial>;

        /// @}

        /// @name Dependency Resolution
        /// Methods for determining required resources before loading.
        /// @{

        /**
         * @brief Get texture dependencies from a parsed MTR.
         *
         * Returns base names (without extension) of all textures referenced
         * by the material.
         *
         * @param mtr Parsed material data.
         * @return List of texture base names.
         */
        static auto getMtrTextureDependencies(const MtrMaterial& mtr) -> std::vector<std::string>;

        /**
         * @brief Get texture dependencies from raw MTR data.
         *
         * Parses the MTR and extracts texture dependencies.
         *
         * @param mtrData Raw MTR file data.
         * @return List of texture base names, or error.
         */
        static auto getMtrTextureDependencies(std::span<const std::byte> mtrData)
            -> Result<std::vector<std::string>>;

        /**
         * @brief Get all missing dependencies for a material.
         *
         * Checks what MTR files and textures are needed but not available
         * in the provided data maps.
         *
         * @param materialName From mesh's materialname property (can be empty).
         * @param diffuseTexture From mesh's bitmap/texture0 property.
         * @param rawMaterials Map of filename to raw data for MTR files.
         * @param rawTextures Map of texture name to raw data for textures.
         * @return Result with missingMtrFiles and missingTextures populated.
         */
        static auto getMissingDependencies(const std::string& materialName,
                                           const std::string& diffuseTexture,
                                           const MaterialDataMap& rawMaterials,
                                           const TextureDataMap& rawTextures) -> MaterialLoadResult;

        /// @}

        /// @name Material Resolution
        /// Methods for resolving materials with texture lookup.
        /// @{

        /**
         * @brief Resolve material from filesystem.
         *
         * Implements the standard material resolution order with filesystem
         * texture lookup.
         *
         * @param materialName From mesh's materialname property (can be empty).
         * @param diffuseTexture From mesh's bitmap/texture0 property.
         * @param searchPath Directory to search for files.
         * @return Resolved material with all texture paths determined.
         */
        static auto resolveMaterial(const std::string& materialName,
                                    const std::string& diffuseTexture,
                                    const std::filesystem::path& searchPath)
            -> Result<ResolvedMaterial>;

        /**
         * @brief Resolve material from raw data with existence callback.
         *
         * Uses the provided callback to check if textures exist. The caller
         * is responsible for loading the actual texture data.
         *
         * @param materialName From mesh's materialname property (can be empty).
         * @param diffuseTexture From mesh's bitmap/texture0 property.
         * @param rawMaterials Map of filename to raw data for MTR files.
         * @param resourceExists Callback to check if a texture exists.
         * @return Resolved material with texture names.
         */
        static auto resolveMaterialFromMemory(const std::string& materialName,
                                              const std::string& diffuseTexture,
                                              const MaterialDataMap& rawMaterials,
                                              const ResourceExistsCallback& resourceExists)
            -> Result<ResolvedMaterial>;

        /**
         * @brief Resolve material with dependency checking.
         *
         * If dependencies are missing, returns them in the result so the
         * caller can load them and retry.
         *
         * @param materialName From mesh's materialname property (can be empty).
         * @param diffuseTexture From mesh's bitmap/texture0 property.
         * @param rawMaterials Map of filename to raw data for MTR files.
         * @param rawTextures Map of texture name to raw data for textures.
         * @return Result with resolved material or missing dependencies.
         */
        static auto resolveMaterialWithDeps(const std::string& materialName,
                                            const std::string& diffuseTexture,
                                            const MaterialDataMap& rawMaterials,
                                            const TextureDataMap& rawTextures)
            -> MaterialLoadResult;

        /// @}

        /// @name Utility Methods
        /// @{

        /**
         * @brief Get expected MTR filename for a base name.
         * @param baseName Material or texture base name (without extension).
         * @return Filename with .mtr extension (e.g., "armor.mtr").
         */
        static auto getMtrFilename(const std::string& baseName) -> std::string;

        /// @}

    private:
        static auto toLower(const std::string& str) -> std::string;
        static auto stripExtension(const std::string& filename) -> std::string;

        static auto findTexture(const std::string& baseName,
                                const std::filesystem::path& searchPath) -> std::string;

        static auto findTextureFromMemory(const std::string& baseName,
                                          const ResourceExistsCallback& resourceExists)
            -> std::string;

        static void applyMtrToResolved(const MtrMaterial& mtr, ResolvedMaterial& resolved,
                                       const std::filesystem::path& searchPath);

        static void applyMtrToResolvedFromMemory(const MtrMaterial& mtr, ResolvedMaterial& resolved,
                                                 const ResourceExistsCallback& resourceExists);

        static auto findTextureInMap(const std::string& baseName, const TextureDataMap& rawTextures)
            -> std::string;

        static auto textureExistsInMap(const std::string& baseName,
                                       const TextureDataMap& rawTextures) -> bool;

        static void applyMtrToResolvedWithDeps(const MtrMaterial& mtr, ResolvedMaterial& resolved,
                                               const TextureDataMap& rawTextures,
                                               std::vector<std::string>& missingTextures);
    };

} // namespace borealis::nwn::mdl
