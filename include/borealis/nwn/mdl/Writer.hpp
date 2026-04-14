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
 * @file Writer.hpp
 * @brief MDL ASCII format writer/decompiler.
 *
 * This file provides functionality to serialize a loaded Model back to
 * the ASCII MDL text format. This enables round-trip editing workflows
 * where models can be loaded, modified, and written back out.
 */

#include <cstddef>
#include <string>
#include <vector>
#include "Model.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Options for controlling ASCII output format.
     */
    struct WriteOptions
    {
        int floatPrecision{6}; ///< Decimal places for floating point values.
        bool includeComments{false}; ///< Include part-number comments in output.
    };

    /**
     * @brief Write a model to ASCII MDL format.
     *
     * Serializes the given Model to a string in the NWN ASCII MDL format.
     * The output can be written to a .mdl file and loaded by the NWN toolset
     * or this library.
     *
     * @param model The model to serialize.
     * @param options Optional formatting options.
     * @return The ASCII MDL string on success, or an Error on failure.
     *
     * @code
     * // Example usage:
     * auto result = writeAscii(model);
     * if (result) {
     *     std::ofstream out("model.mdl");
     *     out << *result;
     * }
     * @endcode
     */
    auto writeAscii(const Model& model, const WriteOptions& options = {}) -> Result<std::string>;

    /**
     * @brief Write a model to the NWN binary MDL format.
     *
     * Serializes the given Model to a buffer in the NWN binary MDL format.
     * The output is a complete file image (12-byte header + core block +
     * volatile block) that is loadable by the NWN engine and by this
     * library's BinaryParser.
     *
     * The writer emits:
     * - 12-byte file header (zero marker + coreLen + volatileLen)
     * - Core block (ProxyModel → ProxyAnimations → node tree)
     * - Volatile block (vertex / UV / normal / index / tangent / handedness
     *   / colour / skin-weight / skin-bone-ref data, in spec order)
     *
     * Text fields are null-terminated and zero-padded to their fixed
     * widths. Deprecated fields (`vertexindices`, `leftoverfaces`, etc.)
     * are emitted as empty lists.
     *
     * @param model The model to serialize.
     * @return Binary MDL bytes on success, or an Error on failure.
     */
    auto writeBinary(const Model& model) -> Result<std::vector<std::byte>>;

} // namespace borealis::nwn::mdl
