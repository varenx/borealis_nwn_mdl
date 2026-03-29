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
#include "internal/DdsLoader.hpp"

namespace borealis::nwn::mdl::internal
{

    // Thanks nwnexplorer!
    static constexpr auto ddsRound(double d) -> uint8_t
    {
        int ret = static_cast<int>(d + 0.500001);
        if (ret < 0)
            return 0;
        if (ret > 255)
            return 255;
        return static_cast<uint8_t>(ret);
    }

    auto DdsLoader::load(std::span<const std::byte> data) -> Result<TextureData>
    {
        if (data.size() < 4)
        {
            return std::unexpected(Error("DDS file too small"));
        }

        // Check for standard DDS magic number "DDS "
        const uint32_t magic = *reinterpret_cast<const uint32_t*>(data.data());
        if (magic == MAGIC_DDS)
        {
            return loadStandardDDS(data);
        }

        // Otherwise assume Bioware custom DDS format
        return loadBiowareDDS(data);
    }

    auto DdsLoader::loadStandardDDS(std::span<const std::byte> data) -> Result<TextureData>
    {
        if (data.size() < sizeof(Header))
        {
            return std::unexpected(Error("Standard DDS file too small"));
        }

        const auto* header = reinterpret_cast<const Header*>(data.data());

        // Determine format
        uint32_t fourCC = header->pixelFormat.fourCC;
        bool hasDXTAlpha = false;

        if (fourCC == FOURCC_DXT1)
        {
            hasDXTAlpha = false;
        }
        else if (fourCC == FOURCC_DXT3)
        {
            hasDXTAlpha = true;
        }
        else if (fourCC == FOURCC_DXT5)
        {
            hasDXTAlpha = true;
        }
        else if (fourCC == 0)
        {
            return std::unexpected(Error("Uncompressed DDS not yet supported"));
        }
        else
        {
            return std::unexpected(Error("Unsupported DDS format: " + std::to_string(fourCC)));
        }

        TextureData texture;
        texture.width = header->width;
        texture.height = header->height;
        texture.format = TextureFormat::RGBA8;
        texture.pixels.resize(texture.width * texture.height * 4);
        texture.hasAlpha = hasDXTAlpha;

        const uint8_t* src = reinterpret_cast<const uint8_t*>(data.data()) + sizeof(Header);
        auto* pixels = reinterpret_cast<uint32_t*>(texture.pixels.data());

        // Process blocks like nwnexplorer does
        int x = 0, y = 0;
        int colors = (fourCC == FOURCC_DXT1) ? 3 : 4;

        while (y < static_cast<int>(texture.height))
        {
            if (fourCC == FOURCC_DXT5)
            {
                decompressDXT5AlphaBlock(src, pixels, x, y, texture.width);
                src += 8;
            }

            decompressColorBlock(src, pixels, x, y, texture.width, colors);
            src += 8;

            x += 4;
            if (x >= static_cast<int>(texture.width))
            {
                x = 0;
                y += 4;
            }
        }

        return texture;
    }

    auto DdsLoader::loadBiowareDDS(std::span<const std::byte> data) -> Result<TextureData>
    {
        if (data.size() < sizeof(BiowareHeader))
        {
            return std::unexpected(Error("Bioware DDS file too small"));
        }

        const auto* header = reinterpret_cast<const BiowareHeader*>(data.data());

        // Validate colors field (3 = DXT1, 4 = DXT5)
        if (header->colors != 3 && header->colors != 4)
        {
            return std::unexpected(
                Error("Invalid Bioware DDS colors field: " + std::to_string(header->colors)));
        }

        TextureData texture;
        texture.width = header->width;
        texture.height = header->height;
        texture.format = TextureFormat::RGBA8;
        texture.pixels.resize(texture.width * texture.height * 4);
        texture.hasAlpha = (header->colors == 4);

        const uint8_t* src = reinterpret_cast<const uint8_t*>(data.data()) + sizeof(BiowareHeader);
        auto* pixels = reinterpret_cast<uint32_t*>(texture.pixels.data());

        // Process blocks exactly like nwnexplorer does
        int x = 0, y = 0;
        int colors = header->colors;

        while (y < static_cast<int>(texture.height))
        {
            if (colors == 4)
            {
                decompressDXT5AlphaBlock(src, pixels, x, y, texture.width);
                src += 8;
            }

            decompressColorBlock(src, pixels, x, y, texture.width, colors);
            src += 8;

            x += 4;
            if (x >= static_cast<int>(texture.width))
            {
                x = 0;
                y += 4;
            }
        }

        return texture;
    }

    void DdsLoader::decode565(uint16_t color, uint8_t& r, uint8_t& g, uint8_t& b)
    {
        r = ddsRound(static_cast<double>((color >> 11) & 0x1F) * 0xFF / 0x1F);
        g = ddsRound(static_cast<double>((color >> 5) & 0x3F) * 0xFF / 0x3F);
        b = ddsRound(static_cast<double>(color & 0x1F) * 0xFF / 0x1F);
    }

