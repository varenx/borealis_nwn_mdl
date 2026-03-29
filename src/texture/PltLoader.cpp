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
#include "internal/PltLoader.hpp"
#include <algorithm>
#include <string_view>

namespace borealis::nwn::mdl::internal
{

    auto PltLoader::load(std::span<const std::byte> data) -> Result<PltTextureData>
    {
        if (data.size() < Header::PACKED_SIZE)
        {
            return std::unexpected(Error("PLT file too small"));
        }

        auto header = Header::fromData(data.data());

        // Verify signature
        if (std::string_view(header.signature, 8) != "PLT V1  ")
        {
            return std::unexpected(Error("Invalid PLT signature"));
        }

        PltTextureData texture;
        texture.width = header.width;
        texture.height = header.height;

        // Each pixel is 2 bytes: palette index (color within palette) and layer index
        size_t pixelCount = texture.width * texture.height;
        size_t expectedSize = Header::PACKED_SIZE + pixelCount * 2;

        if (data.size() < expectedSize)
        {
            return std::unexpected(Error("PLT file truncated"));
        }

        const uint8_t* pixelData =
            reinterpret_cast<const uint8_t*>(data.data()) + Header::PACKED_SIZE;
        texture.pixels.reserve(pixelCount);

        for (size_t i = 0; i < pixelCount; i++)
        {
            PltTextureData::Pixel pixel{};
            pixel.paletteIndex = pixelData[i * 2]; // Color index (0-255)
            pixel.layerIndex = pixelData[i * 2 + 1]; // Layer (0-9)
            texture.pixels.emplace_back(pixel);
        }

        return texture;
    }

    auto PltLoader::convertToRGBA(const PltTextureData& plt,
                                  [[maybe_unused]] const std::array<uint8_t, 10>& paletteSelection)
        -> TextureData
    {

        TextureData texture;
        texture.width = plt.width;
        texture.height = plt.height;
        texture.format = TextureFormat::RGBA8;
        texture.pixels.resize(plt.width * plt.height * 4);
        texture.hasAlpha = true;

        // Get default palettes for fallback
        auto palettes = getDefaultPalettes();

        for (size_t i = 0; i < plt.pixels.size(); i++)
        {
            const auto& pixel = plt.pixels[i];
            uint8_t layer = pixel.layerIndex;
            uint8_t colorIdx = pixel.paletteIndex;

            // Select the appropriate palette based on layer
            // Each layer has 256 colors, and we select one of the 256 rows
            // based on paletteSelection[layer]
            uint32_t color = 0xFFFFFFFF; // Default white

            if (layer < 10)
            {
                // Use the selected row in this layer's palette
                // For now, use a simple gradient based on colorIdx
                color = palettes[layer][colorIdx];
            }

            texture.pixels[i * 4 + 0] = (color >> 0) & 0xFF; // R
            texture.pixels[i * 4 + 1] = (color >> 8) & 0xFF; // G
            texture.pixels[i * 4 + 2] = (color >> 16) & 0xFF; // B
            texture.pixels[i * 4 + 3] = (color >> 24) & 0xFF; // A
        }

        return texture;
    }

    auto PltLoader::getDefaultPalettes() -> std::array<std::array<uint32_t, 256>, 10>
    {
        std::array<std::array<uint32_t, 256>, 10> palettes{};

        // Generate default grayscale palettes for each layer
        // In a real implementation, these would be loaded from palette files
        for (int layer = 0; layer < 10; layer++)
        {
            for (int i = 0; i < 256; i++)
            {
                auto gray = static_cast<uint8_t>(i);
                // Add a slight tint based on layer for visual distinction
                uint8_t r = gray;
                uint8_t g = gray;
                uint8_t b = gray;

                switch (layer)
                {
                case 0: // Skin - warm tint
                    r = std::min(255, gray + 20);
                    b = std::max(0, gray - 10);
                    break;
                case 1: // Hair - slight brown
                    r = std::min(255, gray + 10);
                    g = gray;
                    b = std::max(0, gray - 15);
                    break;
                case 2: // Metal1 - silver
                    r = g = b = gray;
                    break;
                case 3: // Metal2 - gold tint
                    r = std::min(255, gray + 15);
                    g = std::min(255, gray + 5);
                    b = std::max(0, gray - 20);
                    break;
                case 4: // Cloth1 - neutral
                    r = g = b = gray;
                    break;
                case 5: // Cloth2 - neutral
                    r = g = b = gray;
                    break;
                case 6: // Leather1 - brown
                    r = std::min(255, gray + 10);
                    g = gray;
                    b = std::max(0, gray - 20);
                    break;
                case 7: // Leather2 - darker brown
                    r = gray;
                    g = std::max(0, gray - 10);
                    b = std::max(0, gray - 25);
                    break;
                case 8: // Tattoo1
                    r = g = b = gray;
                    break;
                case 9: // Tattoo2
                    r = g = b = gray;
                    break;
                }

                palettes[layer][i] = 0xFF000000 | (b << 16) | (g << 8) | r;
            }
        }

        return palettes;
    }

} // namespace borealis::nwn::mdl::internal
