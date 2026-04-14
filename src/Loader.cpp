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
#include "borealis/nwn/mdl/Loader.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include "internal/AsciiParser.hpp"
#include "internal/BinaryParser.hpp"

namespace borealis::nwn::mdl
{

    namespace
    {
        std::string toLower(std::string_view str)
        {
            std::string result(str);
            std::ranges::transform(result, result.begin(),
                                   [](unsigned char c) { return std::tolower(c); });
            return result;
        }

        bool isNullSupermodel(const std::string& name)
        {
            return name.empty() || name == "NULL" || name == "null";
        }

        // Quick parse to extract supermodel name from binary MDL
        std::string getSupermodelNameFromBinary(std::span<const std::byte> data)
        {
            // Binary MDL structure: FileHeader (12 bytes) + ModelHeader
            // ModelHeader has superModelName at offset 64 (after name[64])
            constexpr size_t FILE_HEADER_SIZE = 12;
            constexpr size_t NAME_SIZE = 64;
            constexpr size_t SUPERMODEL_OFFSET = NAME_SIZE; // 64

            if (data.size() < FILE_HEADER_SIZE + SUPERMODEL_OFFSET + NAME_SIZE)
            {
                return "";
            }

            const char* modelHeader = reinterpret_cast<const char*>(data.data()) + FILE_HEADER_SIZE;
            const char* superName = modelHeader + SUPERMODEL_OFFSET;

            return {superName, std::find(superName, superName + NAME_SIZE, '\0')};
        }

        // Quick parse to extract supermodel name from ASCII MDL
        std::string getSupermodelNameFromAscii(std::span<const std::byte> data)
        {
            std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());

