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

#include <cstring>
#include <span>
#include "borealis/nwn/mdl/Texture.hpp"

namespace borealis::nwn::mdl::internal
{

    class TgaLoader
    {
    public:
        static auto load(std::span<const std::byte> data) -> Result<TextureData>;

    private:
        struct Header
        {
            uint8_t idLength;
            uint8_t colorMapType;
            uint8_t imageType;
            uint16_t colorMapStart;
            uint16_t colorMapLength;
            uint8_t colorMapBits;
            uint16_t xOrigin;
            uint16_t yOrigin;
            uint16_t width;
            uint16_t height;
            uint8_t bitsPerPixel;
            uint8_t descriptor;

            static constexpr size_t PACKED_SIZE = 18;

            static auto fromData(const std::byte* data) -> Header
            {
                Header h;
                h.idLength = static_cast<uint8_t>(data[0]);
                h.colorMapType = static_cast<uint8_t>(data[1]);
                h.imageType = static_cast<uint8_t>(data[2]);
                std::memcpy(&h.colorMapStart, data + 3, 2);
                std::memcpy(&h.colorMapLength, data + 5, 2);
                h.colorMapBits = static_cast<uint8_t>(data[7]);
                std::memcpy(&h.xOrigin, data + 8, 2);
                std::memcpy(&h.yOrigin, data + 10, 2);
                std::memcpy(&h.width, data + 12, 2);
                std::memcpy(&h.height, data + 14, 2);
                h.bitsPerPixel = static_cast<uint8_t>(data[16]);
                h.descriptor = static_cast<uint8_t>(data[17]);
                return h;
            }
        };

        static constexpr uint8_t TGA_NONE = 0;
        static constexpr uint8_t TGA_MAP = 1;
        static constexpr uint8_t TGA_RGB = 2;
        static constexpr uint8_t TGA_MONO = 3;
        static constexpr uint8_t TGA_RLE_MAP = 9;
        static constexpr uint8_t TGA_RLE_RGB = 10;
        static constexpr uint8_t TGA_RLE_MONO = 11;

        static void readPixel(const uint8_t*& src, uint8_t* dst, int bpp, const uint8_t* colorMap,
                              int colorMapBits);
        static void decodeRLE(const uint8_t* src, uint8_t* dst, int pixelCount, int bpp,
                              const uint8_t* colorMap, int colorMapBits);
    };

} // namespace borealis::nwn::mdl::internal