    // Decompress DXT5 alpha block - nwnexplorer code
    void DdsLoader::decompressDXT5AlphaBlock(const uint8_t* src, uint32_t* dst, int x, int y,
                                             uint32_t width)
    {
        uint8_t a[8];
        a[0] = src[0];
        a[1] = src[1];

        if (a[0] > a[1])
        {
            a[2] = ddsRound(6.0 / 7 * a[0] + 1.0 / 7 * a[1]);
            a[3] = ddsRound(5.0 / 7 * a[0] + 2.0 / 7 * a[1]);
            a[4] = ddsRound(4.0 / 7 * a[0] + 3.0 / 7 * a[1]);
            a[5] = ddsRound(3.0 / 7 * a[0] + 4.0 / 7 * a[1]);
            a[6] = ddsRound(2.0 / 7 * a[0] + 5.0 / 7 * a[1]);
            a[7] = ddsRound(1.0 / 7 * a[0] + 6.0 / 7 * a[1]);
        }
        else
        {
            a[2] = ddsRound(4.0 / 5 * a[0] + 1.0 / 5 * a[1]);
            a[3] = ddsRound(3.0 / 5 * a[0] + 2.0 / 5 * a[1]);
            a[4] = ddsRound(2.0 / 5 * a[0] + 3.0 / 5 * a[1]);
            a[5] = ddsRound(1.0 / 5 * a[0] + 4.0 / 5 * a[1]);
            a[6] = 0x00;
            a[7] = 0xFF;
        }

        const uint8_t* alphaData = src + 2;
        int bitPos = 0;

        auto getBit = [alphaData](int pos) -> uint8_t
        { return (alphaData[pos / 8] >> (pos % 8)) & 0x01; };
        for (int i = 0; i < 4; i++)
        {
            for (int j = 0; j < 4; j++)
            {
                uint8_t alphaIndex =
                    (getBit(bitPos + 2) << 2) | (getBit(bitPos + 1) << 1) | getBit(bitPos);

                // Set alpha in the pixel (preserve existing RGB, set A)
                uint32_t& pixel = dst[((y + i) * width) + (x + j)];
                pixel = (pixel & 0x00FFFFFF) | (static_cast<uint32_t>(a[alphaIndex]) << 24);

                bitPos += 3;
            }
        }
    }

    // Decompress color block - nwnexplorer
    void DdsLoader::decompressColorBlock(const uint8_t* src, uint32_t* dst, int x, int y,
                                         uint32_t width, int colors)
    {
        struct DdsColor
        {
            uint8_t r, g, b;
        } c[4];

        const auto* pData = reinterpret_cast<const uint16_t*>(src);
        uint16_t word1 = pData[0];
        uint16_t word2 = pData[1];

        bool oneBitTrans;
        if (word1 > word2)
        {
            oneBitTrans = false;
        }
        else
        {
            oneBitTrans = (colors == 3);
        }

        const uint8_t* alphas = oneBitTrans ? reinterpret_cast<const uint8_t*>("\xff\xff\xff\x00")
                                            : reinterpret_cast<const uint8_t*>("\xff\xff\xff\xff");

        c[0].r = ddsRound(static_cast<double>((word1 >> 11) & 0x1F) * 0xFF / 0x1F);
        c[0].g = ddsRound(static_cast<double>((word1 >> 5) & 0x3F) * 0xFF / 0x3F);
        c[0].b = ddsRound(static_cast<double>(word1 & 0x1F) * 0xFF / 0x1F);

        c[1].r = ddsRound(static_cast<double>((word2 >> 11) & 0x1F) * 0xFF / 0x1F);
        c[1].g = ddsRound(static_cast<double>((word2 >> 5) & 0x3F) * 0xFF / 0x3F);
        c[1].b = ddsRound(static_cast<double>(word2 & 0x1F) * 0xFF / 0x1F);

        if (oneBitTrans)
        {
            c[2].r = ddsRound(0.5 * c[0].r + 0.5 * c[1].r);
            c[2].g = ddsRound(0.5 * c[0].g + 0.5 * c[1].g);
            c[2].b = ddsRound(0.5 * c[0].b + 0.5 * c[1].b);
            c[3].r = 0;
            c[3].g = 0;
            c[3].b = 0;
        }
        else
        {
            c[2].r = ddsRound(2.0 / 3 * c[0].r + 1.0 / 3 * c[1].r);
            c[2].g = ddsRound(2.0 / 3 * c[0].g + 1.0 / 3 * c[1].g);
            c[2].b = ddsRound(2.0 / 3 * c[0].b + 1.0 / 3 * c[1].b);
            c[3].r = ddsRound(1.0 / 3 * c[0].r + 2.0 / 3 * c[1].r);
            c[3].g = ddsRound(1.0 / 3 * c[0].g + 2.0 / 3 * c[1].g);
            c[3].b = ddsRound(1.0 / 3 * c[0].b + 2.0 / 3 * c[1].b);
        }

        uint16_t w = pData[2];

        if (colors == 3)
        {
            // DXT1 mode - set alpha from palette
            for (int i = 0; i < 4; i++)
            {
                if (i == 2)
                    w = pData[3];

                for (int j = 0; j < 4; j++)
                {
                    uint8_t colorIndex = w & 0x03;
                    // Store as RGBA (R in low byte for GL_RGBA upload)
                    dst[((y + i) * width) + (x + j)] = c[colorIndex].r |
                        (static_cast<uint32_t>(c[colorIndex].g) << 8) |
                        (static_cast<uint32_t>(c[colorIndex].b) << 16) |
                        (static_cast<uint32_t>(alphas[colorIndex]) << 24);
                    w >>= 2;
                }
            }
        }
        else
        {
            // DXT5 mode - preserve existing alpha
            for (int i = 0; i < 4; i++)
            {
                if (i == 2)
                    w = pData[3];

                for (int j = 0; j < 4; j++)
                {
                    uint8_t colorIndex = w & 0x03;
                    uint32_t& pixel = dst[((y + i) * width) + (x + j)];
                    // Store RGB, preserve alpha
                    pixel = c[colorIndex].r | (static_cast<uint32_t>(c[colorIndex].g) << 8) |
                        (static_cast<uint32_t>(c[colorIndex].b) << 16) | (pixel & 0xFF000000);
                    w >>= 2;
                }
            }
        }
    }

} // namespace borealis::nwn::mdl::internal
