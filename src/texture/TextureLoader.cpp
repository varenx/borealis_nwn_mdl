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
#include <algorithm>
#include <cctype>
#include <fstream>
#include "borealis/nwn/mdl/Texture.hpp"
#include "internal/DdsLoader.hpp"
#include "internal/PltLoader.hpp"
#include "internal/TgaLoader.hpp"

namespace borealis::nwn::mdl
{

    auto TextureLoader::loadFromFile(const std::filesystem::path& path) const -> Result<TextureData>
    {
        auto data = readFile(path);
        if (data.empty())
        {
            return std::unexpected(Error("Failed to read texture file: " + path.string()));
        }

        return loadFromMemory(data);
    }

    auto TextureLoader::loadFromMemory(std::span<const std::byte> data) const -> Result<TextureData>
    {
        TextureFormat format = detectFormat(data);
        return loadFromMemory(data, format);
    }

    auto TextureLoader::loadFromMemory(std::span<const std::byte> data,
                                       TextureFormat formatHint) const -> Result<TextureData>
    {

        if (formatHint == TextureFormat::Unknown)
        {
            formatHint = detectFormat(data);
        }

        switch (formatHint)
        {
        case TextureFormat::TGA:
            {
                internal::TgaLoader loader;
                return loader.load(data);
            }
        case TextureFormat::DDS:
        case TextureFormat::DXT1:
        case TextureFormat::DXT5:
            {
                internal::DdsLoader loader;
                return loader.load(data);
            }
        case TextureFormat::PLT:
            {
                internal::PltLoader loader;
                auto pltResult = loader.load(data);
                if (!pltResult)
                {
                    return std::unexpected(pltResult.error());
                }
                return internal::PltLoader::convertToRGBA(*pltResult, m_PltPaletteSelections);
            }
        default:
            return std::unexpected(Error("Unknown or unsupported texture format"));
        }
    }

    auto TextureLoader::findAndLoad(const std::string& textureName,
                                    const std::filesystem::path& searchPath) const
        -> Result<TextureData>
    {

        static const std::array<std::string, 3> extensions = {".tga", ".dds", ".plt"};

        std::string baseName = textureName;
        if (auto dot = baseName.rfind('.'); dot != std::string::npos)
        {
            baseName = baseName.substr(0, dot);
        }

        for (const auto& ext : extensions)
        {
            std::string targetFilename = baseName + ext;
            std::filesystem::path foundPath = findFileIgnoreCase(searchPath, targetFilename);
            if (!foundPath.empty())
            {
                return loadFromFile(foundPath);
            }
        }

        return std::unexpected(
            Error("Texture not found: " + textureName + " in " + searchPath.string()));
    }

    auto TextureLoader::findAndLoadFromMemory(const std::string& textureName,
                                              const TextureDataMap& rawTextures) const
        -> Result<TextureData>
    {

        static const std::array<std::string, 3> extensions = {".tga", ".dds", ".plt"};
        static constexpr std::array formats = {TextureFormat::TGA, TextureFormat::DDS,
                                               TextureFormat::PLT};

        std::string baseName = textureName;
        if (auto dot = baseName.rfind('.'); dot != std::string::npos)
        {
            baseName = baseName.substr(0, dot);
        }
        std::string lowerBaseName = toLower(baseName);

        // Try each extension
        for (size_t i = 0; i < extensions.size(); ++i)
        {
            std::string key = lowerBaseName + extensions[i];
            if (auto it = rawTextures.find(key); it != rawTextures.end())
            {
                std::span data(it->second.data, it->second.size);
                return loadFromMemory(data, formats[i]);
            }
        }

        // Try without extension (auto-detect format)
        if (const auto it = rawTextures.find(lowerBaseName); it != rawTextures.end())
        {
            std::span data(it->second.data, it->second.size);
            return loadFromMemory(data);
        }

        return std::unexpected(Error("Texture not found in data map: " + textureName));
    }

    bool TextureLoader::existsInMap(const std::string& textureName,
                                    const TextureDataMap& rawTextures)
    {

        return !findNameInMap(textureName, rawTextures).empty();
    }

