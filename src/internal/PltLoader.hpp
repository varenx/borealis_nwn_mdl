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

#include <array>
#include <cstring>
#include <span>
#include "borealis/nwn/mdl/Texture.hpp"

namespace borealis::nwn::mdl::internal
{

    class PltLoader
    {
    public:
        static auto load(std::span<const std::byte> data) -> Result<PltTextureData>;

        static auto convertToRGBA(const PltTextureData& plt,
                                  const std::array<uint8_t, 10>& paletteSelection) -> TextureData;

        static auto getDefaultPalettes() -> std::array<std::array<uint32_t, 256>, 10>;

    private:
        struct Header
        {
            char signature[8];
            char unknown[8];
            uint32_t width;
            uint32_t height;

            static constexpr size_t PACKED_SIZE = 24;

            static auto fromData(const std::byte* data) -> Header
            {
                Header h;
                std::memcpy(h.signature, data, 8);
                std::memcpy(h.unknown, data + 8, 8);
                std::memcpy(&h.width, data + 16, 4);
                std::memcpy(&h.height, data + 20, 4);
                return h;
            }
        };
    };

} // namespace borealis::nwn::mdl::internal
