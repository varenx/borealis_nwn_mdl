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
#include "borealis/nwn/mdl/MaterialLoader.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <fstream>
#include <sstream>

namespace borealis::nwn::mdl
{

    namespace
    {
        auto iequals(const std::string_view a, const std::string_view b) -> bool
        {
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); ++i)
            {
                if (std::tolower(static_cast<unsigned char>(a[i])) !=
                    std::tolower(static_cast<unsigned char>(b[i])))
                {
                    return false;
                }
            }
            return true;
        }

        auto trim(std::string_view str) -> std::string_view
        {
            while (!str.empty() && std::isspace(static_cast<unsigned char>(str.front())))
            {
                str.remove_prefix(1);
            }
            while (!str.empty() && std::isspace(static_cast<unsigned char>(str.back())))
            {
                str.remove_suffix(1);
            }
            return str;
        }

        std::vector<std::string_view> tokenize(const std::string_view line)
        {
            std::vector<std::string_view> tokens;
            size_t i = 0;

            while (i < line.size())
            {
                // Skip whitespace
                while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i])))
                {
                    ++i;
                }
                if (i >= line.size())
                    break;

                // Find token end
                const size_t start = i;
                while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i])))
                {
                    ++i;
                }

                tokens.emplace_back(line.substr(start, i - start));
            }

            return tokens;
        }

        auto parseFloat(const std::string_view str) -> float
        {
            float result = 0.0f;
            std::from_chars(str.data(), str.data() + str.size(), result);
            return result;
        }

        auto parseInt(const std::string_view str, const int defaultVal = 0) -> int
        {
            int result = defaultVal;
            std::from_chars(str.data(), str.data() + str.size(), result);
            return result;
        }
    } // namespace

    auto MaterialLoader::toLower(const std::string& str) -> std::string
    {
        std::string result = str;
        std::ranges::transform(result, result.begin(),
                               [](const unsigned char c) { return std::tolower(c); });
        return result;
    }

    auto MaterialLoader::stripExtension(const std::string& filename) -> std::string
    {
        if (const auto pos = filename.rfind('.'); pos != std::string::npos)
        {
            return filename.substr(0, pos);
        }
        return filename;
    }

    auto MaterialLoader::getMtrFilename(const std::string& baseName) -> std::string
    {
        return stripExtension(baseName) + ".mtr";
    }

    auto MaterialLoader::loadMtrFromFile(const std::filesystem::path& path) -> Result<MtrMaterial>
    {
        std::ifstream file(path);
        if (!file)
        {
            return std::unexpected(Error("Failed to open MTR file: " + path.string()));
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        return parseMtr(buffer.str());
    }

    auto MaterialLoader::loadMtrFromMemory(const std::span<const std::byte> data)
        -> Result<MtrMaterial>
    {
        const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
        return parseMtr(text);
    }

    auto MaterialLoader::parseMtr(std::string_view text) -> Result<MtrMaterial>
    {
        MtrMaterial mtr;

        size_t pos = 0;
        while (pos < text.size())
        {
            // Find end of line
            size_t lineEnd = text.find('\n', pos);
            if (lineEnd == std::string_view::npos)
            {
                lineEnd = text.size();
            }

            std::string_view line = trim(text.substr(pos, lineEnd - pos));
            pos = lineEnd + 1;

            // Skip empty lines and comments
            if (line.empty() || line[0] == '#' || line[0] == '/')
            {
                continue;
            }

            auto tokens = tokenize(line);
            if (tokens.empty())
                continue;

            // Parse texture slots (texture0 - texture10)
            if (std::string_view keyword = tokens[0];
                keyword.size() >= 7 && keyword.substr(0, 7) == "texture")
            {
                std::string_view numStr = keyword.substr(7);
                if (int slotNum = parseInt(numStr, -1);
                    slotNum >= 0 && slotNum <= 10 && tokens.size() >= 2)
                {
                    std::string value(tokens[1]);
                    mtr.textures[slotNum] = value;
                }
            }
            else if (iequals(keyword, "renderhint"))
            {
                if (tokens.size() >= 2)
                {
                    if (iequals(tokens[1], "NormalAndSpecMapped"))
                    {
                        mtr.renderHint = RenderHint::NormalAndSpecMapped;
                    }
                    else if (iequals(tokens[1], "NormalTangents"))
                    {
                        mtr.renderHint = RenderHint::NormalTangents;
                    }
                    else
                    {
                        mtr.renderHint = RenderHint::None;
                    }
                }
            }
            else if (iequals(keyword, "customShaderVS") || iequals(keyword, "customshadervs"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.customShaderVS = std::string(tokens[1]);
                }
            }
            else if (iequals(keyword, "customShaderFS") || iequals(keyword, "customshaderfs"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.customShaderFS = std::string(tokens[1]);
                }
            }
            else if (iequals(keyword, "customShaderGS") || iequals(keyword, "customshadergs"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.customShaderGS = std::string(tokens[1]);
                }
            }
            else if (iequals(keyword, "parameter"))
            {
                // Format: parameter <type> <name> <value(s)>
                if (tokens.size() >= 4)
                {
                    ShaderParameter param;
                    std::string_view type = tokens[1];
                    param.name = std::string(tokens[2]);

                    if (iequals(type, "float"))
                    {
                        param.value = parseFloat(tokens[3]);
                    }
                    else if (iequals(type, "int"))
                    {
                        param.value = parseInt(tokens[3]);
                    }
                    else if (iequals(type, "vec4") && tokens.size() >= 7)
                    {
                        glm::vec4 v;
                        v.x = parseFloat(tokens[3]);
                        v.y = parseFloat(tokens[4]);
                        v.z = parseFloat(tokens[5]);
                        v.w = parseFloat(tokens[6]);
                        param.value = v;
                    }

                    mtr.parameters.emplace_back(std::move(param));
                }
            }
            else if (iequals(keyword, "transparency"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.transparency = tokens[1] == "1" || iequals(tokens[1], "true");
                }
            }
            else if (iequals(keyword, "twosided"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.twoSided = tokens[1] == "1" || iequals(tokens[1], "true");
                }
            }
            else if (iequals(keyword, "sample_framebuffer"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.sampleFramebuffer = parseInt(tokens[1]);
                }
            }
            // volumetric
            else if (iequals(keyword, "volumetric"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.volumetric = tokens[1] == "1" || iequals(tokens[1], "true");
                }
            }
            // bitmap (legacy)
            else if (iequals(keyword, "bitmap"))
            {
                if (tokens.size() >= 2)
                {
                    mtr.bitmap = std::string(tokens[1]);
                }
            }
        }

        return mtr;
    }

    auto MaterialLoader::findTexture(const std::string& baseName,
                                     const std::filesystem::path& searchPath) -> std::string
    {
        if (baseName.empty())
            return "";

        const std::string base = stripExtension(baseName);
        std::string lowerBase = toLower(base);

        // Check DDS first
        std::filesystem::path ddsPath = searchPath / (base + ".dds");
        if (std::filesystem::exists(ddsPath))
        {
            return base + ".dds";
        }
        // Try uppercase
        ddsPath = searchPath / (base + ".DDS");
        if (std::filesystem::exists(ddsPath))
        {
            return base + ".DDS";
        }

        // Check TGA
        std::filesystem::path tgaPath = searchPath / (base + ".tga");
        if (std::filesystem::exists(tgaPath))
        {
            return base + ".tga";
        }
        // Try uppercase
        tgaPath = searchPath / (base + ".TGA");
        if (std::filesystem::exists(tgaPath))
        {
            return base + ".TGA";
        }

        // Not found, return base name (let texture loader handle it)
        return baseName;
    }

    auto MaterialLoader::findTextureFromMemory(const std::string& baseName,
                                               const ResourceExistsCallback& resourceExists)
        -> std::string
    {
        if (baseName.empty() || !resourceExists)
            return "";

        const std::string base = stripExtension(baseName);
        const std::string lowerBase = toLower(base);

        // Check DDS first
        if (resourceExists(lowerBase + ".dds"))
        {
            return lowerBase + ".dds";
        }

        // Check TGA
        if (resourceExists(lowerBase + ".tga"))
        {
            return lowerBase + ".tga";
        }

        // Not found, return base name
        return baseName;
    }

    auto MaterialLoader::findTextureInMap(const std::string& baseName,
                                          const TextureDataMap& rawTextures) -> std::string
    {
        using namespace std::literals::string_literals;
        if (baseName.empty())
            return ""s;

        std::string base = stripExtension(baseName);
        std::string lowerBase = toLower(base);

        // Check DDS first
        if (std::string ddsName = lowerBase + ".dds"s; rawTextures.contains(ddsName))
        {
            return ddsName;
        }

        // Check TGA
        std::string tgaName = lowerBase + ".tga";
        if (rawTextures.contains(tgaName))
        {
            return tgaName;
        }

        // Check PLT
        std::string pltName = lowerBase + ".plt";
        if (rawTextures.contains(pltName))
        {
            return pltName;
        }

        // Not found
        return "";
    }

    auto MaterialLoader::textureExistsInMap(const std::string& baseName,
                                            const TextureDataMap& rawTextures) -> bool
    {
        return !findTextureInMap(baseName, rawTextures).empty();
    }

    void MaterialLoader::applyMtrToResolved(const MtrMaterial& mtr, ResolvedMaterial& resolved,
                                            const std::filesystem::path& searchPath)
    {
        // Copy render settings
        resolved.renderHint = mtr.renderHint;
        resolved.transparency = mtr.transparency;
        resolved.twoSided = mtr.twoSided;
        resolved.parameters = mtr.parameters;

        // Resolve each texture slot
        for (size_t i = 0; i < mtr.textures.size(); ++i)
        {
            const std::string& texName = mtr.textures[i];
            if (!texName.empty() && texName != "null")
            {
                resolved.textureNames[i] = findTexture(texName, searchPath);
                resolved.hasTexture[i] = true;
            }
        }

        // Set convenience flags
        resolved.hasNormalMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Normal)];
        resolved.hasSpecularMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Specular)];
        resolved.hasRoughnessMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Roughness)];
        resolved.hasHeightMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Height)];
        resolved.hasIlluminationMap =
            resolved.hasTexture[static_cast<size_t>(TextureSlot::Illumination)];
    }

    void MaterialLoader::applyMtrToResolvedFromMemory(const MtrMaterial& mtr,
                                                      ResolvedMaterial& resolved,
                                                      const ResourceExistsCallback& resourceExists)
    {
        // Copy render settings
        resolved.renderHint = mtr.renderHint;
        resolved.transparency = mtr.transparency;
        resolved.twoSided = mtr.twoSided;
        resolved.parameters = mtr.parameters;

        // Resolve each texture slot
        for (size_t i = 0; i < mtr.textures.size(); ++i)
        {
            const std::string& texName = mtr.textures[i];
            if (!texName.empty() && texName != "null")
            {
                resolved.textureNames[i] = findTextureFromMemory(texName, resourceExists);
                resolved.hasTexture[i] = !resolved.textureNames[i].empty();
            }
        }

        // Set convenience flags
        resolved.hasNormalMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Normal)];
        resolved.hasSpecularMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Specular)];
        resolved.hasRoughnessMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Roughness)];
        resolved.hasHeightMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Height)];
        resolved.hasIlluminationMap =
            resolved.hasTexture[static_cast<size_t>(TextureSlot::Illumination)];
    }

    auto MaterialLoader::resolveMaterial(const std::string& materialName,
                                         const std::string& diffuseTexture,
                                         const std::filesystem::path& searchPath)
        -> Result<ResolvedMaterial>
    {
        ResolvedMaterial resolved;
        resolved.sourceMaterialName = materialName.empty() ? diffuseTexture : materialName;

        // Determine which MTR file to look for
        std::string mtrBase = materialName.empty() ? diffuseTexture : materialName;
        if (mtrBase.empty())
        {
            // No material or texture specified
            return resolved;
        }

        std::string mtrFilename = getMtrFilename(mtrBase);

        // Try to find and load MTR file
        std::filesystem::path mtrPath = searchPath / mtrFilename;
        bool hasMtr = false;

        if (std::filesystem::exists(mtrPath))
        {
            if (auto mtrResult = loadMtrFromFile(mtrPath))
            {
                resolved.sourceMtrFile = mtrFilename;
                applyMtrToResolved(*mtrResult, resolved, searchPath);
                hasMtr = true;

                // If MTR didn't specify texture0, but we have a diffuse texture, use it
                if (!resolved.hasTexture[0] && !diffuseTexture.empty())
                {
                    resolved.textureNames[0] = findTexture(diffuseTexture, searchPath);
                    resolved.hasTexture[0] = true;
                }
            }
        }

        // If no MTR or no MTR specified diffuse, resolve diffuse texture with fallback
        if (!hasMtr || !resolved.hasTexture[0])
        {
            if (!diffuseTexture.empty())
            {
                resolved.textureNames[0] = findTexture(diffuseTexture, searchPath);
                resolved.hasTexture[0] = !resolved.textureNames[0].empty();
            }
        }

        return resolved;
    }

    auto MaterialLoader::resolveMaterialFromMemory(const std::string& materialName,
                                                   const std::string& diffuseTexture,
                                                   const MaterialDataMap& rawMaterials,
                                                   const ResourceExistsCallback& resourceExists)
        -> Result<ResolvedMaterial>
    {
        ResolvedMaterial resolved;
        resolved.sourceMaterialName = materialName.empty() ? diffuseTexture : materialName;

        // Determine which MTR file to look for
        std::string mtrBase = materialName.empty() ? diffuseTexture : materialName;
        if (mtrBase.empty())
        {
            return resolved;
        }

        std::string mtrFilename = toLower(getMtrFilename(mtrBase));

        // Try to find and load MTR from raw data
        bool hasMtr = false;
        auto it = rawMaterials.find(mtrFilename);
        if (it != rawMaterials.end())
        {
            std::span data(it->second.data, it->second.size);
            if (auto mtrResult = loadMtrFromMemory(data))
            {
                resolved.sourceMtrFile = mtrFilename;
                applyMtrToResolvedFromMemory(*mtrResult, resolved, resourceExists);
                hasMtr = true;

                // If MTR didn't specify texture0, but we have a diffuse texture, use it
                if (!resolved.hasTexture[0] && !diffuseTexture.empty())
                {
                    resolved.textureNames[0] =
                        findTextureFromMemory(diffuseTexture, resourceExists);
                    resolved.hasTexture[0] = !resolved.textureNames[0].empty();
                }
            }
        }

        // If no MTR, resolve diffuse texture with fallback
        if (!hasMtr)
        {
            if (!diffuseTexture.empty())
            {
                resolved.textureNames[0] = findTextureFromMemory(diffuseTexture, resourceExists);
                resolved.hasTexture[0] = !resolved.textureNames[0].empty();
            }
        }

        return resolved;
    }

    std::vector<std::string> MaterialLoader::getMtrTextureDependencies(const MtrMaterial& mtr)
    {
        std::vector<std::string> textures;

        // Collect all texture references from the MTR
        for (const auto& texName : mtr.textures)
        {
            if (!texName.empty() && texName != "null")
            {
                std::string base = toLower(stripExtension(texName));
                // Avoid duplicates
                bool found = false;
                for (const auto& existing : textures)
                {
                    if (existing == base)
                    {
                        found = true;
                        break;
                    }
                }
                if (!found)
                {
                    textures.emplace_back(base);
                }
            }
        }

        // Also check legacy bitmap field
        if (!mtr.bitmap.empty() && mtr.bitmap != "null")
        {
            std::string base = toLower(stripExtension(mtr.bitmap));
            bool found = false;
            for (const auto& existing : textures)
            {
                if (existing == base)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                textures.emplace_back(base);
            }
        }

        return textures;
    }

    auto MaterialLoader::getMtrTextureDependencies(std::span<const std::byte> mtrData)
        -> Result<std::vector<std::string>>
    {
        auto mtrResult = loadMtrFromMemory(mtrData);
        if (!mtrResult)
        {
            return std::unexpected(mtrResult.error());
        }
        return getMtrTextureDependencies(*mtrResult);
    }

    void MaterialLoader::applyMtrToResolvedWithDeps(const MtrMaterial& mtr,
                                                    ResolvedMaterial& resolved,
                                                    const TextureDataMap& rawTextures,
                                                    std::vector<std::string>& missingTextures)
    {
        // Copy render settings
        resolved.renderHint = mtr.renderHint;
        resolved.transparency = mtr.transparency;
        resolved.twoSided = mtr.twoSided;
        resolved.parameters = mtr.parameters;

        // Resolve each texture slot
        for (size_t i = 0; i < mtr.textures.size(); ++i)
        {
            const std::string& texName = mtr.textures[i];
            if (!texName.empty() && texName != "null")
            {
                std::string base = toLower(stripExtension(texName));
                std::string found = findTextureInMap(base, rawTextures);
                if (!found.empty())
                {
                    resolved.textureNames[i] = found;
                    resolved.hasTexture[i] = true;
                }
                else
                {
                    // Texture is missing - record it
                    bool alreadyMissing = false;
                    for (const auto& m : missingTextures)
                    {
                        if (m == base)
                        {
                            alreadyMissing = true;
                            break;
                        }
                    }
                    if (!alreadyMissing)
                    {
                        missingTextures.emplace_back(base);
                    }
                }
            }
        }

        // Set convenience flags
        resolved.hasNormalMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Normal)];
        resolved.hasSpecularMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Specular)];
        resolved.hasRoughnessMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Roughness)];
        resolved.hasHeightMap = resolved.hasTexture[static_cast<size_t>(TextureSlot::Height)];
        resolved.hasIlluminationMap =
            resolved.hasTexture[static_cast<size_t>(TextureSlot::Illumination)];
    }

    auto MaterialLoader::getMissingDependencies(const std::string& materialName,
                                                const std::string& diffuseTexture,
                                                const MaterialDataMap& rawMaterials,
                                                const TextureDataMap& rawTextures)
        -> MaterialLoadResult
    {
        MaterialLoadResult result;

        // Determine which MTR file to look for
        std::string mtrBase = materialName.empty() ? diffuseTexture : materialName;
        if (mtrBase.empty())
        {
            // No material or texture specified - nothing to resolve
            result.material = ResolvedMaterial{};
            return result;
        }

        std::string mtrFilename = toLower(getMtrFilename(mtrBase));

        // Check if MTR file exists
        auto mtrIt = rawMaterials.find(mtrFilename);
        if (mtrIt != rawMaterials.end())
        {
            // Parse MTR and get texture dependencies
            std::span mtrData(mtrIt->second.data, mtrIt->second.size);
            if (auto mtrResult = loadMtrFromMemory(mtrData))
            {
                // Get texture dependencies from MTR
                for (auto texDeps = getMtrTextureDependencies(*mtrResult);
                     const auto& texBase : texDeps)
                {
                    if (!textureExistsInMap(texBase, rawTextures))
                    {
                        result.missingTextures.emplace_back(texBase);
                    }
                }
            }
            else
            {
                result.error = mtrResult.error();
                return result;
            }
        }
        else
        {
            // MTR file doesn't exist, check if we should report it as missing
            // Only report as missing if we're looking for a specific material name
            // (not just falling back to diffuse texture)
            if (!materialName.empty())
            {
                result.missingMtrFiles.emplace_back(mtrFilename);
            }

            // Still need to check for diffuse texture
            if (!diffuseTexture.empty())
            {
                std::string diffuseBase = toLower(stripExtension(diffuseTexture));
                if (!textureExistsInMap(diffuseBase, rawTextures))
                {
                    result.missingTextures.emplace_back(diffuseBase);
                }
            }
        }

        return result;
    }

    auto MaterialLoader::resolveMaterialWithDeps(const std::string& materialName,
                                                 const std::string& diffuseTexture,
                                                 const MaterialDataMap& rawMaterials,
                                                 const TextureDataMap& rawTextures)
        -> MaterialLoadResult
    {
        MaterialLoadResult result;
        ResolvedMaterial resolved;
        resolved.sourceMaterialName = materialName.empty() ? diffuseTexture : materialName;

        // Determine which MTR file to look for
        std::string mtrBase = materialName.empty() ? diffuseTexture : materialName;
        if (mtrBase.empty())
        {
            result.material = resolved;
            return result;
        }

        std::string mtrFilename = toLower(getMtrFilename(mtrBase));

        // Try to find and load MTR from raw data
        auto mtrIt = rawMaterials.find(mtrFilename);
        if (mtrIt != rawMaterials.end())
        {
            std::span<const std::byte> mtrData(mtrIt->second.data, mtrIt->second.size);
            if (auto mtrResult = loadMtrFromMemory(mtrData))
            {
                resolved.sourceMtrFile = mtrFilename;
                applyMtrToResolvedWithDeps(*mtrResult, resolved, rawTextures,
                                           result.missingTextures);

                // If MTR didn't specify texture0, but we have a diffuse texture, use it
                if (!resolved.hasTexture[0] && !diffuseTexture.empty())
                {
                    std::string diffuseBase = toLower(stripExtension(diffuseTexture));
                    std::string found = findTextureInMap(diffuseBase, rawTextures);
                    if (!found.empty())
                    {
                        resolved.textureNames[0] = found;
                        resolved.hasTexture[0] = true;
                    }
                    else
                    {
                        // Check if already in missing list
                        bool alreadyMissing = false;
                        for (const auto& m : result.missingTextures)
                        {
                            if (m == diffuseBase)
                            {
                                alreadyMissing = true;
                                break;
                            }
                        }
                        if (!alreadyMissing)
                        {
                            result.missingTextures.emplace_back(diffuseBase);
                        }
                    }
                }
            }
            else
            {
                result.error = mtrResult.error();
                return result;
            }
        }
        else
        {
            // No MTR file - check if materialName was specified (might want to load it later)
            if (!materialName.empty())
            {
                // The MTR might be needed but isn't loaded yet
                result.missingMtrFiles.emplace_back(mtrFilename);
            }

            // Resolve diffuse texture directly
            if (!diffuseTexture.empty())
            {
                std::string diffuseBase = toLower(stripExtension(diffuseTexture));
                std::string found = findTextureInMap(diffuseBase, rawTextures);
                if (!found.empty())
                {
                    resolved.textureNames[0] = found;
                    resolved.hasTexture[0] = true;
                }
                else
                {
                    result.missingTextures.emplace_back(diffuseBase);
                }
            }
        }

        result.material = std::move(resolved);

        return result;
    }

} // namespace borealis::nwn::mdl
