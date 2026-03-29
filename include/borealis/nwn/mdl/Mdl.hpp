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
 * @file Mdl.hpp
 * @brief Main header file for the borealis_nwn_mdl library.
 *
 * This is the convenience header that includes all public API headers
 * for NWN MDL model loading. Include this single header to access all
 * library functionality.
 *
 * @section mdl_overview Overview
 *
 * The borealis_nwn_mdl library provides functionality for loading and
 * processing Neverwinter Nights MDL (model) files. It supports:
 *
 * - Loading binary and ASCII MDL formats
 * - Supermodel resolution and animation inheritance
 * - Texture loading (TGA, DDS, PLT formats)
 * - Material (MTR) file parsing and resolution
 * - Animation playback with keyframe interpolation
 *
 * @section mdl_usage Basic Usage
 *
 * @code
 * #include <borealis/nwn/mdl/Mdl.hpp>
 *
 * using namespace borealis::nwn::mdl;
 *
 * // Load a model from file
 * MdlLoader loader;
 * auto result = loader.loadFromFile("model.mdl");
 * if (result) {
 *     Model& model = *result;
 *     // Use the model...
 * }
 * @endcode
 *
 * @section mdl_headers Header Organization
 *
 * - Types.hpp - Core types, enums, and math utilities
 * - Controller.hpp - Animation controller structures
 * - Mesh.hpp - Mesh data structures
 * - Node.hpp - Node hierarchy and types
 * - Animation.hpp - Animation data structures
 * - Model.hpp - Complete model structure
 * - Loader.hpp - Model loading functionality
 * - Texture.hpp - Texture loading
 * - Material.hpp - Material data structures
 * - MaterialLoader.hpp - Material file loading and resolution
 * - Writer.hpp - ASCII MDL format writer/decompiler
 * - AnimationPlayer.hpp - Animation playback
 */

// Core types and utilities
#include "Types.hpp"

// Data structures
#include "Animation.hpp"
#include "Controller.hpp"
#include "Mesh.hpp"
#include "Model.hpp"
#include "Node.hpp"

// Loaders
#include "Loader.hpp"
#include "Material.hpp"
#include "MaterialLoader.hpp"
#include "Texture.hpp"

// Writer
#include "Writer.hpp"

// Animation playback
#include "AnimationPlayer.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @name Library Version
     * Compile-time version information.
     * @{
     */

    constexpr int VERSION_MAJOR = 1; ///< Major version number.
    constexpr int VERSION_MINOR = 0; ///< Minor version number.
    constexpr int VERSION_PATCH = 0; ///< Patch version number.
    constexpr const char* VERSION_STRING = "1.0.0"; ///< Version as string.

    /// @}

} // namespace borealis::nwn::mdl
