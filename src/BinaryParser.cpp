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
#include "internal/BinaryParser.hpp"

#include <algorithm>
#include <cstdio>

namespace borealis::nwn::mdl::internal
{

    namespace
    {
        auto safeString(const char* str, size_t maxLen) -> std::string
        {
            return {str, std::find(str, str + maxLen, '\0')};
        }
    } // namespace

    auto BinaryMdlParser::parse(std::span<const std::byte> data,
                                const std::filesystem::path& resourcePath) -> Result<Model>
    {
        if (data.size() < sizeof(FileHeader) + sizeof(ModelHeader))
        {
            return std::unexpected(Error("File too small to be a valid MDL"));
        }

        const auto* fileHeader = reinterpret_cast<const FileHeader*>(data.data());

        if (fileHeader->zero != 0)
        {
            return std::unexpected(Error("Not a binary MDL file (first bytes not zero)"));
        }

        m_ModelData = data.data() + sizeof(FileHeader);
        m_ModelDataSize = fileHeader->rawDataOffset;

        size_t rawDataStart = sizeof(FileHeader) + fileHeader->rawDataOffset;
        if (rawDataStart + fileHeader->rawDataSize > data.size())
        {
            return std::unexpected(Error("Invalid raw data offset/size"));
        }
        m_RawData = data.data() + rawDataStart;
        m_RawDataSize = fileHeader->rawDataSize;

        const auto* modelHeader = reinterpret_cast<const ModelHeader*>(m_ModelData);

        Model model;
        model.resourcePath = resourcePath;
        parseModelHeader(*modelHeader, model);

        if (modelHeader->geometryOffset != 0)
        {
            model.rootNode = parseNode(modelHeader->geometryOffset);
        }

        auto animPtrs = readArray<uint32_t>(modelHeader->animations);
        for (uint32_t animOffset : animPtrs)
        {
            if (animOffset != 0)
            {
                model.animations.emplace_back(parseAnimation(animOffset));
            }
        }

        // Stamp each animation with the owning model's animationScale so
        // supermodel-inherited animations retain their authored scale after merge.
        for (auto& anim : model.animations)
        {
            anim.animationScale = model.animationScale;
        }

        // Resolve every skin mesh's bone partNumbers to node names against this
        // model's own hierarchy, BEFORE any supermodel merge. Node names are stable
        // across the merge; partNumbers are not — two models can reuse the same
        // number for different nodes, and the renderer would otherwise rig cloned
        // supermodel skins to whichever collision winner lands in the merged tree.
        if (model.rootNode)
        {
            std::unordered_map<int, std::string> partNumToName;
            auto collect = [&](this auto& self, const Node* node) -> void
            {
                if (!node) return;
                const auto& base = node->base();
                if (base.partNumber >= 0)
                {
                    partNumToName[base.partNumber] = base.name;
                }
                for (const auto& child : base.children) self(child.get());
            };
            collect(model.rootNode.get());

            auto resolve = [&](this auto& self, Node* node) -> void
            {
                if (!node) return;
                if (auto* skin = std::get_if<SkinMeshNode>(&node->data))
                {
                    for (size_t i = 0; i < skin->boneNodeNumbers.size(); ++i)
                    {
                        int16_t p = skin->boneNodeNumbers[i];
                        if (p >= 0)
                        {
                            auto it = partNumToName.find(p);
                            if (it != partNumToName.end())
                            {
                                skin->boneNames[i] = it->second;
                            }
                        }
                    }
                }
                for (auto& child : node->base().children) self(child.get());
            };
            resolve(model.rootNode.get());
        }

        return model;
    }

    void BinaryMdlParser::parseModelHeader(const ModelHeader& header, Model& model)
    {
        model.name = safeString(header.name, sizeof(header.name));
        model.superModelName = safeString(header.superModelName, sizeof(header.superModelName));

        model.classification = static_cast<ModelClassification>(header.classification);
        model.fog = header.fog != 0;
        model.animationScale = header.animationScale;

        model.boundingBoxMin = glm::vec3(header.boundMin.x, header.boundMin.y, header.boundMin.z);
        model.boundingBoxMax = glm::vec3(header.boundMax.x, header.boundMax.y, header.boundMax.z);
        model.radius = header.radius;
    }

