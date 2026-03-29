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

#include <span>
#include "borealis/nwn/mdl/Texture.hpp"

namespace borealis::nwn::mdl::internal
{

    class DdsLoader
    {
    public:
        static auto load(std::span<const std::byte> data) -> Result<TextureData>;

    private:
        // Standard DDS format structures
        struct PixelFormat
        {
            uint32_t size;
            uint32_t flags;
            uint32_t fourCC;
            uint32_t rgbBitCount;
            uint32_t rBitMask;
            uint32_t gBitMask;
            uint32_t bBitMask;
            uint32_t aBitMask;
        };

        struct Header
        {
            uint32_t magic; // "DDS "
            uint32_t size; // 124
            uint32_t flags;
            uint32_t height;
            uint32_t width;
            uint32_t pitchOrLinearSize;
            uint32_t depth;
            uint32_t mipMapCount;
            uint32_t reserved1[11];
            PixelFormat pixelFormat;
            uint32_t caps1;
            uint32_t caps2;
            uint32_t reserved2[3];
        };

        // Bioware custom DDS format header
        struct BiowareHeader
        {
            uint32_t width;
            uint32_t height;
            uint32_t colors; // 3 = DXT1, 4 = DXT5
            uint32_t reserved1;
            uint32_t reserved2;
        };

        static constexpr uint32_t MAGIC_DDS = 0x20534444; // "DDS "
        static constexpr uint32_t FOURCC_DXT1 = 0x31545844; // "DXT1"
        static constexpr uint32_t FOURCC_DXT3 = 0x33545844; // "DXT3"
        static constexpr uint32_t FOURCC_DXT5 = 0x35545844; // "DXT5"

        static auto loadStandardDDS(std::span<const std::byte> data) -> Result<TextureData>;
        static auto loadBiowareDDS(std::span<const std::byte> data) -> Result<TextureData>;

        static void decompressColorBlock(const uint8_t* src, uint32_t* dst, int x, int y,
                                         uint32_t width, int colors);
        static void decompressDXT5AlphaBlock(const uint8_t* src, uint32_t* dst, int x, int y,
                                             uint32_t width);

        static void decode565(uint16_t color, uint8_t& r, uint8_t& g, uint8_t& b);
    };

} // namespace borealis::nwn::mdl::internal
