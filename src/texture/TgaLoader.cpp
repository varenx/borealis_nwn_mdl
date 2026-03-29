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
#include "internal/TgaLoader.hpp"
#include <algorithm>
#include <cstring>

namespace borealis::nwn::mdl::internal
{

    auto TgaLoader::load(std::span<const std::byte> data) -> Result<TextureData>
    {
        if (data.size() < Header::PACKED_SIZE)
        {
            return std::unexpected(Error("TGA file too small"));
        }

        auto header = Header::fromData(data.data());
        const uint8_t* src = reinterpret_cast<const uint8_t*>(data.data()) + Header::PACKED_SIZE;

        // Validate image type
        if (header.imageType != TGA_MAP && header.imageType != TGA_RGB &&
            header.imageType != TGA_MONO && header.imageType != TGA_RLE_MAP &&
            header.imageType != TGA_RLE_RGB && header.imageType != TGA_RLE_MONO)
        {
            return std::unexpected(
                Error("Unsupported TGA image type: " + std::to_string(header.imageType)));
        }

        // Skip ID field
        src += header.idLength;

        // Get color map if present
        const uint8_t* colorMap = nullptr;
        if (header.colorMapType == 1)
        {
            colorMap = src;
            int colorMapBytes = (header.colorMapBits + 7) / 8;
            src += header.colorMapLength * colorMapBytes;
        }

        TextureData texture;
        texture.width = header.width;
        texture.height = header.height;
        texture.format = TextureFormat::RGBA8;
        texture.pixels.resize(texture.width * texture.height * 4);
        texture.hasAlpha = (header.bitsPerPixel == 32);

        int bpp = (header.bitsPerPixel + 7) / 8;
        bool isRLE = (header.imageType == TGA_RLE_MAP || header.imageType == TGA_RLE_RGB ||
                      header.imageType == TGA_RLE_MONO);

        // Decode image data
        if (isRLE)
        {
            decodeRLE(src, texture.pixels.data(), texture.width * texture.height, bpp, colorMap,
                      header.colorMapBits);
        }
        else
        {
            uint8_t* dst = texture.pixels.data();
            for (uint32_t i = 0; i < texture.width * texture.height; i++)
            {
                readPixel(src, dst, bpp, colorMap, header.colorMapBits);
                dst += 4;
            }
        }

        // Handle image orientation
        const bool flipX = (header.descriptor & 0x10) != 0;

        if ((header.descriptor & 0x20) == 0) // flipY
        {
            std::vector<uint8_t> row(texture.width * 4);
            for (uint32_t y = 0; y < texture.height / 2; y++)
            {
                uint8_t* top = texture.pixels.data() + y * texture.width * 4;
                uint8_t* bottom =
                    texture.pixels.data() + (texture.height - 1 - y) * texture.width * 4;
                std::memcpy(row.data(), top, texture.width * 4);
                std::memcpy(top, bottom, texture.width * 4);
                std::memcpy(bottom, row.data(), texture.width * 4);
            }
        }

        if (flipX)
        {
            for (uint32_t y = 0; y < texture.height; y++)
            {
                uint8_t* row = texture.pixels.data() + y * texture.width * 4;
                for (uint32_t x = 0; x < texture.width / 2; x++)
                {
                    uint32_t left = x * 4;
                    uint32_t right = (texture.width - 1 - x) * 4;
                    std::swap(row[left], row[right]);
                    std::swap(row[left + 1], row[right + 1]);
                    std::swap(row[left + 2], row[right + 2]);
                    std::swap(row[left + 3], row[right + 3]);
                }
            }
        }

        return texture;
    }

    void TgaLoader::readPixel(const uint8_t*& src, uint8_t* dst, int bpp, const uint8_t* colorMap,
                              int colorMapBits)
    {
        if (colorMap && bpp == 1)
        {
            // Indexed color
            int index = *src++;
            int cmBpp = (colorMapBits + 7) / 8;
            const uint8_t* cmEntry = colorMap + index * cmBpp;

            if (colorMapBits == 24)
            {
                dst[0] = cmEntry[2]; // R (BGR -> RGB)
                dst[1] = cmEntry[1]; // G
                dst[2] = cmEntry[0]; // B
                dst[3] = 255; // A
            }
            else if (colorMapBits == 32)
            {
                dst[0] = cmEntry[2]; // R
                dst[1] = cmEntry[1]; // G
                dst[2] = cmEntry[0]; // B
                dst[3] = cmEntry[3]; // A
            }
            else if (colorMapBits == 16 || colorMapBits == 15)
            {
                uint16_t pixel = cmEntry[0] | (cmEntry[1] << 8);
                dst[0] = ((pixel >> 10) & 0x1F) * 255 / 31; // R
                dst[1] = ((pixel >> 5) & 0x1F) * 255 / 31; // G
                dst[2] = (pixel & 0x1F) * 255 / 31; // B
                dst[3] = 255;
            }
        }
        else if (bpp == 1)
        {
            // Grayscale
            dst[0] = dst[1] = dst[2] = *src++;
            dst[3] = 255;
        }
        else if (bpp == 2)
        {
            // 16-bit RGB (5-5-5 or 5-6-5)
            uint16_t pixel = src[0] | (src[1] << 8);
            src += 2;
            dst[0] = ((pixel >> 10) & 0x1F) * 255 / 31; // R
            dst[1] = ((pixel >> 5) & 0x1F) * 255 / 31; // G
            dst[2] = (pixel & 0x1F) * 255 / 31; // B
            dst[3] = 255;
        }
        else if (bpp == 3)
        {
            // 24-bit BGR
            dst[2] = *src++; // B
            dst[1] = *src++; // G
            dst[0] = *src++; // R
            dst[3] = 255;
        }
        else if (bpp == 4)
        {
            // 32-bit BGRA
            dst[2] = *src++; // B
            dst[1] = *src++; // G
            dst[0] = *src++; // R
            dst[3] = *src++; // A
        }
    }

    void TgaLoader::decodeRLE(const uint8_t* src, uint8_t* dst, int pixelCount, int bpp,
                              const uint8_t* colorMap, int colorMapBits)
    {
        uint8_t pixel[4];
        int written = 0;

        while (written < pixelCount)
        {
            uint8_t header = *src++;
            int count = (header & 0x7F) + 1;

            if (header & 0x80)
            {
                // RLE packet - repeat one pixel
                readPixel(src, pixel, bpp, colorMap, colorMapBits);
                for (int i = 0; i < count && written < pixelCount; i++)
                {
                    std::memcpy(dst, pixel, 4);
                    dst += 4;
                    written++;
                }
            }
            else
            {
                // Raw packet - copy multiple pixels
                for (int i = 0; i < count && written < pixelCount; i++)
                {
                    readPixel(src, dst, bpp, colorMap, colorMapBits);
                    dst += 4;
                    written++;
                }
            }
        }
    }

} // namespace borealis::nwn::mdl::internal