    auto BinaryMdlParser::parseAnimation(uint32_t offset) -> Animation
    {
        const auto* header = resolveModelPtr<AnimationHeader>(offset);
        Animation anim;

        anim.name = safeString(header->name, sizeof(header->name));
        anim.length = header->length;
        anim.transitionTime = header->transitionTime;
        anim.animRoot = safeString(header->animRoot, sizeof(header->animRoot));

        auto events = readArray<AnimationEvent>(header->events);
        for (const auto& evt : events)
        {
            mdl::AnimationEvent animEvent;
            animEvent.time = evt.time;
            animEvent.name = safeString(evt.name, sizeof(evt.name));
            anim.events.emplace_back(std::move(animEvent));
        }

        if (header->geometryOffset != 0)
        {
            anim.rootNode = parseNode(header->geometryOffset);
        }

        return anim;
    }

    auto BinaryMdlParser::parseNode(uint32_t offset) -> std::unique_ptr<Node>
    {
        const auto* header = resolveModelPtr<NodeHeader>(offset);
        if (!header)
            return nullptr;

        NodeType type = nodeTypeFromFlags(header->flags);

        std::unique_ptr<Node> node;

        switch (type)
        {
        case NodeType::Light:
            node = parseLightNode(offset);
            break;
        case NodeType::Emitter:
            node = parseEmitterNode(offset);
            break;
        case NodeType::Camera:
            node = parseCameraNode(offset);
            break;
        case NodeType::Reference:
            node = parseReferenceNode(offset);
            break;
        case NodeType::AABBMesh:
            node = parseAABBMeshNode(offset);
            break;
        case NodeType::DanglyMesh:
            node = parseDanglyMeshNode(offset);
            break;
        case NodeType::AnimMesh:
            node = parseAnimMeshNode(offset);
            break;
        case NodeType::SkinMesh:
            node = parseSkinMeshNode(offset);
            break;
        case NodeType::TriMesh:
            node = parseTriMeshNode(offset);
            break;
        case NodeType::Dummy:
        default:
            node = parseDummyNode(offset);
            break;
        }

        if (node)
        {
            node->type = type;
            parseChildren(*header, node->base());
        }

        return node;
    }

    void BinaryMdlParser::parseNodeHeader(const NodeHeader& header, NodeBase& node) const
    {
        node.name = safeString(header.name, sizeof(header.name));
        node.partNumber = header.partNumber;
        node.inheritColor = header.inheritColor;

        parseControllers(header, node);
    }

