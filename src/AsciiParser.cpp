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
#include "internal/AsciiParser.hpp"
#include <algorithm>
#include <cctype>

namespace borealis::nwn::mdl::internal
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
    } // namespace

    auto AsciiMdlParser::parse(const std::string_view text,
                               const std::filesystem::path& resourcePath) -> Result<Model>
    {
        m_Text = text;
        m_Pos = 0;
        m_Line = 1;
        m_ResourcePath = resourcePath;
        m_NodesByName.clear();
        m_PendingParents.clear();

        Model model;
        model.resourcePath = resourcePath;

        skipWhitespaceAndComments();

        try
        {
            parseModelHeader(model);

            while (m_Pos < m_Text.size())
            {
                skipWhitespace();
                auto token = peekToken();

                if (token == "#MAXGEOM" || token == "beginmodelgeom")
                {
                    parseGeometry(model);
                }
                else if (token == "newanim")
                {
                    model.animations.emplace_back(parseAnimation(model.name));
                }
                else if (token == "donemodel")
                {
                    readToken();
                    break;
                }
                else if (token.empty())
                {
                    break;
                }
                else
                {
                    skipLine();
                }
            }
        }
        catch (const std::exception& e)
        {
            return std::unexpected(Error(std::string("Parse error at line ") +
                                         std::to_string(m_Line) + ": " + e.what()));
        }

        // Stamp each animation with the owning model's animationScale so
        // supermodel-inherited animations retain their authored scale after merge.
        for (auto& anim : model.animations)
        {
            anim.animationScale = model.animationScale;
        }

        return model;
    }

    void AsciiMdlParser::skipWhitespace()
    {
        while (m_Pos < m_Text.size())
        {
            char c = m_Text[m_Pos];
            if (c == '\n')
            {
                m_Line++;
                m_Pos++;
            }
            else if (c == '\r' || c == ' ' || c == '\t')
            {
                m_Pos++;
            }
            else
                break;
        }
    }

    void AsciiMdlParser::skipSpacesOnly()
    {
        while (m_Pos < m_Text.size())
        {
            char c = m_Text[m_Pos];
            if (c == ' ' || c == '\t' || c == '\r')
                m_Pos++;
            else
                break;
        }
    }

    void AsciiMdlParser::skipWhitespaceAndComments()
    {
        while (m_Pos < m_Text.size())
        {
            char c = m_Text[m_Pos];
            if (c == '\n')
            {
                m_Line++;
                m_Pos++;
            }
            else if (c == '\r' || c == ' ' || c == '\t')
            {
                m_Pos++;
            }
            else if (c == '#')
            {
                while (m_Pos < m_Text.size() && m_Text[m_Pos] != '\n')
                    m_Pos++;
            }
            else
                break;
        }
    }

    void AsciiMdlParser::skipLine()
    {
        while (m_Pos < m_Text.size() && m_Text[m_Pos] != '\n')
            m_Pos++;
        if (m_Pos < m_Text.size())
        {
            m_Line++;
            m_Pos++;
        }
    }

    void AsciiMdlParser::skipToNextLine()
    {
        skipLine();
        skipWhitespace();
    }

    auto AsciiMdlParser::readToken() -> std::string_view
    {
        skipWhitespace();
        size_t start = m_Pos;
        while (m_Pos < m_Text.size())
        {
            char c = m_Text[m_Pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                break;
            m_Pos++;
        }
        return m_Text.substr(start, m_Pos - start);
    }

    auto AsciiMdlParser::peekToken() -> std::string_view
    {
        size_t savedPos = m_Pos;
        size_t savedLine = m_Line;
        auto token = readToken();
        m_Pos = savedPos;
        m_Line = savedLine;
        return token;
    }

    auto AsciiMdlParser::matchToken(std::string_view expected) -> bool
    {
        size_t savedPos = m_Pos;
        size_t savedLine = m_Line;
        auto token = readToken();

        if (token.size() == expected.size())
        {
            bool match = true;
            for (size_t i = 0; i < token.size() && match; i++)
            {
                match = (std::tolower(token[i]) == std::tolower(expected[i]));
            }
            if (match)
                return true;
        }

        m_Pos = savedPos;
        m_Line = savedLine;
        return false;
    }

    auto AsciiMdlParser::readFloat() -> float
    {
        auto token = readToken();
        float value = 0.0f;
        auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
        if (ec != std::errc{})
        {
            if (token == "nan" || token == "NaN")
                return 0.0f;
            if (token == "inf" || token == "INF")
                return 1e30f;
        }
        return value;
    }

    auto AsciiMdlParser::readInt() -> int
    {
        auto token = readToken();
        int value = 0;
        std::from_chars(token.data(), token.data() + token.size(), value);
        return value;
    }

    auto AsciiMdlParser::readVec3() -> glm::vec3
    {
        float x = readFloat();
        float y = readFloat();
        float z = readFloat();
        return {x, y, z};
    }

    auto AsciiMdlParser::readVec2() -> glm::vec2
    {
        float x = readFloat();
        float y = readFloat();
        return {x, y};
    }

    auto AsciiMdlParser::readQuat() -> glm::quat
    {
        float x = readFloat();
        float y = readFloat();
        float z = readFloat();
        float angle = readFloat();

        if (angle == 0.0f || (x == 0.0f && y == 0.0f && z == 0.0f))
        {
            return {1.0f, 0.0f, 0.0f, 0.0f};
        }

        glm::vec3 axis = glm::normalize(glm::vec3(x, y, z));
        return glm::angleAxis(angle, axis);
    }

    void AsciiMdlParser::parseModelHeader(Model& model)
    {
        while (m_Pos < m_Text.size())
        {
            skipWhitespace();
            auto token = peekToken();

            if (token.empty() || token == "beginmodelgeom" || token == "#MAXGEOM" ||
                token == "newanim" || token == "donemodel")
                break;

            token = readToken();

            if (token == "filedependancy" || token == "filedependency")
            {
                readToken();
            }
            else if (token == "newmodel")
            {
                model.name = std::string(readToken());
            }
            else if (token == "setsupermodel")
            {
                readToken();
                auto superModel = readToken();
                if (superModel != "NULL" && superModel != "null")
                {
                    model.superModelName = std::string(superModel);
                }
            }
            else if (token == "classification")
            {
                auto cls = readToken();
                if (cls == "EFFECT" || cls == "effect")
                    model.classification = ModelClassification::Effect;
                else if (cls == "TILE" || cls == "tile")
                    model.classification = ModelClassification::Tile;
                else if (cls == "CHARACTER" || cls == "character")
                    model.classification = ModelClassification::Character;
                else if (cls == "DOOR" || cls == "door")
                    model.classification = ModelClassification::Door;
            }
            else if (token == "setanimationscale")
            {
                model.animationScale = readFloat();
            }
            else if (token == "ignorefog")
            {
                model.fog = (readInt() == 0);
            }
            else
            {
                skipLine();
            }
        }
    }

    void AsciiMdlParser::parseGeometry(Model& model)
    {
        if (matchToken("#MAXGEOM"))
            readToken();
        if (matchToken("beginmodelgeom"))
            readToken();

        std::vector<std::unique_ptr<Node>> nodes;

        while (m_Pos < m_Text.size())
        {
            skipWhitespace();
            auto token = peekToken();

            if (token == "endmodelgeom")
            {
                readToken();
                readToken();
                break;
            }
            else if (token == "node")
            {
                auto node = parseNode();
                if (node)
                    nodes.emplace_back(std::move(node));
            }
            else if (token.empty())
            {
                break;
            }
            else
            {
                skipLine();
            }
        }

        std::unordered_map<std::string, Node*> nodeByName;
        std::unordered_map<std::string, size_t> nodeIndex;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            if (nodes[i])
            {
                nodeByName[nodes[i]->base().name] = nodes[i].get();
                nodeIndex[nodes[i]->base().name] = i;
            }
        }

        std::vector<bool> moved(nodes.size(), false);

        for (auto& [childName, parentName] : m_PendingParents)
        {
            if (parentName == "NULL" || parentName == "null" || parentName.empty())
                continue;

            auto childIdxIt = nodeIndex.find(childName);
            auto parentPtrIt = nodeByName.find(parentName);

            if (childIdxIt != nodeIndex.end() && parentPtrIt != nodeByName.end())
            {
                size_t childIdx = childIdxIt->second;
                Node* parentPtr = parentPtrIt->second;

                if (!moved[childIdx] && nodes[childIdx] && parentPtr)
                {
                    parentPtr->base().children.emplace_back(std::move(nodes[childIdx]));
                    moved[childIdx] = true;
                }
            }
        }

        std::vector<std::unique_ptr<Node>> rootNodes;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            if (!moved[i] && nodes[i])
                rootNodes.push_back(std::move(nodes[i]));
        }

        if (!rootNodes.empty())
        {
            model.rootNode = std::move(rootNodes[0]);
            for (size_t i = 1; i < rootNodes.size(); i++)
            {
                model.rootNode->base().children.emplace_back(std::move(rootNodes[i]));
            }
        }

        m_PendingParents.clear();
        m_NodesByName.clear();
    }

    auto AsciiMdlParser::parseNode() -> std::unique_ptr<Node>
    {
        readToken(); // "node"
        auto nodeType = readToken();
        auto nodeName = std::string(readToken());

        std::unique_ptr<Node> node;

        if (nodeType == "dummy")
        {
            node = std::make_unique<Node>();
            node->data = DummyNode{};
            node->type = NodeType::Dummy;
        }
        else if (nodeType == "light")
        {
            node = std::make_unique<Node>();
            node->data = LightNode{};
            node->type = NodeType::Light;
        }
        else if (nodeType == "emitter")
        {
            node = std::make_unique<Node>();
            node->data = EmitterNode{};
            node->type = NodeType::Emitter;
        }
        else if (nodeType == "camera")
        {
            node = std::make_unique<Node>();
            node->data = CameraNode{};
            node->type = NodeType::Camera;
        }
        else if (nodeType == "reference")
        {
            node = std::make_unique<Node>();
            node->data = ReferenceNode{};
            node->type = NodeType::Reference;
        }
        else if (nodeType == "trimesh")
        {
            node = std::make_unique<Node>();
            node->data = TriMeshNode{};
            node->type = NodeType::TriMesh;
        }
        else if (nodeType == "skin")
        {
            node = std::make_unique<Node>();
            node->data = SkinMeshNode{};
            node->type = NodeType::SkinMesh;
        }
        else if (nodeType == "animmesh")
        {
            node = std::make_unique<Node>();
            node->data = AnimMeshNode{};
            node->type = NodeType::AnimMesh;
        }
        else if (nodeType == "danglymesh")
        {
            node = std::make_unique<Node>();
            node->data = DanglyMeshNode{};
            node->type = NodeType::DanglyMesh;
        }
        else if (nodeType == "aabb")
        {
            node = std::make_unique<Node>();
            node->data = AABBMeshNode{};
            node->type = NodeType::AABBMesh;
        }
        else
        {
            node = std::make_unique<Node>();
            node->data = DummyNode{};
            node->type = NodeType::Dummy;
        }

        node->base().name = nodeName;
        parseNodeAttributes(*node, nodeType);

        return node;
    }

    void AsciiMdlParser::parseNodeAttributes(Node& node, const std::string_view nodeType)
    {
        NodeBase& base = node.base();

        MeshData* meshData = nullptr;
        if (nodeType == "trimesh")
            meshData = &std::get<TriMeshNode>(node.data).mesh;
        else if (nodeType == "skin")
            meshData = &std::get<SkinMeshNode>(node.data).mesh;
        else if (nodeType == "animmesh")
            meshData = &std::get<AnimMeshNode>(node.data).mesh;
        else if (nodeType == "danglymesh")
            meshData = &std::get<DanglyMeshNode>(node.data).mesh;
        else if (nodeType == "aabb")
            meshData = &std::get<AABBMeshNode>(node.data).mesh;

        while (m_Pos < m_Text.size())
        {
            skipWhitespace();
            auto token = peekToken();

            if (token == "endnode" || token.empty())
            {
                if (token == "endnode")
                    readToken();
                // Expand mesh now that all data (verts, tverts, faces) has been parsed
                if (meshData && !meshData->faces.empty())
                {
                    expandMesh(*meshData);
                }
                break;
            }

            token = readToken();

            if (token == "parent")
            {
                std::string parentName = std::string(readToken());
                m_PendingParents.emplace_back(base.name, parentName);
            }
            else if (token == "position")
            {
                base.position = readVec3();
            }
            else if (token == "orientation")
            {
                base.orientation = readQuat();
            }
            else if (token == "scale")
            {
                base.scale = readFloat();
            }
            else if (token == "inheritcolor")
            {
                base.inheritColor = readInt();
            }
            // Mesh attributes
            else if (meshData && token == "verts")
            {
                int count = readInt();
                parseVertices(*meshData, count);
            }
            else if (meshData && token == "tverts")
            {
                int count = readInt();
                parseTVerts(*meshData, 0, count);
            }
            else if (meshData && token == "tverts1")
            {
                int count = readInt();
                parseTVerts(*meshData, 1, count);
            }
            else if (meshData && token == "faces")
            {
                int count = readInt();
                parseFaces(*meshData, count);
            }
            else if (meshData && token == "colors")
            {
                int count = readInt();
                parseColors(*meshData, count);
            }
            else if (meshData && token == "bitmap")
            {
                meshData->material.textures[0] = std::string(readToken());
            }
            else if (meshData && token == "diffuse")
            {
                meshData->material.diffuse = readVec3();
            }
            else if (meshData && token == "ambient")
            {
                meshData->material.ambient = readVec3();
            }
            else if (meshData && token == "specular")
            {
                meshData->material.specular = readVec3();
            }
            else if (meshData && token == "shininess")
            {
                meshData->material.shininess = readFloat();
            }
            else if (meshData && token == "render")
            {
                meshData->material.render = readInt() != 0;
            }
            else if (meshData && token == "transparencyhint")
            {
                meshData->material.transparencyHint = readInt();
            }
            // Skin-specific
            else if (nodeType == "skin" && token == "weights")
            {
                int count = readInt();
                parseWeights(std::get<SkinMeshNode>(node.data), count);
            }
            // AABB-specific
            else if (nodeType == "aabb" && token == "aabb")
            {
                auto& aabbNode = std::get<AABBMeshNode>(node.data);
                aabbNode.aabbTree = parseAABBEntry();
            }
            else if (nodeType == "aabb" && token == "multimaterial")
            {
                int count = readInt();
                parseMultiMaterial(std::get<AABBMeshNode>(node.data), count);
            }
            // Per-vertex normals / tangents (NWN:EE)
            else if (meshData && token == "normals")
            {
                int count = readInt();
                parseNormals(*meshData, count);
            }
            else if (meshData && token == "tangents")
            {
                int count = readInt();
                parseTangents(*meshData, count);
            }
            // Dangly-specific
            else if (nodeType == "danglymesh" && token == "constraints")
            {
                int count = readInt();
                parseConstraints(std::get<DanglyMeshNode>(node.data), count);
            }
            else if (nodeType == "danglymesh" && token == "displacement")
            {
                std::get<DanglyMeshNode>(node.data).displacement = readFloat();
            }
            else if (nodeType == "danglymesh" && token == "tightness")
            {
                std::get<DanglyMeshNode>(node.data).tightness = readFloat();
            }
            else if (nodeType == "danglymesh" && token == "period")
            {
                std::get<DanglyMeshNode>(node.data).period = readFloat();
            }
            // Light-specific
            else if (nodeType == "light" && token == "color")
            {
                std::get<LightNode>(node.data).color = readVec3();
            }
            else if (nodeType == "light" && token == "radius")
            {
                std::get<LightNode>(node.data).radius = readFloat();
            }
            else if (nodeType == "light" && token == "multiplier")
            {
                std::get<LightNode>(node.data).multiplier = readFloat();
            }
            // Reference-specific
            else if (nodeType == "reference" && token == "refmodel")
            {
                std::get<ReferenceNode>(node.data).refModel = std::string(readToken());
            }
            // Emitter-specific
            else if (nodeType == "emitter")
            {
                auto& emitter = std::get<EmitterNode>(node.data);
                if (iequals(token, "update"))
                    emitter.update = std::string(readToken());
                else if (iequals(token, "render"))
                    emitter.render = std::string(readToken());
                else if (iequals(token, "blend"))
                    emitter.blend = std::string(readToken());
                else if (iequals(token, "texture"))
                    emitter.texture = std::string(readToken());
                else if (iequals(token, "chunkname"))
                    emitter.chunkName = std::string(readToken());
                else if (iequals(token, "xsize"))
                    emitter.xSize = readFloat();
                else if (iequals(token, "ysize"))
                    emitter.ySize = readFloat();
                else if (iequals(token, "birthrate"))
                    emitter.birthRate = readFloat();
                else if (iequals(token, "lifeexp"))
                    emitter.lifeExp = readFloat();
                else if (iequals(token, "velocity"))
                    emitter.velocity = readFloat();
                else if (iequals(token, "randvel"))
                    emitter.randVel = readFloat();
                else if (iequals(token, "spread"))
                    emitter.spread = readFloat();
                else if (iequals(token, "particlerot"))
                    emitter.particleRot = readFloat();
                else if (iequals(token, "mass"))
                    emitter.mass = readFloat();
                else if (iequals(token, "colorstart"))
                    emitter.colorStart = readVec3();
                else if (iequals(token, "colormid"))
                    emitter.colorMid = readVec3();
                else if (iequals(token, "colorend"))
                    emitter.colorEnd = readVec3();
                else if (iequals(token, "alphastart"))
                    emitter.alphaStart = readFloat();
                else if (iequals(token, "alphamid"))
                    emitter.alphaMid = readFloat();
                else if (iequals(token, "alphaend"))
                    emitter.alphaEnd = readFloat();
                else if (iequals(token, "sizestart"))
                    emitter.sizeStart = readFloat();
                else if (iequals(token, "sizemid"))
                    emitter.sizeMid = readFloat();
                else if (iequals(token, "sizeend"))
                    emitter.sizeEnd = readFloat();
                else if (iequals(token, "sizestart_y"))
                    emitter.sizeStartY = readFloat();
                else if (iequals(token, "sizemid_y"))
                    emitter.sizeMidY = readFloat();
                else if (iequals(token, "sizeend_y"))
                    emitter.sizeEndY = readFloat();
                else if (iequals(token, "percentstart"))
                    emitter.percentStart = readFloat();
                else if (iequals(token, "percentmid"))
                    emitter.percentMid = readFloat();
                else if (iequals(token, "percentend"))
                    emitter.percentEnd = readFloat();
                else if (iequals(token, "xgrid"))
                    emitter.xGrid = static_cast<uint32_t>(readInt());
                else if (iequals(token, "ygrid"))
                    emitter.yGrid = static_cast<uint32_t>(readInt());
                else if (iequals(token, "fps"))
                    emitter.fps = readFloat();
                else if (iequals(token, "framestart"))
                    emitter.frameStart = readFloat();
                else if (iequals(token, "frameend"))
                    emitter.frameEnd = readFloat();
                else if (iequals(token, "spawntype"))
                    emitter.spawnType = static_cast<uint32_t>(readInt());
                else if (iequals(token, "renderorder"))
                    emitter.renderOrder = static_cast<uint16_t>(readInt());
                else if (iequals(token, "twosidedtex"))
                    emitter.twoSidedTex = readInt() != 0;
                else if (iequals(token, "loop"))
                    emitter.loop = readInt() != 0;
                else if (iequals(token, "deadspace"))
                    emitter.deadSpace = readFloat();
                else if (iequals(token, "blastradius"))
                    emitter.blastRadius = readFloat();
                else if (iequals(token, "blastlength"))
                    emitter.blastLength = readFloat();
                else if (iequals(token, "bounce_co"))
                    emitter.bounceCo = readFloat();
                else if (iequals(token, "grav"))
                    emitter.grav = readFloat();
                else if (iequals(token, "drag"))
                    emitter.drag = readFloat();
                else if (iequals(token, "threshold"))
                    emitter.threshold = readFloat();
                else if (iequals(token, "p2p_bezier2"))
                    emitter.p2pBezier2 = readFloat();
                else if (iequals(token, "p2p_bezier3"))
                    emitter.p2pBezier3 = readFloat();
                else if (iequals(token, "combinetime"))
                    emitter.combineTime = readFloat();
                else if (iequals(token, "lightningdelay"))
                    emitter.lightningDelay = readFloat();
                else if (iequals(token, "lightningradius"))
                    emitter.lightningRadius = readFloat();
                else if (iequals(token, "lightningscale"))
                    emitter.lightningScale = readFloat();
                else if (iequals(token, "blurlength"))
                    emitter.blurLength = readFloat();
                else if (iequals(token, "p2p") || iequals(token, "p2p_sel") ||
                         iequals(token, "bounce") || iequals(token, "splat") ||
                         iequals(token, "affectedbywind") || iequals(token, "inherit") ||
                         iequals(token, "inheritvel") || iequals(token, "inherit_local") ||
                         iequals(token, "inherit_part") || iequals(token, "m_istinted") ||
                         iequals(token, "random"))
                {
                    int value = readInt();
                    if (value != 0)
                    {
                        if (iequals(token, "p2p"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::P2P);
                        else if (iequals(token, "p2p_sel"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::P2PSel);
                        else if (iequals(token, "bounce"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::Bounce);
                        else if (iequals(token, "affectedbywind"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::AffectedByWind);
                        else if (iequals(token, "inherit"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::Inherit);
                        else if (iequals(token, "inheritvel"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::InheritVel);
                        else if (iequals(token, "inherit_local"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::InheritLocal);
                        else if (iequals(token, "inherit_part"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::InheritPart);
                        else if (iequals(token, "splat"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::Splat);
                        else if (iequals(token, "m_istinted"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::IsTinted);
                        else if (iequals(token, "random"))
                            emitter.flags |= static_cast<uint32_t>(EmitterFlags::Random);
                    }
                }
                // Emitter controller keys (for animations)
                else if (iequals(token, "birthratekey") || iequals(token, "lifeexpkey") ||
                         iequals(token, "velocitykey") || iequals(token, "randvelkey") ||
                         iequals(token, "spreadkey") || iequals(token, "particlerotkey") ||
                         iequals(token, "masskey") || iequals(token, "gravkey") ||
                         iequals(token, "alphastartkey") || iequals(token, "alphamidkey") ||
                         iequals(token, "alphaendkey") || iequals(token, "sizestartkey") ||
                         iequals(token, "sizemidkey") || iequals(token, "sizeendkey") ||
                         iequals(token, "xsizekey") || iequals(token, "ysizekey") ||
                         iequals(token, "fpskey") || iequals(token, "colorstartkey") ||
                         iequals(token, "colormidkey") || iequals(token, "colorendkey"))
                {
                    parseEmitterControllerKey(emitter, token);
                }
                else
                    skipLine();
            }
            // Animation controller keys
            else if (token == "positionkey" || token == "orientationkey" || token == "scalekey")
            {
                parseControllerKey(base, token);
            }
            else
                skipLine();
        }
    }

    void AsciiMdlParser::parseControllerKey(NodeBase& node, std::string_view keyType)
    {
        int rowCount = readInt();

        if (keyType == "positionkey")
        {
            PositionController pc;
            for (int i = 0; i < rowCount; i++)
            {
                PositionKeyframe kf;
                kf.time = readFloat();
                kf.value = readVec3();
                pc.keyframes.emplace_back(kf);
            }
            node.positionController = std::move(pc);
        }
        else if (keyType == "orientationkey")
        {
            OrientationController oc;
            for (int i = 0; i < rowCount; i++)
            {
                OrientationKeyframe kf;
                kf.time = readFloat();
                kf.value = readQuat();
                oc.keyframes.emplace_back(kf);
            }
            node.orientationController = std::move(oc);
        }
        else if (keyType == "scalekey")
        {
            ScaleController sc;
            for (int i = 0; i < rowCount; i++)
            {
                ScaleKeyframe kf;
                kf.time = readFloat();
                kf.value = readFloat();
                sc.keyframes.emplace_back(kf);
            }
            node.scaleController = std::move(sc);
        }
    }

    void AsciiMdlParser::parseEmitterControllerKey(EmitterNode& emitter, std::string_view keyType)
    {
        int rowCount = readInt();

        // Helper to parse float controller keys
        auto parseFloatController = [&]() -> FloatController
        {
            FloatController fc;
            for (int i = 0; i < rowCount; i++)
            {
                FloatKeyframe kf;
                kf.time = readFloat();
                kf.value = readFloat();
                fc.keyframes.emplace_back(kf);
            }
            return fc;
        };

        // Helper to parse color controller keys
        auto parseColorController = [&]() -> ColorController
        {
            ColorController cc;
            for (int i = 0; i < rowCount; i++)
            {
                ColorKeyframe kf;
                kf.time = readFloat();
                kf.value = readVec3();
                cc.keyframes.emplace_back(kf);
            }
            return cc;
        };

        // Float controllers
        if (iequals(keyType, "birthratekey"))
        {
            emitter.birthRateController = parseFloatController();
        }
        else if (iequals(keyType, "lifeexpkey"))
        {
            emitter.lifeExpController = parseFloatController();
        }
        else if (iequals(keyType, "velocitykey"))
        {
            emitter.velocityController = parseFloatController();
        }
        else if (iequals(keyType, "randvelkey"))
        {
            emitter.randVelController = parseFloatController();
        }
        else if (iequals(keyType, "spreadkey"))
        {
            emitter.spreadController = parseFloatController();
        }
        else if (iequals(keyType, "particlerotkey"))
        {
            emitter.particleRotController = parseFloatController();
        }
        else if (iequals(keyType, "masskey"))
        {
            emitter.massController = parseFloatController();
        }
        else if (iequals(keyType, "gravkey"))
        {
            emitter.gravController = parseFloatController();
        }
        else if (iequals(keyType, "alphastartkey"))
        {
            emitter.alphaStartController = parseFloatController();
        }
        else if (iequals(keyType, "alphamidkey"))
        {
            emitter.alphaMidController = parseFloatController();
        }
        else if (iequals(keyType, "alphaendkey"))
        {
            emitter.alphaEndController = parseFloatController();
        }
        else if (iequals(keyType, "sizestartkey"))
        {
            emitter.sizeStartController = parseFloatController();
        }
        else if (iequals(keyType, "sizemidkey"))
        {
            emitter.sizeMidController = parseFloatController();
        }
        else if (iequals(keyType, "sizeendkey"))
        {
            emitter.sizeEndController = parseFloatController();
        }
        else if (iequals(keyType, "xsizekey"))
        {
            emitter.xSizeController = parseFloatController();
        }
        else if (iequals(keyType, "ysizekey"))
        {
            emitter.ySizeController = parseFloatController();
        }
        else if (iequals(keyType, "fpskey"))
        {
            emitter.fpsController = parseFloatController();
        }
        // Color controllers
        else if (iequals(keyType, "colorstartkey"))
        {
            emitter.colorStartController = parseColorController();
        }
        else if (iequals(keyType, "colormidkey"))
        {
            emitter.colorMidController = parseColorController();
        }
        else if (iequals(keyType, "colorendkey"))
        {
            emitter.colorEndController = parseColorController();
        }
    }

    auto AsciiMdlParser::parseAnimation([[maybe_unused]] const std::string& modelName) -> Animation
    {
        Animation anim;

        readToken(); // "newanim"
        anim.name = std::string(readToken());
        readToken(); // model name

        m_PendingParents.clear();
        std::vector<std::unique_ptr<Node>> nodes;

        while (m_Pos < m_Text.size())
        {
            skipWhitespace();
            auto token = peekToken();

            if (token == "doneanim")
            {
                readToken();
                readToken();
                readToken();
                break;
            }

            token = readToken();

            if (token == "length")
                anim.length = readFloat();
            else if (token == "transtime")
                anim.transitionTime = readFloat();
            else if (token == "animroot")
                anim.animRoot = std::string(readToken());
            else if (token == "event")
            {
                AnimationEvent evt;
                evt.time = readFloat();
                evt.name = std::string(readToken());
                anim.events.emplace_back(evt);
            }
            else if (token == "node")
            {
                m_Pos -= token.size();
                auto animNode = parseNode();
                if (animNode)
                    nodes.emplace_back(std::move(animNode));
            }
            else
                skipLine();
        }

        std::unordered_map<std::string, size_t> nodeIndex;
        std::unordered_map<std::string, Node*> nodeByName;
        for (size_t i = 0; i < nodes.size(); i++)
        {
            if (nodes[i])
            {
                const auto& name = nodes[i]->base().name;
                nodeIndex[name] = i;
                nodeByName[name] = nodes[i].get();
            }
        }

        std::vector<bool> moved(nodes.size(), false);

        for (auto& [childName, parentName] : m_PendingParents)
        {
            if (parentName == "NULL" || parentName == "null" || parentName.empty())
                continue;

            auto childIdxIt = nodeIndex.find(childName);
            auto parentPtrIt = nodeByName.find(parentName);

            if (childIdxIt != nodeIndex.end() && parentPtrIt != nodeByName.end())
            {
                size_t childIdx = childIdxIt->second;
                Node* parentPtr = parentPtrIt->second;

                if (!moved[childIdx] && nodes[childIdx] && parentPtr)
                {
                    parentPtr->base().children.emplace_back(std::move(nodes[childIdx]));
                    moved[childIdx] = true;
                }
            }
        }

        for (size_t i = 0; i < nodes.size(); i++)
        {
            if (!moved[i] && nodes[i])
            {
                if (!anim.rootNode)
                    anim.rootNode = std::move(nodes[i]);
                else
                    anim.rootNode->base().children.emplace_back(std::move(nodes[i]));
            }
        }

        return anim;
    }

    void AsciiMdlParser::parseLightAttributes([[maybe_unused]] LightNode& node)
    {
    }
    void AsciiMdlParser::parseEmitterAttributes([[maybe_unused]] EmitterNode& node)
    {
    }
    void AsciiMdlParser::parseReferenceAttributes([[maybe_unused]] ReferenceNode& node)
    {
    }
    void AsciiMdlParser::parseMeshAttributes([[maybe_unused]] MeshData& mesh,
                                             [[maybe_unused]] std::string_view nodeType)
    {
    }
    void AsciiMdlParser::parseSkinAttributes([[maybe_unused]] SkinMeshNode& node)
    {
    }
    void AsciiMdlParser::parseAnimMeshAttributes([[maybe_unused]] AnimMeshNode& node)
    {
    }
    void AsciiMdlParser::parseDanglyAttributes([[maybe_unused]] DanglyMeshNode& node)
    {
    }
    void AsciiMdlParser::parseAABBAttributes([[maybe_unused]] AABBMeshNode& node)
    {
    }

    auto AsciiMdlParser::parseAABBEntry() -> std::unique_ptr<AABBEntry>
    {
        // Spec (§AABB Node Fields): each `aabb` entry is one line:
        //   minx miny minz maxx maxy maxz faceIndex [direction]
        // If faceIndex is -1 the node is interior and two recursive children
        // follow. Otherwise it is a leaf that indexes into the face list.
        auto entry = std::make_unique<AABBEntry>();
        entry->boundMin = readVec3();
        entry->boundMax = readVec3();
        int faceIndex = readInt();

        // Optional direction bitmask — present in compiler output, absent in
        // many hand-authored files.
        skipSpacesOnly();
        if (m_Pos < m_Text.size() && m_Text[m_Pos] != '\n')
        {
            auto tok = peekToken();
            if (!tok.empty() && (std::isdigit(static_cast<unsigned char>(tok[0])) ||
                                 tok[0] == '-' || tok[0] == '+'))
            {
                entry->direction = static_cast<uint32_t>(readInt());
            }
        }

        if (faceIndex == -1)
        {
            entry->leafFace = 0xFFFFFFFFu;
            entry->left = parseAABBEntry();
            entry->right = parseAABBEntry();
        }
        else
        {
            entry->leafFace = static_cast<uint32_t>(faceIndex);
        }

        return entry;
    }

    void AsciiMdlParser::parseMultiMaterial(AABBMeshNode& node, const int count)
    {
        node.multiMaterial.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            node.multiMaterial.emplace_back(readToken());
        }
    }

    void AsciiMdlParser::parseNormals(MeshData& mesh, const int count)
    {
        mesh.normals.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            mesh.normals.emplace_back(readVec3());
        }
    }

    void AsciiMdlParser::parseTangents(MeshData& mesh, const int count)
    {
        // Spec: `tangents N` followed by N `x y z w` lines. xyz = tangent
        // vector, w = handedness sign (+/- 1).
        mesh.tangents.reserve(count);
        mesh.handedness.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            glm::vec3 t = readVec3();
            float w = readFloat();
            mesh.tangents.emplace_back(t);
            mesh.handedness.emplace_back(w);
        }
    }

    void AsciiMdlParser::parseVertices(MeshData& mesh, int count)
    {
        mesh.vertices.reserve(count);
        for (int i = 0; i < count; i++)
            mesh.vertices.emplace_back(readVec3());
    }

    void AsciiMdlParser::parseTVerts(MeshData& mesh, int channel, int count)
    {
        mesh.uvChannels[channel].reserve(count);
        for (int i = 0; i < count; i++)
        {
            auto uv = readVec2();
            readFloat();
            mesh.uvChannels[channel].emplace_back(uv);
        }
    }

    void AsciiMdlParser::parseFaces(MeshData& mesh, int count)
    {
        mesh.faces.reserve(count);
        for (int i = 0; i < count; i++)
        {
            Face face;
            face.vertexIndices[0] = static_cast<uint16_t>(readInt());
            face.vertexIndices[1] = static_cast<uint16_t>(readInt());
            face.vertexIndices[2] = static_cast<uint16_t>(readInt());
            readInt();
            face.tvertIndices[0] = static_cast<uint16_t>(readInt());
            face.tvertIndices[1] = static_cast<uint16_t>(readInt());
            face.tvertIndices[2] = static_cast<uint16_t>(readInt());
            face.surfaceMaterial = readInt();
            mesh.faces.emplace_back(face);
        }
    }

    void AsciiMdlParser::parseColors(MeshData& mesh, int count)
    {
        mesh.vertexColors.reserve(count);
        for (int i = 0; i < count; i++)
        {
            auto color = readVec3();
            auto r = static_cast<uint32_t>(color.x * 255.0f);
            auto g = static_cast<uint32_t>(color.y * 255.0f);
            auto b = static_cast<uint32_t>(color.z * 255.0f);
            mesh.vertexColors.emplace_back((0xFF << 24) | (b << 16) | (g << 8) | r);
        }
    }

    void AsciiMdlParser::parseWeights(SkinMeshNode& node, int count)
    {
        node.weights.reserve(count);
        while (m_Pos < m_Text.size() && m_Text[m_Pos] != '\n')
            m_Pos++;
        if (m_Pos < m_Text.size() && m_Text[m_Pos] == '\n')
        {
            m_Pos++;
            m_Line++;
        }

        for (int i = 0; i < count; i++)
        {
            SkinWeight weight;
            weight.count = 0;
            skipSpacesOnly();

            size_t lineEnd = m_Pos;
            while (lineEnd < m_Text.size() && m_Text[lineEnd] != '\n')
                lineEnd++;

            for (int j = 0; j < 4 && m_Pos < lineEnd; j++)
            {
                skipSpacesOnly();
                if (m_Pos >= lineEnd)
                    break;

                size_t start = m_Pos;
                while (m_Pos < lineEnd && m_Text[m_Pos] != ' ' && m_Text[m_Pos] != '\t')
                    m_Pos++;
                if (m_Pos == start)
                    break;
                std::string_view boneName(m_Text.data() + start, m_Pos - start);

                skipSpacesOnly();
                if (m_Pos >= lineEnd)
                    break;

                start = m_Pos;
                while (m_Pos < lineEnd && m_Text[m_Pos] != ' ' && m_Text[m_Pos] != '\t')
                    m_Pos++;
                std::string_view weightStr(m_Text.data() + start, m_Pos - start);
                float w = 0.0f;
                std::from_chars(weightStr.data(), weightStr.data() + weightStr.size(), w);

                weight.boneNames[j] = std::string(boneName);
                weight.weights[j] = w;
                weight.count++;
            }

            m_Pos = lineEnd;
            if (m_Pos < m_Text.size() && m_Text[m_Pos] == '\n')
            {
                m_Pos++;
                m_Line++;
            }
            node.weights.emplace_back(weight);
        }
    }

    void AsciiMdlParser::parseConstraints(DanglyMeshNode& node, int count)
    {
        node.constraints.reserve(count);
        for (int i = 0; i < count; i++)
            node.constraints.emplace_back(readFloat());
    }

    void AsciiMdlParser::expandMesh(MeshData& mesh)
    {
        if (mesh.faces.empty() || mesh.vertices.empty())
            return;

        const auto& oldVertices = mesh.vertices;
        const auto& oldUVs = mesh.uvChannels[0];
        const auto& oldColors = mesh.vertexColors;

        size_t numFaces = mesh.faces.size();
        size_t numNewVerts = numFaces * 3;

        std::vector<glm::vec3> newVertices;
        std::vector<glm::vec2> newUVs;
        std::vector<uint32_t> newColors;
        std::vector<uint16_t> newIndices;
        std::vector<uint16_t> origVertexIndices;

        newVertices.reserve(numNewVerts);
        newUVs.reserve(numNewVerts);
        newIndices.reserve(numNewVerts);
        origVertexIndices.reserve(numNewVerts);
        if (!oldColors.empty())
            newColors.reserve(numNewVerts);

        uint16_t newIndex = 0;
        for (const auto& face : mesh.faces)
        {
            for (int i = 0; i < 3; i++)
            {
                uint16_t vi = face.vertexIndices[i];
                uint16_t ti = face.tvertIndices[i];

                if (vi < oldVertices.size())
                    newVertices.emplace_back(oldVertices[vi]);
                else
                    newVertices.emplace_back(0.0f);

                if (ti < oldUVs.size())
                    newUVs.emplace_back(oldUVs[ti]);
                else
                    newUVs.emplace_back(0.0f);

                if (!oldColors.empty())
                {
                    if (vi < oldColors.size())
                        newColors.emplace_back(oldColors[vi]);
                    else
                        newColors.emplace_back(0xFFFFFFFF);
                }

                origVertexIndices.emplace_back(vi);
                newIndices.emplace_back(newIndex++);
            }
        }

        mesh.vertices = std::move(newVertices);
        mesh.uvChannels[0] = std::move(newUVs);
        mesh.indices = std::move(newIndices);
        mesh.originalVertexIndices = std::move(origVertexIndices);
        if (!newColors.empty())
            mesh.vertexColors = std::move(newColors);

        uint16_t idx = 0;
        for (auto& face : mesh.faces)
        {
            face.vertexIndices[0] = idx++;
            face.vertexIndices[1] = idx++;
            face.vertexIndices[2] = idx++;
            face.tvertIndices[0] = face.vertexIndices[0];
            face.tvertIndices[1] = face.vertexIndices[1];
            face.tvertIndices[2] = face.vertexIndices[2];
        }
    }

} // namespace borealis::nwn::mdl::internal