    std::string TextureLoader::findNameInMap(const std::string& textureName,
                                             const TextureDataMap& rawTextures)
    {

        static const std::array<std::string, 3> extensions = {".dds", ".tga", ".plt"};

        std::string baseName = textureName;
        if (auto dot = baseName.rfind('.'); dot != std::string::npos)
        {
            baseName = baseName.substr(0, dot);
        }
        std::string lowerBaseName = toLower(baseName);

        // Try each extension (DDS first as it's the preferred format)
        for (const auto& ext : extensions)
        {
            std::string key = lowerBaseName + ext;
            if (rawTextures.contains(key))
            {
                return key;
            }
        }

        // Also try without extension
        if (rawTextures.contains(lowerBaseName))
        {
            return lowerBaseName;
        }

        return "";
    }

    Result<PltTextureData> TextureLoader::loadPltFromFile(const std::filesystem::path& path)
    {
        auto data = readFile(path);
        if (data.empty())
        {
            return std::unexpected(Error("Failed to read PLT file: " + path.string()));
        }

        return loadPltFromMemory(data);
    }

    Result<PltTextureData> TextureLoader::loadPltFromMemory(std::span<const std::byte> data)
    {
        internal::PltLoader loader;
        return loader.load(data);
    }

    TextureData TextureLoader::convertPltToRGBA(const PltTextureData& plt,
                                                const std::array<uint8_t, 10>& paletteSelection)
    {

        return internal::PltLoader::convertToRGBA(plt, paletteSelection);
    }

    std::array<std::array<uint32_t, 256>, 10> TextureLoader::getDefaultPalettes()
    {
        return internal::PltLoader::getDefaultPalettes();
    }

    std::vector<std::byte> TextureLoader::readFile(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
        {
            return {};
        }

        auto size = file.tellg();
        file.seekg(0);

        std::vector<std::byte> data(size);
        file.read(reinterpret_cast<char*>(data.data()), size);

        return data;
    }

    TextureFormat TextureLoader::detectFormat(std::span<const std::byte> data)
    {
        if (data.size() < 4)
        {
            return TextureFormat::Unknown;
        }

        // Check standard DDS magic "DDS "
        if (data[0] == std::byte{'D'} && data[1] == std::byte{'D'} && data[2] == std::byte{'S'} &&
            data[3] == std::byte{' '})
        {
            return TextureFormat::DDS;
        }

        // Check PLT signature
        if (data.size() >= 8 && data[0] == std::byte{'P'} && data[1] == std::byte{'L'} &&
            data[2] == std::byte{'T'} && data[3] == std::byte{' '})
        {
            return TextureFormat::PLT;
        }

        // Check for Bioware custom DDS format
        // Header: width, height, colors (3=DXT1, 4=DXT5), reserved1, reserved2
        if (data.size() >= 20)
        {
            const auto* ptr = reinterpret_cast<const uint32_t*>(data.data());
            uint32_t width = ptr[0];
            uint32_t height = ptr[1];
            uint32_t colors = ptr[2];

            // Validate: colors must be 3 or 4, dimensions should be reasonable powers of 2
            if ((colors == 3 || colors == 4) && width > 0 && width <= 4096 &&
                (width & (width - 1)) == 0 && height > 0 && height <= 4096 &&
                (height & (height - 1)) == 0)
            {
                return TextureFormat::DDS;
            }
        }

        // TGA has no magic number - assume TGA as fallback
        return TextureFormat::TGA;
    }

    std::string TextureLoader::toLower(const std::string& str)
    {
        std::string result = str;
        std::ranges::transform(result, result.begin(),
                               [](unsigned char c) { return std::tolower(c); });
        return result;
    }

    std::filesystem::path TextureLoader::findFileIgnoreCase(const std::filesystem::path& dir,
                                                            const std::string& filename)
    {

        std::string lowerFilename = toLower(filename);

        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
        {
            if (entry.is_regular_file())
            {
                std::string entryName = entry.path().filename().string();
                if (toLower(entryName) == lowerFilename)
                {
                    return entry.path();
                }
            }
        }
        return {};
    }

} // namespace borealis::nwn::mdl