    void BinaryMdlParser::parseControllers(const NodeHeader& header, NodeBase& node) const
    {
        auto keys = readArray<ControllerKeyData>(header.controllerKeys);
        auto data = readArray<float>(header.controllerData);

        node.controllerData.assign(data.begin(), data.end());

        for (const auto& key : keys)
        {
            ControllerKey ck;
            ck.type = static_cast<ControllerType>(key.type);
            ck.rowCount = key.rows;
            ck.keyOffset = key.keyOffset;
            ck.dataOffset = key.dataOffset;
            ck.columnCount = key.columns;
            ck.isBezier = key.columns > 0x10;
            node.controllerKeys.emplace_back(ck);

            if (key.rows == 1 && key.dataOffset >= 0 &&
                static_cast<size_t>(key.dataOffset) < data.size())
            {

                const float* values = &data[key.dataOffset];

                switch (static_cast<ControllerType>(key.type))
                {
                case ControllerType::Position:
                    if (key.dataOffset + 3 <= static_cast<int16_t>(data.size()))
                    {
                        node.position = glm::vec3(values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::Orientation:
                    if (key.dataOffset + 4 <= static_cast<int16_t>(data.size()))
                    {
                        node.orientation = glm::quat(values[3], values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::Scale:
                    if (key.dataOffset + 1 <= static_cast<int16_t>(data.size()))
                    {
                        node.scale = values[0];
                    }
                    break;
                default:
                    break;
                }
            }

            if (key.rows > 1)
            {
                const float* times = (key.keyOffset >= 0 &&
                                      static_cast<size_t>(key.keyOffset + key.rows) <= data.size())
                    ? &data[key.keyOffset]
                    : nullptr;
                const float* values = (key.dataOffset >= 0) ? &data[key.dataOffset] : nullptr;

                if (!times || !values)
                    continue;

                const bool isBezier = key.columns > 0x10;
                const int actualColumns = isBezier ? key.columns - 0x10 : key.columns;
                // Bezier keys span 3 * actualColumns floats: value, inTangent,
                // outTangent. Linear keys span actualColumns.
                const int stride = isBezier ? actualColumns * 3 : actualColumns;

                switch (static_cast<ControllerType>(key.type))
                {
                case ControllerType::Position:
                    if (actualColumns >= 3)
                    {
                        PositionController pc;
                        pc.isBezier = isBezier;
                        for (int i = 0; i < key.rows; i++)
                        {
                            const float* row = values + i * stride;
                            PositionKeyframe kf;
                            kf.time = times[i];
                            kf.value = glm::vec3(row[0], row[1], row[2]);
                            if (isBezier)
                            {
                                kf.inTangent = glm::vec3(row[actualColumns + 0],
                                                         row[actualColumns + 1],
                                                         row[actualColumns + 2]);
                                kf.outTangent = glm::vec3(row[2 * actualColumns + 0],
                                                          row[2 * actualColumns + 1],
                                                          row[2 * actualColumns + 2]);
                            }
                            pc.keyframes.emplace_back(kf);
                        }
                        node.positionController = std::move(pc);
                    }
                    break;
                case ControllerType::Orientation:
                    if (actualColumns >= 4)
                    {
                        OrientationController oc;
                        for (int i = 0; i < key.rows; i++)
                        {
                            const float* row = values + i * stride;
                            OrientationKeyframe kf;
                            kf.time = times[i];
                            kf.value = glm::quat(row[3], row[0], row[1], row[2]);
                            if (isBezier)
                            {
                                kf.inTangent = glm::quat(row[actualColumns + 3],
                                                         row[actualColumns + 0],
                                                         row[actualColumns + 1],
                                                         row[actualColumns + 2]);
                                kf.outTangent = glm::quat(row[2 * actualColumns + 3],
                                                          row[2 * actualColumns + 0],
                                                          row[2 * actualColumns + 1],
                                                          row[2 * actualColumns + 2]);
                            }
                            oc.keyframes.emplace_back(kf);
                        }
                        node.orientationController = std::move(oc);
                    }
                    break;
                case ControllerType::Scale:
                    if (actualColumns >= 1)
                    {
                        ScaleController sc;
                        sc.isBezier = isBezier;
                        for (int i = 0; i < key.rows; i++)
                        {
                            const float* row = values + i * stride;
                            ScaleKeyframe kf;
                            kf.time = times[i];
                            kf.value = row[0];
                            if (isBezier)
                            {
                                kf.inTangent = row[actualColumns];
                                kf.outTangent = row[2 * actualColumns];
                            }
                            sc.keyframes.emplace_back(kf);
                        }
                        node.scaleController = std::move(sc);
                    }
                    break;
                default:
                    break;
                }
            }
        }
    }

    void BinaryMdlParser::parseChildren(const NodeHeader& header, NodeBase& node)
    {
        for (const auto childOffsets = readArray<uint32_t>(header.children);
             uint32_t childOffset : childOffsets)
        {
            if (childOffset != 0)
            {
                if (auto child = parseNode(childOffset))
                {
                    node.children.emplace_back(std::move(child));
                }
            }
        }
    }

    auto BinaryMdlParser::parseDummyNode(uint32_t offset) const -> std::unique_ptr<Node>
    {
        const auto* header = resolveModelPtr<NodeHeader>(offset);
        auto node = std::make_unique<Node>();
        node->data = DummyNode{};
        parseNodeHeader(*header, std::get<DummyNode>(node->data));
        return node;
    }

    auto BinaryMdlParser::parseLightNode(uint32_t offset) const -> std::unique_ptr<Node>
    {
        const auto* header = resolveModelPtr<LightNodeData>(offset);
        auto node = std::make_unique<Node>();
        LightNode lightNode;

        parseNodeHeader(*header, lightNode);

        lightNode.flareRadius = header->flareRadius;
        lightNode.lightPriority = header->lightPriority;
        lightNode.ambientOnly = header->ambientOnly != 0;
        lightNode.dynamicType = header->dynamicType;
        lightNode.affectDynamic = header->affectDynamic != 0;
        lightNode.shadow = header->shadow != 0;
        lightNode.generateFlare = header->generateFlare != 0;
        lightNode.fadingLight = header->fadingLight != 0;

        auto flareSizes = readArray<float>(header->flareSizes);
        auto flarePositions = readArray<float>(header->flarePositions);
        auto flareColorShifts = readArray<Vec3>(header->flareColorShifts);
        auto textureNameOffsets = readArray<uint32_t>(header->textureNames);

        lightNode.flare.sizes.assign(flareSizes.begin(), flareSizes.end());
        lightNode.flare.positions.assign(flarePositions.begin(), flarePositions.end());

        for (const auto& cs : flareColorShifts)
        {
            lightNode.flare.colorShifts.emplace_back(cs.x, cs.y, cs.z);
        }

        for (uint32_t nameOffset : textureNameOffsets)
        {
            if (nameOffset != 0)
            {
                if (const char* name = resolveModelPtr<char>(nameOffset))
                {
                    lightNode.flare.textureNames.emplace_back(name);
                }
            }
        }

        // Extract light-specific controller values (color, radius, multiplier)
        parseLightControllers(reinterpret_cast<const NodeHeader&>(*header), lightNode);

        node->data = std::move(lightNode);
        return node;
    }

    void BinaryMdlParser::parseLightControllers(const NodeHeader& header, LightNode& light) const
    {
        auto keys = readArray<ControllerKeyData>(header.controllerKeys);
        auto data = readArray<float>(header.controllerData);

        // Debug: Log all controllers found for this light (set to true for verbose output)
        [[maybe_unused]] bool debugLog = false;

        for (const auto& key : keys)
        {
            if (key.rows >= 1 && key.dataOffset >= 0 &&
                static_cast<size_t>(key.dataOffset) < data.size())
            {

                const float* values = &data[key.dataOffset];

                switch (static_cast<ControllerType>(key.type))
                {
                case ControllerType::Color:
                    if (key.dataOffset + 3 <= static_cast<int16_t>(data.size()))
                    {
                        light.color = glm::vec3(values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::Radius:
                    light.radius = values[0];
                    break;
                case ControllerType::Multiplier:
                    light.multiplier = values[0];
                    break;
                default:
                    break;
                }
            }
        }
    }

    auto BinaryMdlParser::parseEmitterNode(uint32_t offset) const -> std::unique_ptr<Node>
    {
        const auto* header = resolveModelPtr<EmitterNodeData>(offset);
        auto node = std::make_unique<Node>();
        EmitterNode emitterNode;

        parseNodeHeader(*header, emitterNode);

        emitterNode.deadSpace = header->deadSpace;
        emitterNode.blastRadius = header->blastRadius;
        emitterNode.blastLength = header->blastLength;
        emitterNode.xGrid = header->xGrid;
        emitterNode.yGrid = header->yGrid;
        emitterNode.spawnType = header->spawnType;
        emitterNode.update = safeString(header->update, sizeof(header->update));
        emitterNode.render = safeString(header->render, sizeof(header->render));
        emitterNode.blend = safeString(header->blend, sizeof(header->blend));
        emitterNode.texture = safeString(header->texture, sizeof(header->texture));
        emitterNode.chunkName = safeString(header->chunkName, sizeof(header->chunkName));
        emitterNode.twoSidedTex = header->twoSidedTex != 0;
        emitterNode.loop = header->loop != 0;
        emitterNode.renderOrder = header->renderOrder;
        emitterNode.flags = header->emitterFlags;

        parseEmitterControllers(reinterpret_cast<const NodeHeader&>(*header), emitterNode);

        node->data = std::move(emitterNode);
        return node;
    }

    void BinaryMdlParser::parseEmitterControllers(const NodeHeader& header,
                                                  EmitterNode& emitter) const
    {
        auto keys = readArray<ControllerKeyData>(header.controllerKeys);
        auto data = readArray<float>(header.controllerData);

        for (const auto& key : keys)
        {
            if (key.rows >= 1 && key.dataOffset >= 0 &&
                static_cast<size_t>(key.dataOffset) < data.size())
            {

                const float* values = &data[key.dataOffset];

                switch (static_cast<ControllerType>(key.type))
                {
                case ControllerType::BirthRate:
                    emitter.birthRate = values[0];
                    break;
                case ControllerType::LifeExp:
                    emitter.lifeExp = values[0];
                    break;
                case ControllerType::Velocity:
                    emitter.velocity = values[0];
                    break;
                case ControllerType::RandVel:
                    emitter.randVel = values[0];
                    break;
                case ControllerType::Spread:
                    emitter.spread = values[0];
                    break;
                case ControllerType::ParticleRot:
                    emitter.particleRot = values[0];
                    break;
                case ControllerType::Mass:
                    emitter.mass = values[0];
                    break;
                case ControllerType::ColorStart:
                    if (key.dataOffset + 3 <= static_cast<int16_t>(data.size()))
                    {
                        emitter.colorStart = glm::vec3(values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::ColorMid:
                    if (key.dataOffset + 3 <= static_cast<int16_t>(data.size()))
                    {
                        emitter.colorMid = glm::vec3(values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::ColorEnd:
                    if (key.dataOffset + 3 <= static_cast<int16_t>(data.size()))
                    {
                        emitter.colorEnd = glm::vec3(values[0], values[1], values[2]);
                    }
                    break;
                case ControllerType::AlphaStart:
                    emitter.alphaStart = values[0];
                    break;
                case ControllerType::AlphaMid:
                    emitter.alphaMid = values[0];
                    break;
                case ControllerType::AlphaEnd:
                    emitter.alphaEnd = values[0];
                    break;
                case ControllerType::SizeStart:
                    emitter.sizeStart = values[0];
                    break;
                case ControllerType::SizeMid:
                    emitter.sizeMid = values[0];
                    break;
                case ControllerType::SizeEnd:
                    emitter.sizeEnd = values[0];
                    break;
                case ControllerType::SizeStart_Y:
                    emitter.sizeStartY = values[0];
                    break;
                case ControllerType::SizeMid_Y:
                    emitter.sizeMidY = values[0];
                    break;
                case ControllerType::SizeEnd_Y:
                    emitter.sizeEndY = values[0];
                    break;
                case ControllerType::PercentStart:
                    emitter.percentStart = values[0];
                    break;
                case ControllerType::PercentMid:
                    emitter.percentMid = values[0];
                    break;
                case ControllerType::PercentEnd:
                    emitter.percentEnd = values[0];
                    break;
                case ControllerType::XSize:
                    emitter.xSize = values[0];
                    break;
                case ControllerType::YSize:
                    emitter.ySize = values[0];
                    break;
                case ControllerType::FPS:
                    emitter.fps = values[0];
                    break;
                case ControllerType::FrameStart:
                    emitter.frameStart = values[0];
                    break;
                case ControllerType::FrameEnd:
                    emitter.frameEnd = values[0];
                    break;
                case ControllerType::Bounce_Co:
                    emitter.bounceCo = values[0];
                    break;
                case ControllerType::Grav:
                    emitter.grav = values[0];
                    break;
                case ControllerType::Drag:
                    emitter.drag = values[0];
                    break;
                case ControllerType::Threshold:
                    emitter.threshold = values[0];
                    break;
                case ControllerType::P2P_Bezier2:
                    emitter.p2pBezier2 = values[0];
                    break;
                case ControllerType::P2P_Bezier3:
                    emitter.p2pBezier3 = values[0];
                    break;
                case ControllerType::CombineTime:
                    emitter.combineTime = values[0];
                    break;
                case ControllerType::LightningDelay:
                    emitter.lightningDelay = values[0];
                    break;
                case ControllerType::LightningRadius:
                    emitter.lightningRadius = values[0];
                    break;
                case ControllerType::LightningScale:
                    emitter.lightningScale = values[0];
                    break;
                case ControllerType::BlurLength:
                    emitter.blurLength = values[0];
                    break;
                default:
                    break;
                }
            }
        }
    }

    std::unique_ptr<Node> BinaryMdlParser::parseCameraNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<NodeHeader>(offset);
        auto node = std::make_unique<Node>();
        node->data = CameraNode{};
        parseNodeHeader(*header, std::get<CameraNode>(node->data));
        return node;
    }

    std::unique_ptr<Node> BinaryMdlParser::parseReferenceNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<ReferenceNodeData>(offset);
        auto node = std::make_unique<Node>();
        ReferenceNode refNode;

        parseNodeHeader(reinterpret_cast<const NodeHeader&>(*header), refNode);
        refNode.refModel = safeString(header->refModel, sizeof(header->refModel));
        refNode.reattachable = header->reattachable != 0;

        node->data = std::move(refNode);
        return node;
    }

    void BinaryMdlParser::parseMeshData(const MeshHeader& header, MeshData& mesh) const
    {
        mesh.boundingBoxMin = glm::vec3(header.boundMin.x, header.boundMin.y, header.boundMin.z);
        mesh.boundingBoxMax = glm::vec3(header.boundMax.x, header.boundMax.y, header.boundMax.z);
        mesh.averagePoint = glm::vec3(header.average.x, header.average.y, header.average.z);
        mesh.radius = header.radius;

        mesh.material.diffuse = glm::vec3(header.diffuse.x, header.diffuse.y, header.diffuse.z);
        mesh.material.ambient = glm::vec3(header.ambient.x, header.ambient.y, header.ambient.z);
        mesh.material.specular = glm::vec3(header.specular.x, header.specular.y, header.specular.z);
        mesh.material.shininess = header.shininess;
        mesh.material.shadow = header.shadow != 0;
        mesh.material.beaming = header.beaming != 0;
        mesh.material.render = header.render != 0;
        mesh.material.transparencyHint = header.transparencyHint;
        mesh.material.tileFade = header.tileFade;
        mesh.material.rotatetexture = header.rotateTexture != 0;

        for (int i = 0; i < 3; i++)
        {
            mesh.material.textures[i] = safeString(header.textures[i], sizeof(header.textures[i]));
        }
        mesh.material.materialName = safeString(header.materialName, sizeof(header.materialName));

        mesh.triangleMode = static_cast<TriangleMode>(header.triangleMode);

        if (header.vertsOffset != 0xFFFFFFFF)
        {
            if (const auto* verts = resolveRawPtr<Vec3>(header.vertsOffset))
            {
                mesh.vertices.reserve(header.vertexCount);
                for (uint16_t i = 0; i < header.vertexCount; i++)
                {
                    mesh.vertices.emplace_back(verts[i].x, verts[i].y, verts[i].z);
                }
            }
        }

        if (header.normalsOffset != 0xFFFFFFFF)
        {
            if (const auto* normals = resolveRawPtr<Vec3>(header.normalsOffset))
            {
                mesh.normals.reserve(header.vertexCount);
                for (uint16_t i = 0; i < header.vertexCount; i++)
                {
                    mesh.normals.emplace_back(normals[i].x, normals[i].y, normals[i].z);
                }
            }
        }

        // Parse UV channels
        // Note: Some models have textureCount=0 but still have valid UVs in tvertsOffset[0]
        // We check all 4 potential UV channels regardless of textureCount
        for (int ch = 0; ch < 4; ch++)
        {
            if (header.tvertsOffset[ch] != 0xFFFFFFFF)
            {
                if (const auto* tverts = resolveRawPtr<Vec2>(header.tvertsOffset[ch]))
                {
                    mesh.uvChannels[ch].reserve(header.vertexCount);
                    for (uint16_t i = 0; i < header.vertexCount; i++)
                    {
                        mesh.uvChannels[ch].emplace_back(tverts[i].x, tverts[i].y);
                    }
                }
            }
        }

        if (header.colorsOffset != 0xFFFFFFFF)
        {
            if (const auto* colors = resolveRawPtr<uint32_t>(header.colorsOffset))
            {
                mesh.vertexColors.assign(colors, colors + header.vertexCount);
            }
        }

        // NWN:EE tangent / handedness data (volatile block).
        if (header.tangentToken != 0xFFFFFFFF)
        {
            if (const auto* tan = resolveRawPtr<float>(header.tangentToken))
            {
                mesh.tangents.reserve(header.vertexCount);
                for (uint16_t i = 0; i < header.vertexCount; ++i)
                {
                    mesh.tangents.emplace_back(tan[i * 3 + 0], tan[i * 3 + 1], tan[i * 3 + 2]);
                }
            }
        }
        if (header.handednessToken != 0xFFFFFFFF)
        {
            if (const auto* h = resolveRawPtr<float>(header.handednessToken))
            {
                mesh.handedness.assign(h, h + header.vertexCount);
            }
        }

        auto faces = readArray<FaceData>(header.faces);
        mesh.faces.reserve(faces.size());
        for (const auto& f : faces)
        {
            Face face;
            face.planeNormal = glm::vec3(f.planeNormal.x, f.planeNormal.y, f.planeNormal.z);
            face.planeDistance = f.planeDistance;
            face.surfaceMaterial = f.surface;
            std::ranges::copy(f.adjacentFaces, face.adjacentFaces.begin());
            std::ranges::copy(f.vertexIndices, face.vertexIndices.begin());
            mesh.faces.emplace_back(face);
        }

        if (!mesh.vertices.empty())
        {
            for (const auto& face : mesh.faces)
            {
                mesh.indices.emplace_back(face.vertexIndices[0]);
                mesh.indices.emplace_back(face.vertexIndices[1]);
                mesh.indices.emplace_back(face.vertexIndices[2]);
            }
        }
    }

    std::unique_ptr<Node> BinaryMdlParser::parseTriMeshNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<MeshHeader>(offset);
        auto node = std::make_unique<Node>();
        TriMeshNode meshNode;

        parseNodeHeader(*header, meshNode);
        parseMeshData(*header, meshNode.mesh);

        node->data = std::move(meshNode);
        return node;
    }

    std::unique_ptr<Node> BinaryMdlParser::parseSkinMeshNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<SkinMeshHeader>(offset);
        auto node = std::make_unique<Node>();
        SkinMeshNode skinNode;

        parseNodeHeader(*header, skinNode);
        parseMeshData(*header, skinNode.mesh);

        // `boneindexarray` (our `nodeToBoneMap`) is a sparse **forward** map indexed by
        // node partNumber, whose values are the bone's slot within this skin mesh
        // (0..MAX_SKIN_BONES-1), or -1 for nodes that aren't bones of this skin.
        // skinBoneRefs per vertex carries slot indices, so we invert the map into
        // `boneNodeNumbers[slot] = partNumber`.
        skinNode.boneNodeNumbers.fill(-1);
        if (header->nodeToBoneMapOffset != 0xFFFFFFFF && header->nodeToBoneCount > 0)
        {
            const auto* map = resolveModelPtr<int16_t>(header->nodeToBoneMapOffset);
            if (map)
            {
                for (uint32_t partNum = 0; partNum < header->nodeToBoneCount; ++partNum)
                {
                    int16_t slot = map[partNum];
                    if (slot >= 0 && static_cast<size_t>(slot) < skinNode.boneNodeNumbers.size())
                    {
                        skinNode.boneNodeNumbers[slot] = static_cast<int16_t>(partNum);
                    }
                }
            }
        }

        if (header->skinWeightsOffset != 0xFFFFFFFF)
        {
            if (const auto* weights = resolveRawPtr<float>(header->skinWeightsOffset))
            {
                uint16_t vertexCount = reinterpret_cast<const MeshHeader&>(*header).vertexCount;
                skinNode.skinWeights.assign(weights, weights + vertexCount * 4);
            }
        }

        if (header->skinBoneRefsOffset != 0xFFFFFFFF)
        {
            if (const auto* refs = resolveRawPtr<int16_t>(header->skinBoneRefsOffset))
            {
                uint16_t vertexCount = reinterpret_cast<const MeshHeader&>(*header).vertexCount;
                skinNode.skinBoneRefs.assign(refs, refs + vertexCount * 4);
            }
        }

        auto qBoneInv = readArray<Quaternion>(header->qBoneRefInv);
        for (const auto& q : qBoneInv)
        {
            skinNode.qBoneRefInv.emplace_back(q.w, q.x, q.y, q.z);
        }

        auto tBoneInv = readArray<Vec3>(header->tBoneRefInv);
        for (const auto& t : tBoneInv)
        {
            skinNode.tBoneRefInv.emplace_back(t.x, t.y, t.z);
        }

        node->data = std::move(skinNode);
        return node;
    }

    std::unique_ptr<Node> BinaryMdlParser::parseAnimMeshNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<AnimMeshHeader>(offset);
        auto node = std::make_unique<Node>();
        AnimMeshNode animNode;

        parseNodeHeader(*header, animNode);
        parseMeshData(*header, animNode.mesh);

        animNode.samplePeriod = header->samplePeriod;
        animNode.vertexSetCount = header->vertexSetCount;
        animNode.textureSetCount = header->textureSetCount;

        auto animVerts = readArray<Vec3>(header->animVerts);
        for (const auto& v : animVerts)
        {
            animNode.animVertices.emplace_back(v.x, v.y, v.z);
        }

        for (const auto animTVerts = readArray<Vec3>(header->animTVerts);
             const auto& t : animTVerts)
        {
            animNode.animTexCoords.emplace_back(t.x, t.y);
        }

        for (const auto animNormals = readArray<Vec3>(header->animNormals);
             const auto& n : animNormals)
        {
            animNode.animNormals.emplace_back(n.x, n.y, n.z);
        }

        node->data = std::move(animNode);
        return node;
    }

    std::unique_ptr<Node> BinaryMdlParser::parseDanglyMeshNode(uint32_t offset) const
    {
        const auto* header = resolveModelPtr<DanglyMeshHeader>(offset);
        auto node = std::make_unique<Node>();
        DanglyMeshNode danglyNode;

        parseNodeHeader(*header, danglyNode);
        parseMeshData(*header, danglyNode.mesh);

        danglyNode.displacement = header->displacement;
        danglyNode.tightness = header->tightness;
        danglyNode.period = header->period;

        auto constraints = readArray<float>(header->constraints);
        danglyNode.constraints.assign(constraints.begin(), constraints.end());

        node->data = std::move(danglyNode);
        return node;
    }

    std::unique_ptr<AABBEntry> BinaryMdlParser::parseAABBTree(uint32_t offset)
    {
        if (offset == 0 || offset == 0xFFFFFFFF)
            return nullptr;

        const auto* data = resolveModelPtr<AABBEntryData>(offset);
        if (!data)
            return nullptr;

        auto entry = std::make_unique<AABBEntry>();
        entry->boundMin = glm::vec3(data->boundMin.x, data->boundMin.y, data->boundMin.z);
        entry->boundMax = glm::vec3(data->boundMax.x, data->boundMax.y, data->boundMax.z);
        entry->leafFace = data->leafFace;
        entry->direction = data->direction;

        entry->left = parseAABBTree(data->leftOffset);
        entry->right = parseAABBTree(data->rightOffset);

        return entry;
    }

    std::unique_ptr<Node> BinaryMdlParser::parseAABBMeshNode(uint32_t offset)
    {
        const auto* header = resolveModelPtr<AABBMeshHeader>(offset);
        auto node = std::make_unique<Node>();
        AABBMeshNode aabbNode;

        parseNodeHeader(*header, aabbNode);
        parseMeshData(*header, aabbNode.mesh);

        aabbNode.aabbTree = parseAABBTree(header->aabbTreeOffset);

        node->data = std::move(aabbNode);
        return node;
    }

} // namespace borealis::nwn::mdl::internal