            // Look for "setsupermodel" or "supermodel" line
            size_t pos = 0;
            while (pos < text.size())
            {
                // Skip whitespace
                while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])))
                {
                    pos++;
                }

                // Find end of line
                size_t lineEnd = text.find('\n', pos);
                if (lineEnd == std::string_view::npos)
                {
                    lineEnd = text.size();
                }

                std::string_view line = text.substr(pos, lineEnd - pos);

                // Check for setsupermodel or supermodel
                auto findToken = [&line](std::string_view token) -> size_t
                {
                    for (size_t i = 0; i + token.size() <= line.size(); ++i)
                    {
                        bool match = true;
                        for (size_t j = 0; j < token.size() && match; ++j)
                        {
                            if (std::tolower(static_cast<unsigned char>(line[i + j])) !=
                                std::tolower(static_cast<unsigned char>(token[j])))
                            {
                                match = false;
                            }
                        }
                        if (match)
                            return i;
                    }
                    return std::string_view::npos;
                };

                size_t keywordPos = findToken("setsupermodel");
                if (keywordPos != std::string_view::npos)
                {
                    // Parse: setsupermodel <modelname> <supermodelname>
                    size_t tokenStart = keywordPos + 13; // length of "setsupermodel"
                    // Skip whitespace and first token (model name)
                    while (tokenStart < line.size() &&
                           std::isspace(static_cast<unsigned char>(line[tokenStart])))
                    {
                        tokenStart++;
                    }
                    while (tokenStart < line.size() &&
                           !std::isspace(static_cast<unsigned char>(line[tokenStart])))
                    {
                        tokenStart++;
                    }
                    while (tokenStart < line.size() &&
                           std::isspace(static_cast<unsigned char>(line[tokenStart])))
                    {
                        tokenStart++;
                    }
                    // Now at supermodel name
                    size_t tokenEnd = tokenStart;
                    while (tokenEnd < line.size() &&
                           !std::isspace(static_cast<unsigned char>(line[tokenEnd])))
                    {
                        tokenEnd++;
                    }
                    if (tokenEnd > tokenStart)
                    {
                        return std::string(line.substr(tokenStart, tokenEnd - tokenStart));
                    }
                }

                pos = lineEnd + 1;

                // Stop after finding "endmodelgeom" - supermodel should be before geometry
                if (findToken("endmodelgeom") != std::string_view::npos ||
                    findToken("node ") != std::string_view::npos)
                {
                    break;
                }
            }

            return "";
        }
    } // namespace

    // ============================================================================
    // Dependency Resolution
    // ============================================================================

    auto MdlLoader::getSupermodelName(std::span<const std::byte> data) -> Result<std::string>
    {
        if (data.size() < 4)
        {
            return std::unexpected(Error("Data too small to be a valid MDL"));
        }

        std::string superName;
        if (isBinaryFormat(data))
        {
            superName = getSupermodelNameFromBinary(data);
        }
        else
        {
            superName = getSupermodelNameFromAscii(data);
        }

        if (isNullSupermodel(superName))
        {
            return "";
        }

        return superName;
    }

    Result<std::vector<std::string>>
    MdlLoader::getMissingDependencies(std::string_view modelName, const ModelDataMap& rawModels)
    {
        std::vector<std::string> missing;
        std::unordered_set<std::string> checked;
        std::vector<std::string> toCheck;

        std::string lowerName = toLower(modelName);
        toCheck.emplace_back(lowerName);

        while (!toCheck.empty())
        {
            std::string current = std::move(toCheck.back());
            toCheck.pop_back();

            if (checked.contains(current))
            {
                continue; // Already checked (circular reference protection)
            }
            checked.insert(current);

            auto it = rawModels.find(current);
            if (it == rawModels.end())
            {
                // This model is missing (unless it's the initial model, which would be a caller
                // error)
                if (current != lowerName)
                {
                    missing.emplace_back(current);
                }
                else
                {
                    return std::unexpected(Error("Model not found in data map: " + current));
                }
                continue;
            }

            // Get supermodel name
            std::span<const std::byte> data(it->second.data, it->second.size);
            auto superResult = getSupermodelName(data);
            if (!superResult)
            {
                return std::unexpected(superResult.error());
            }

            const std::string& superName = *superResult;
            if (!superName.empty())
            {
                std::string lowerSuper = toLower(superName);
                if (!checked.contains(lowerSuper))
                {
                    toCheck.emplace_back(lowerSuper);
                }
            }
        }

        // Reverse to get dependency order (most ancestral first)
        std::ranges::reverse(missing);
        return missing;
    }

    LoadFromMemoryResult MdlLoader::loadFromMemoryWithDeps(std::string_view modelName,
                                                           const ModelDataMap& rawModels)
    {
        LoadFromMemoryResult result;

        // First check for missing dependencies
        auto missingResult = getMissingDependencies(modelName, rawModels);
        if (!missingResult)
        {
            result.error = missingResult.error();
            return result;
        }

        if (!missingResult->empty())
        {
            result.missingModels = std::move(*missingResult);
            return result;
        }

        // All dependencies present, do the actual load
        auto loadResult = loadFromMemory(modelName, rawModels);
        if (!loadResult)
        {
            result.error = loadResult.error();
            return result;
        }

        result.model = std::move(*loadResult);
        return result;
    }

    auto MdlLoader::loadFromFile(const std::filesystem::path& path) -> Result<Model>
    {
        auto result = loadSingleFromFile(path);
        if (!result)
        {
            return result;
        }

        Model& model = *result;
        std::unordered_set<std::string> loadedModels;
        loadedModels.insert(toLower(model.name));

        loadAndMergeSupermodels(model, model.resourcePath, loadedModels);

        return result;
    }

    auto MdlLoader::loadFromMemory(std::string_view modelName, const ModelDataMap& rawModels)
        -> Result<Model>
    {
        std::string lowerName = toLower(modelName);

        auto it = rawModels.find(lowerName);
        if (it == rawModels.end())
        {
            return std::unexpected(Error("Model not found in data map: " + lowerName));
        }

        std::span<const std::byte> data(it->second.data, it->second.size);
        auto result = loadSingle(data);
        if (!result)
        {
            return result;
        }

        Model& model = *result;
        std::unordered_set<std::string> loadedModels;
        loadedModels.insert(lowerName);

        loadAndMergeSupermodelsFromMemory(model, rawModels, loadedModels);

        return result;
    }

    auto MdlLoader::loadSingle(std::span<const std::byte> data) -> Result<Model>
    {
        return parseData(data, std::filesystem::path{});
    }

    auto MdlLoader::loadSingleFromFile(const std::filesystem::path& path) -> Result<Model>
    {
        auto data = readFile(path);
        if (data.empty())
        {
            return std::unexpected(Error("Failed to read file: " + path.string()));
        }

        std::filesystem::path resourcePath = path.parent_path();
        return parseData(data, resourcePath);
    }

    auto MdlLoader::parseData(std::span<const std::byte> data,
                              const std::filesystem::path& resourcePath) -> Result<Model>
    {
        if (isBinaryFormat(data))
        {
            internal::BinaryMdlParser parser;
            return parser.parse(data, resourcePath);
        }
        else
        {
            std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
            internal::AsciiMdlParser parser;
            return parser.parse(text, resourcePath);
        }
    }

    void MdlLoader::loadAndMergeSupermodels(Model& model, const std::filesystem::path& resourcePath,
                                            std::unordered_set<std::string>& loadedModels)
    {
        if (model.superModelName.empty() || model.superModelName == "NULL" ||
            model.superModelName == "null" || model.superModelName == model.name)
        {
            return;
        }

        std::string lowerSuperName = toLower(model.superModelName);

        if (loadedModels.contains(lowerSuperName))
        {
            return; // Circular reference
        }

        std::filesystem::path superPath = resourcePath / (model.superModelName + ".mdl");
        if (!std::filesystem::exists(superPath))
        {
            superPath = resourcePath / (model.superModelName + ".MDL");
            if (!std::filesystem::exists(superPath))
            {
                return; // Supermodel not found
            }
        }

        auto superResult = loadSingleFromFile(superPath);
        if (!superResult)
        {
            return;
        }

        Model& supermodel = *superResult;
        loadedModels.insert(toLower(supermodel.name));

        loadAndMergeSupermodels(supermodel, resourcePath, loadedModels);

        mergeSupermodel(model, supermodel);
    }

    void MdlLoader::loadAndMergeSupermodelsFromMemory(Model& model, const ModelDataMap& rawModels,
                                                      std::unordered_set<std::string>& loadedModels)
    {
        if (model.superModelName.empty() || model.superModelName == "NULL" ||
            model.superModelName == "null" || model.superModelName == model.name)
        {
            return;
        }

        std::string lowerSuperName = toLower(model.superModelName);

        if (loadedModels.contains(lowerSuperName))
        {
            return; // Circular reference
        }

        auto it = rawModels.find(lowerSuperName);
        if (it == rawModels.end())
        {
            return; // Supermodel not found in data map
        }

        std::span<const std::byte> data(it->second.data, it->second.size);
        auto superResult = loadSingle(data);
        if (!superResult)
        {
            return;
        }

        Model& supermodel = *superResult;
        loadedModels.insert(lowerSuperName);

        loadAndMergeSupermodelsFromMemory(supermodel, rawModels, loadedModels);

        mergeSupermodel(model, supermodel);
    }

    void MdlLoader::mergeSupermodel(Model& derived, Model& supermodel)
    {
        if (supermodel.rootNode && derived.rootNode)
        {
            mergeNodeTrees(derived.rootNode, supermodel.rootNode);
        }
        else if (supermodel.rootNode && !derived.rootNode)
        {
            derived.rootNode = std::move(supermodel.rootNode);
        }

        std::unordered_set<std::string> derivedAnimNames;
        for (const auto& anim : derived.animations)
        {
            derivedAnimNames.insert(anim.name);
        }

        for (auto& superAnim : supermodel.animations)
        {
            if (!derivedAnimNames.contains(superAnim.name))
            {
                derived.animations.emplace_back(std::move(superAnim));
            }
        }
    }

    void MdlLoader::mergeNodeTrees(const std::unique_ptr<Node>& derivedRoot,
                                   const std::unique_ptr<Node>& superRoot)
    {
        std::unordered_map<std::string, Node*> superNodes;
        buildNodeMap(superRoot.get(), superNodes);

        std::unordered_map<std::string, Node*> derivedNodes;
        buildNodeMap(derivedRoot.get(), derivedNodes);

        mergeMissingNodes(derivedRoot.get(), superRoot.get(), derivedNodes);

        mergePartNumbers(derivedRoot.get(), superNodes);
    }

    void MdlLoader::mergePartNumbers(Node* derivedNode,
                                     std::unordered_map<std::string, Node*>& superNodes)
    {
        if (!derivedNode)
            return;

        const std::string& derivedName = derivedNode->base().name;

        auto it = superNodes.find(derivedName);
        if (it != superNodes.end())
        {
            Node* superNode = it->second;
            if (derivedNode->base().partNumber < 0 && superNode->base().partNumber >= 0)
            {
                derivedNode->base().partNumber = superNode->base().partNumber;
            }
        }

        for (auto& child : derivedNode->base().children)
        {
            mergePartNumbers(child.get(), superNodes);
        }
    }

    void MdlLoader::buildNodeMap(Node* node, std::unordered_map<std::string, Node*>& nodeMap)
    {
        if (!node)
            return;

        nodeMap[node->base().name] = node;

        for (auto& child : node->base().children)
        {
            buildNodeMap(child.get(), nodeMap);
        }
    }

    bool MdlLoader::isBinaryFormat(std::span<const std::byte> data)
    {
        if (data.size() < 4)
            return false;

        return data[0] == std::byte{0} && data[1] == std::byte{0} && data[2] == std::byte{0} &&
            data[3] == std::byte{0};
    }

    std::vector<std::byte> MdlLoader::readFile(const std::filesystem::path& path)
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

    namespace
    {
        void copyNodeBase(const NodeBase& src, NodeBase& dst)
        {
            dst.name = src.name;
            dst.partNumber = src.partNumber;
            dst.inheritColor = src.inheritColor;
            dst.controllerKeys = src.controllerKeys;
            dst.controllerData = src.controllerData;
            dst.positionController = src.positionController;
            dst.orientationController = src.orientationController;
            dst.scaleController = src.scaleController;
            dst.position = src.position;
            dst.orientation = src.orientation;
            dst.scale = src.scale;
            // children intentionally not copied — unique_ptr is non-copyable and the
            // caller re-clones the child list recursively.
        }
    } // namespace

    std::unique_ptr<Node> MdlLoader::cloneNode(const Node* source)
    {
        if (!source)
            return nullptr;

        auto cloned = std::make_unique<Node>();
        cloned->type = source->type;

        // Copy the NodeBase for every variant, then copy the variant-specific payload
        // so supermodel-supplied nodes retain their mesh/light/emitter/skin data.
        std::visit(
            [&cloned](const auto& srcNode)
            {
                using T = std::decay_t<decltype(srcNode)>;
                T copy;
                copyNodeBase(srcNode, copy);

                if constexpr (std::is_same_v<T, LightNode>)
                {
                    copy.flareRadius = srcNode.flareRadius;
                    copy.lightPriority = srcNode.lightPriority;
                    copy.ambientOnly = srcNode.ambientOnly;
                    copy.dynamicType = srcNode.dynamicType;
                    copy.affectDynamic = srcNode.affectDynamic;
                    copy.shadow = srcNode.shadow;
                    copy.generateFlare = srcNode.generateFlare;
                    copy.fadingLight = srcNode.fadingLight;
                    copy.flare = srcNode.flare;
                    copy.color = srcNode.color;
                    copy.radius = srcNode.radius;
                    copy.multiplier = srcNode.multiplier;
                }
                else if constexpr (std::is_same_v<T, EmitterNode>)
                {
                    copy.update = srcNode.update;
                    copy.render = srcNode.render;
                    copy.blend = srcNode.blend;
                    copy.texture = srcNode.texture;
                    copy.chunkName = srcNode.chunkName;
                    copy.deadSpace = srcNode.deadSpace;
                    copy.blastRadius = srcNode.blastRadius;
                    copy.blastLength = srcNode.blastLength;
                    copy.xGrid = srcNode.xGrid;
                    copy.yGrid = srcNode.yGrid;
                    copy.spawnType = srcNode.spawnType;
                    copy.twoSidedTex = srcNode.twoSidedTex;
                    copy.loop = srcNode.loop;
                    copy.renderOrder = srcNode.renderOrder;
                    copy.flags = srcNode.flags;
                    copy.birthRate = srcNode.birthRate;
                    copy.lifeExp = srcNode.lifeExp;
                    copy.velocity = srcNode.velocity;
                    copy.randVel = srcNode.randVel;
                    copy.spread = srcNode.spread;
                    copy.particleRot = srcNode.particleRot;
                    copy.mass = srcNode.mass;
                    copy.colorStart = srcNode.colorStart;
                    copy.colorMid = srcNode.colorMid;
                    copy.colorEnd = srcNode.colorEnd;
                    copy.alphaStart = srcNode.alphaStart;
                    copy.alphaMid = srcNode.alphaMid;
                    copy.alphaEnd = srcNode.alphaEnd;
                    copy.sizeStart = srcNode.sizeStart;
                    copy.sizeMid = srcNode.sizeMid;
                    copy.sizeEnd = srcNode.sizeEnd;
                    copy.sizeStartY = srcNode.sizeStartY;
                    copy.sizeMidY = srcNode.sizeMidY;
                    copy.sizeEndY = srcNode.sizeEndY;
                    copy.percentStart = srcNode.percentStart;
                    copy.percentMid = srcNode.percentMid;
                    copy.percentEnd = srcNode.percentEnd;
                    copy.xSize = srcNode.xSize;
                    copy.ySize = srcNode.ySize;
                    copy.fps = srcNode.fps;
                    copy.frameStart = srcNode.frameStart;
                    copy.frameEnd = srcNode.frameEnd;
                    copy.bounceCo = srcNode.bounceCo;
                    copy.grav = srcNode.grav;
                    copy.drag = srcNode.drag;
                    copy.threshold = srcNode.threshold;
                    copy.p2pBezier2 = srcNode.p2pBezier2;
                    copy.p2pBezier3 = srcNode.p2pBezier3;
                    copy.combineTime = srcNode.combineTime;
                    copy.lightningDelay = srcNode.lightningDelay;
                    copy.lightningRadius = srcNode.lightningRadius;
                    copy.lightningScale = srcNode.lightningScale;
                    copy.blurLength = srcNode.blurLength;
                    copy.birthRateController = srcNode.birthRateController;
                    copy.lifeExpController = srcNode.lifeExpController;
                    copy.velocityController = srcNode.velocityController;
                    copy.randVelController = srcNode.randVelController;
                    copy.spreadController = srcNode.spreadController;
                    copy.particleRotController = srcNode.particleRotController;
                    copy.massController = srcNode.massController;
                    copy.colorStartController = srcNode.colorStartController;
                    copy.colorMidController = srcNode.colorMidController;
                    copy.colorEndController = srcNode.colorEndController;
                    copy.alphaStartController = srcNode.alphaStartController;
                    copy.alphaMidController = srcNode.alphaMidController;
                    copy.alphaEndController = srcNode.alphaEndController;
                    copy.sizeStartController = srcNode.sizeStartController;
                    copy.sizeMidController = srcNode.sizeMidController;
                    copy.sizeEndController = srcNode.sizeEndController;
                    copy.xSizeController = srcNode.xSizeController;
                    copy.ySizeController = srcNode.ySizeController;
                    copy.fpsController = srcNode.fpsController;
                    copy.gravController = srcNode.gravController;
                }
                else if constexpr (std::is_same_v<T, ReferenceNode>)
                {
                    copy.refModel = srcNode.refModel;
                    copy.reattachable = srcNode.reattachable;
                }
                else if constexpr (std::is_same_v<T, TriMeshNode>)
                {
                    copy.mesh = srcNode.mesh;
                }
                else if constexpr (std::is_same_v<T, SkinMeshNode>)
                {
                    copy.mesh = srcNode.mesh;
                    copy.weights = srcNode.weights;
                    copy.skinWeights = srcNode.skinWeights;
                    copy.skinBoneRefs = srcNode.skinBoneRefs;
                    copy.boneNodeNumbers = srcNode.boneNodeNumbers;
                    copy.boneNames = srcNode.boneNames;
                    copy.qBoneRefInv = srcNode.qBoneRefInv;
                    copy.tBoneRefInv = srcNode.tBoneRefInv;
                }
                else if constexpr (std::is_same_v<T, AnimMeshNode>)
                {
                    copy.mesh = srcNode.mesh;
                    copy.samplePeriod = srcNode.samplePeriod;
                    copy.animVertices = srcNode.animVertices;
                    copy.animTexCoords = srcNode.animTexCoords;
                    copy.animNormals = srcNode.animNormals;
                    copy.vertexSetCount = srcNode.vertexSetCount;
                    copy.textureSetCount = srcNode.textureSetCount;
                }
                else if constexpr (std::is_same_v<T, DanglyMeshNode>)
                {
                    copy.mesh = srcNode.mesh;
                    copy.constraints = srcNode.constraints;
                    copy.displacement = srcNode.displacement;
                    copy.tightness = srcNode.tightness;
                    copy.period = srcNode.period;
                }
                else if constexpr (std::is_same_v<T, AABBMeshNode>)
                {
                    copy.mesh = srcNode.mesh;
                    // aabbTree is a unique_ptr; we rely on the renderer never depending
                    // on supermodel-sourced collision trees. Leave null.
                }
                // DummyNode and CameraNode have no extra fields.

                cloned->data = std::move(copy);
            },
            source->data);

        for (const auto& child : source->base().children)
        {
            if (auto clonedChild = cloneNode(child.get()))
            {
                cloned->base().children.emplace_back(std::move(clonedChild));
            }
        }

        return cloned;
    }

    void MdlLoader::mergeMissingNodes(Node* derivedNode, Node* superNode,
                                      std::unordered_map<std::string, Node*>& derivedNodes)
    {
        if (!derivedNode || !superNode)
            return;

        for (auto& superChild : superNode->base().children)
        {
            const std::string& childName = superChild->base().name;

            if (!derivedNodes.contains(childName))
            {
                auto cloned = cloneNode(superChild.get());
                if (cloned)
                {
                    buildNodeMap(cloned.get(), derivedNodes);
                    derivedNode->base().children.emplace_back(std::move(cloned));
                }
            }
            else
            {
                Node* derivedMatch = derivedNodes[childName];

                // If BOTH trees have a SkinMeshNode at this name, override the derived
                // skin's geometry and rigging with the supermodel's — but keep the
                // derived's material (textures). Derived models (e.g. c_drggold) carry
                // a "shadow" skin mesh whose `boneindexarray` references partNumbers
                // in the derived's namespace, landing on the wrong nodes after merge
                // (front-leg bones for gold, unresolved for white). The supermodel's
                // skin mesh has the correct rigging for the inherited skeleton; the
                // derived's contribution is just the recoloured textures.
                if (std::holds_alternative<SkinMeshNode>(derivedMatch->data) &&
                    std::holds_alternative<SkinMeshNode>(superChild->data))
                {
                    auto& derivedSkin = std::get<SkinMeshNode>(derivedMatch->data);
                    const auto& superSkin = std::get<SkinMeshNode>(superChild->data);
                    MeshMaterial keepMaterial = derivedSkin.mesh.material;
                    derivedSkin.mesh = superSkin.mesh;
                    derivedSkin.mesh.material = std::move(keepMaterial);
                    derivedSkin.weights = superSkin.weights;
                    derivedSkin.skinWeights = superSkin.skinWeights;
                    derivedSkin.skinBoneRefs = superSkin.skinBoneRefs;
                    derivedSkin.boneNodeNumbers = superSkin.boneNodeNumbers;
                    derivedSkin.boneNames = superSkin.boneNames;
                    derivedSkin.qBoneRefInv = superSkin.qBoneRefInv;
                    derivedSkin.tBoneRefInv = superSkin.tBoneRefInv;
                }

                mergeMissingNodes(derivedMatch, superChild.get(), derivedNodes);
            }
        }
    }

} // namespace borealis::nwn::mdl
