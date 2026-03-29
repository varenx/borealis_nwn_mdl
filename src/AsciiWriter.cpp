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
#include <borealis/nwn/mdl/Animation.hpp>
#include <borealis/nwn/mdl/Controller.hpp>
#include <borealis/nwn/mdl/Mesh.hpp>
#include <borealis/nwn/mdl/Node.hpp>
#include <borealis/nwn/mdl/Writer.hpp>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace borealis::nwn::mdl
{
    namespace
    {
        class AsciiMdlWriter
        {
        public:
            AsciiMdlWriter(const Model& model, const WriteOptions& options) :
                m_Model(model), m_Options(options)
            {
                m_Output << std::fixed << std::setprecision(options.floatPrecision);
            }

            auto write() -> std::string
            {
                writeModelHeader();
                writeGeometry();
                writeAnimations();
                m_Output << "donemodel" << m_Newline;
                return m_Output.str();
            }

        private:
            const Model& m_Model;
            WriteOptions m_Options;
            std::ostringstream m_Output;
            std::string m_Newline = "\n";

            // Format a float, removing unnecessary trailing zeros
            auto formatFloat(float value) const -> std::string
            {
                if (value == 0.0f)
                    return "0";

                std::ostringstream ss;
                ss << std::fixed << std::setprecision(m_Options.floatPrecision) << value;
                std::string str = ss.str();

                // Remove trailing zeros after decimal point
                if (str.find('.') != std::string::npos)
                {
                    size_t lastNonZero = str.find_last_not_of('0');
                    if (lastNonZero != std::string::npos)
                    {
                        if (str[lastNonZero] == '.')
                        {
                            str = str.substr(0, lastNonZero);
                        }
                        else
                        {
                            str = str.substr(0, lastNonZero + 1);
                        }
                    }
                }
                return str;
            }

            static auto classificationToString(ModelClassification cls) -> const char*
            {
                switch (cls)
                {
                case ModelClassification::Effect:
                    return "effect";
                case ModelClassification::Tile:
                    return "tile";
                case ModelClassification::Character:
                    return "character";
                case ModelClassification::Door:
                    return "door";
                default:
                    return "unknown";
                }
            }

            void writeModelHeader()
            {
                m_Output << "#BLENDERMODEL ASCII" << m_Newline;
                if (!m_Model.name.empty())
                {
                    m_Output << "# Get with the times, use blender! :)" << m_Newline;
                    m_Output << "filedependency " << m_Model.name << ".blend" << m_Newline;
                }

                m_Output << "newmodel " << m_Model.name << m_Newline;
                m_Output << "setsupermodel " << m_Model.name << " ";
                if (m_Model.superModelName.empty())
                {
                    m_Output << "NULL";
                }
                else
                {
                    m_Output << m_Model.superModelName;
                }
                m_Output << m_Newline;
                if (m_Model.classification != ModelClassification::Unknown)
                {
                    m_Output << "classification " << classificationToString(m_Model.classification)
                             << m_Newline;
                }
                if (m_Model.animationScale != 1.0f)
                {
                    m_Output << "setanimationscale " << formatFloat(m_Model.animationScale)
                             << m_Newline;
                }
                if (!m_Model.fog)
                {
                    m_Output << "ignorefog 1" << m_Newline;
                }
            }

            void writeGeometry()
            {
                if (!m_Model.rootNode)
                    return;

                m_Output << "#MAXGEOM ASCII" << m_Newline;
                m_Output << "beginmodelgeom " << m_Model.name << m_Newline;

                // Write all nodes recursively
                writeNodeRecursive(*m_Model.rootNode, "NULL");

                m_Output << "endmodelgeom " << m_Model.name << m_Newline;
            }

            void writeNodeRecursive(const Node& node, const std::string& parentName)
            {
                writeNode(node, parentName);

                for (const auto& child : node.base().children)
                {
                    writeNodeRecursive(*child, node.base().name);
                }
            }

            void writeNode(const Node& node, const std::string& parentName)
            {
                std::visit(
                    [this, &parentName](const auto& nodeData)
                    {
                        using T = std::decay_t<decltype(nodeData)>;

                        if constexpr (std::is_same_v<T, DummyNode>)
                        {
                            writeNodeImpl(nodeData, "dummy", parentName);
                        }
                        else if constexpr (std::is_same_v<T, LightNode>)
                        {
                            writeNodeImpl(nodeData, "light", parentName);
                        }
                        else if constexpr (std::is_same_v<T, EmitterNode>)
                        {
                            writeNodeImpl(nodeData, "emitter", parentName);
                        }
                        else if constexpr (std::is_same_v<T, CameraNode>)
                        {
                            writeNodeImpl(nodeData, "camera", parentName);
                        }
                        else if constexpr (std::is_same_v<T, ReferenceNode>)
                        {
                            writeNodeImpl(nodeData, "reference", parentName);
                        }
                        else if constexpr (std::is_same_v<T, TriMeshNode>)
                        {
                            writeNodeImpl(nodeData, "trimesh", parentName);
                        }
                        else if constexpr (std::is_same_v<T, SkinMeshNode>)
                        {
                            writeNodeImpl(nodeData, "skin", parentName);
                        }
                        else if constexpr (std::is_same_v<T, AnimMeshNode>)
                        {
                            writeNodeImpl(nodeData, "animmesh", parentName);
                        }
                        else if constexpr (std::is_same_v<T, DanglyMeshNode>)
                        {
                            writeNodeImpl(nodeData, "danglymesh", parentName);
                        }
                        else if constexpr (std::is_same_v<T, AABBMeshNode>)
                        {
                            writeNodeImpl(nodeData, "aabb", parentName);
                        }
                    },
                    node.data);
            }

            void writeNodeBase(const NodeBase& base, const std::string& nodeType,
                               const std::string& parentName)
            {
                m_Output << "node " << nodeType << " " << base.name << m_Newline;
                m_Output << "  parent " << parentName << m_Newline;

                // Position
                if (base.position != glm::vec3(0.0f))
                {
                    m_Output << "  position " << formatFloat(base.position.x) << " "
                             << formatFloat(base.position.y) << " " << formatFloat(base.position.z)
                             << m_Newline;
                }

                // Orientation (convert quaternion to axis-angle)
                if (base.orientation != glm::quat(1.0f, 0.0f, 0.0f, 0.0f))
                {
                    writeOrientation(base.orientation);
                }

                // Scale
                if (base.scale != 1.0f)
                {
                    m_Output << "  scale " << formatFloat(base.scale) << m_Newline;
                }

                // inheritcolor
                if (base.inheritColor != 0)
                {
                    m_Output << "  inheritcolor " << base.inheritColor << m_Newline;
                }
            }

            void writeOrientation(const glm::quat& q)
            {
                // Convert quaternion to axis-angle
                // q = (w, x, y, z), angle = 2 * acos(w), axis = (x, y, z) / sqrt(1 - w^2)
                float w = std::clamp(q.w, -1.0f, 1.0f);
                float angle = 2.0f * std::acos(w);

                glm::vec3 axis(0.0f, 0.0f, 1.0f); // Default axis
                float s = std::sqrt(1.0f - w * w);
                if (s > 0.001f)
                {
                    axis = glm::vec3(q.x / s, q.y / s, q.z / s);
                }

                m_Output << "  orientation " << formatFloat(axis.x) << " " << formatFloat(axis.y)
                         << " " << formatFloat(axis.z) << " " << formatFloat(angle) << m_Newline;
            }

            // Node type implementations
            void writeNodeImpl(const DummyNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const LightNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);

                m_Output << "  color " << formatFloat(node.color.r) << " "
                         << formatFloat(node.color.g) << " " << formatFloat(node.color.b)
                         << m_Newline;
                m_Output << "  radius " << formatFloat(node.radius) << m_Newline;
                m_Output << "  multiplier " << formatFloat(node.multiplier) << m_Newline;

                if (node.flareRadius != 0.0f)
                {
                    m_Output << "  flareradius " << formatFloat(node.flareRadius) << m_Newline;
                }
                if (node.lightPriority != 5)
                {
                    m_Output << "  lightpriority " << node.lightPriority << m_Newline;
                }
                if (node.ambientOnly)
                {
                    m_Output << "  ambientonly 1" << m_Newline;
                }
                if (node.dynamicType != 1)
                {
                    m_Output << "  ndynamictype " << node.dynamicType << m_Newline;
                }
                if (!node.affectDynamic)
                {
                    m_Output << "  affectdynamic 0" << m_Newline;
                }
                if (!node.shadow)
                {
                    m_Output << "  shadow 0" << m_Newline;
                }
                if (node.generateFlare)
                {
                    m_Output << "  lensflares 1" << m_Newline;
                }
                if (!node.fadingLight)
                {
                    m_Output << "  fadinglight 0" << m_Newline;
                }

                // Light flare
                if (!node.flare.textureNames.empty())
                {
                    m_Output << "  flaresizes " << node.flare.sizes.size() << m_Newline;
                    for (float size : node.flare.sizes)
                    {
                        m_Output << "    " << formatFloat(size) << m_Newline;
                    }

                    m_Output << "  flarepositions " << node.flare.positions.size() << m_Newline;
                    for (float position : node.flare.positions)
                    {
                        m_Output << "    " << formatFloat(position) << m_Newline;
                    }

                    m_Output << "  flarecolorshifts " << node.flare.colorShifts.size() << m_Newline;
                    for (auto colorShift : node.flare.colorShifts)
                    {
                        m_Output << "    " << formatFloat(colorShift.r) << " "
                                 << formatFloat(colorShift.g) << " " << formatFloat(colorShift.b)
                                 << m_Newline;
                    }

                    m_Output << "  texturenames " << node.flare.textureNames.size() << m_Newline;
                    for (const auto& tex : node.flare.textureNames)
                    {
                        m_Output << "    " << tex << m_Newline;
                    }
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const EmitterNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);

                // String properties
                m_Output << "  update " << node.update << m_Newline;
                m_Output << "  render " << node.render << m_Newline;
                m_Output << "  blend " << node.blend << m_Newline;
                if (!node.texture.empty())
                {
                    m_Output << "  texture " << node.texture << m_Newline;
                }
                if (!node.chunkName.empty())
                {
                    m_Output << "  chunkname " << node.chunkName << m_Newline;
                }

                // Grid
                if (node.xGrid != 1)
                    m_Output << "  xgrid " << node.xGrid << m_Newline;
                if (node.yGrid != 1)
                    m_Output << "  ygrid " << node.yGrid << m_Newline;

                // Spawn type
                if (node.spawnType != 0)
                    m_Output << "  spawntype " << node.spawnType << m_Newline;

                // Boolean properties
                if (node.twoSidedTex)
                    m_Output << "  twosidedtex 1" << m_Newline;
                if (node.loop)
                    m_Output << "  loop 1" << m_Newline;
                if (node.renderOrder != 0)
                    m_Output << "  renderorder " << node.renderOrder << m_Newline;

                // Emission parameters
                m_Output << "  birthrate " << formatFloat(node.birthRate) << m_Newline;
                m_Output << "  lifeexp " << formatFloat(node.lifeExp) << m_Newline;
                m_Output << "  velocity " << formatFloat(node.velocity) << m_Newline;
                m_Output << "  randvel " << formatFloat(node.randVel) << m_Newline;
                m_Output << "  spread " << formatFloat(node.spread) << m_Newline;
                m_Output << "  particlerot " << formatFloat(node.particleRot) << m_Newline;
                m_Output << "  mass " << formatFloat(node.mass) << m_Newline;

                // Colors
                m_Output << "  colorstart " << formatFloat(node.colorStart.r) << " "
                         << formatFloat(node.colorStart.g) << " " << formatFloat(node.colorStart.b)
                         << m_Newline;
                m_Output << "  colormid " << formatFloat(node.colorMid.r) << " "
                         << formatFloat(node.colorMid.g) << " " << formatFloat(node.colorMid.b)
                         << m_Newline;
                m_Output << "  colorend " << formatFloat(node.colorEnd.r) << " "
                         << formatFloat(node.colorEnd.g) << " " << formatFloat(node.colorEnd.b)
                         << m_Newline;

                // Alpha
                m_Output << "  alphastart " << formatFloat(node.alphaStart) << m_Newline;
                m_Output << "  alphamid " << formatFloat(node.alphaMid) << m_Newline;
                m_Output << "  alphaend " << formatFloat(node.alphaEnd) << m_Newline;

                // Size
                m_Output << "  sizestart " << formatFloat(node.sizeStart) << m_Newline;
                m_Output << "  sizemid " << formatFloat(node.sizeMid) << m_Newline;
                m_Output << "  sizeend " << formatFloat(node.sizeEnd) << m_Newline;

                if (node.sizeStartY != 0.0f || node.sizeMidY != 0.0f || node.sizeEndY != 0.0f)
                {
                    m_Output << "  sizestart_y " << formatFloat(node.sizeStartY) << m_Newline;
                    m_Output << "  sizemid_y " << formatFloat(node.sizeMidY) << m_Newline;
                    m_Output << "  sizeend_y " << formatFloat(node.sizeEndY) << m_Newline;
                }

                // Percentages
                m_Output << "  percentstart " << formatFloat(node.percentStart) << m_Newline;
                m_Output << "  percentmid " << formatFloat(node.percentMid) << m_Newline;
                m_Output << "  percentend " << formatFloat(node.percentEnd) << m_Newline;

                // Emitter dimensions
                m_Output << "  xsize " << formatFloat(node.xSize) << m_Newline;
                m_Output << "  ysize " << formatFloat(node.ySize) << m_Newline;

                // Sprite animation
                if (node.fps != 0.0f)
                    m_Output << "  fps " << formatFloat(node.fps) << m_Newline;
                if (node.frameStart != 0.0f)
                    m_Output << "  framestart " << formatFloat(node.frameStart) << m_Newline;
                if (node.frameEnd != 0.0f)
                    m_Output << "  frameend " << formatFloat(node.frameEnd) << m_Newline;

                // Physics
                if (node.bounceCo != 0.0f)
                    m_Output << "  bounce_co " << formatFloat(node.bounceCo) << m_Newline;
                if (node.grav != 0.0f)
                    m_Output << "  grav " << formatFloat(node.grav) << m_Newline;
                if (node.drag != 0.0f)
                    m_Output << "  drag " << formatFloat(node.drag) << m_Newline;
                if (node.threshold != 0.0f)
                    m_Output << "  threshold " << formatFloat(node.threshold) << m_Newline;

                // Point-to-point
                if (node.p2pBezier2 != 0.0f)
                    m_Output << "  p2p_bezier2 " << formatFloat(node.p2pBezier2) << m_Newline;
                if (node.p2pBezier3 != 0.0f)
                    m_Output << "  p2p_bezier3 " << formatFloat(node.p2pBezier3) << m_Newline;
                if (node.combineTime != 0.0f)
                    m_Output << "  combinetime " << formatFloat(node.combineTime) << m_Newline;

                // Lightning
                if (node.lightningDelay != 0.0f)
                    m_Output << "  lightningdelay " << formatFloat(node.lightningDelay)
                             << m_Newline;
                if (node.lightningRadius != 0.0f)
                    m_Output << "  lightningradius " << formatFloat(node.lightningRadius)
                             << m_Newline;
                if (node.lightningScale != 0.0f)
                    m_Output << "  lightningscale " << formatFloat(node.lightningScale)
                             << m_Newline;

                // Other
                if (node.deadSpace != 0.0f)
                    m_Output << "  deadspace " << formatFloat(node.deadSpace) << m_Newline;
                if (node.blastRadius != 0.0f)
                    m_Output << "  blastradius " << formatFloat(node.blastRadius) << m_Newline;
                if (node.blastLength != 0.0f)
                    m_Output << "  blastlength " << formatFloat(node.blastLength) << m_Newline;
                if (node.blurLength != 0.0f)
                    m_Output << "  blurlength " << formatFloat(node.blurLength) << m_Newline;

                // Flags
                writeEmitterFlags(node.flags);

                m_Output << "endnode" << m_Newline;
            }

            void writeEmitterFlags(uint32_t flags)
            {
                if (flags & static_cast<uint32_t>(EmitterFlags::P2P))
                    m_Output << "  p2p 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::P2PSel))
                    m_Output << "  p2p_sel 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::AffectedByWind))
                    m_Output << "  affectedbywind 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::IsTinted))
                    m_Output << "  m_istinted 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::Bounce))
                    m_Output << "  bounce 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::Random))
                    m_Output << "  random 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::Inherit))
                    m_Output << "  inherit 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::InheritVel))
                    m_Output << "  inheritvel 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::InheritLocal))
                    m_Output << "  inherit_local 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::Splat))
                    m_Output << "  splat 1" << m_Newline;
                if (flags & static_cast<uint32_t>(EmitterFlags::InheritPart))
                    m_Output << "  inherit_part 1" << m_Newline;
            }

            void writeNodeImpl(const CameraNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const ReferenceNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);

                if (!node.refModel.empty())
                {
                    m_Output << "  refmodel " << node.refModel << m_Newline;
                }
                if (node.reattachable)
                {
                    m_Output << "  reattachable 1" << m_Newline;
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const TriMeshNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                writeMeshData(node.mesh);
                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const SkinMeshNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                writeMeshData(node.mesh);

                // Weights
                if (!node.weights.empty())
                {
                    m_Output << "  weights " << node.weights.size() << m_Newline;
                    for (const auto& w : node.weights)
                    {
                        m_Output << "   ";
                        for (int i = 0; i < w.count; ++i)
                        {
                            m_Output << " " << w.boneNames[i] << " " << formatFloat(w.weights[i]);
                        }
                        m_Output << m_Newline;
                    }
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const AnimMeshNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                writeMeshData(node.mesh);

                if (node.samplePeriod != 0.0f)
                {
                    m_Output << "  sampleperiod " << formatFloat(node.samplePeriod) << m_Newline;
                }

                // Animation vertex sets
                if (node.vertexSetCount > 0 && !node.animVertices.empty())
                {
                    size_t vertsPerSet = node.mesh.vertices.size();
                    for (uint32_t set = 0;
                         set < node.vertexSetCount && set * vertsPerSet < node.animVertices.size();
                         ++set)
                    {
                        m_Output << "  animverts " << vertsPerSet << m_Newline;
                        for (size_t i = 0; i < vertsPerSet; ++i)
                        {
                            size_t idx = set * vertsPerSet + i;
                            if (idx < node.animVertices.size())
                            {
                                m_Output << "    " << formatFloat(node.animVertices[idx].x) << " "
                                         << formatFloat(node.animVertices[idx].y) << " "
                                         << formatFloat(node.animVertices[idx].z) << m_Newline;
                            }
                        }
                    }
                }

                // Animation UV sets
                if (node.textureSetCount > 0 && !node.animTexCoords.empty())
                {
                    size_t tvertsPerSet = node.mesh.uvChannels[0].size();
                    for (uint32_t set = 0; set < node.textureSetCount &&
                         set * tvertsPerSet < node.animTexCoords.size();
                         ++set)
                    {
                        m_Output << "  animtverts " << tvertsPerSet << m_Newline;
                        for (size_t i = 0; i < tvertsPerSet; ++i)
                        {
                            size_t idx = set * tvertsPerSet + i;
                            if (idx < node.animTexCoords.size())
                            {
                                m_Output << "    " << formatFloat(node.animTexCoords[idx].x) << " "
                                         << formatFloat(node.animTexCoords[idx].y) << " 0"
                                         << m_Newline;
                            }
                        }
                    }
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const DanglyMeshNode& node, const std::string& type,
                               const std::string& parent)
            {
                writeNodeBase(node, type, parent);
                writeMeshData(node.mesh);

                m_Output << "  period " << formatFloat(node.period) << m_Newline;
                m_Output << "  tightness " << formatFloat(node.tightness) << m_Newline;
                m_Output << "  displacement " << formatFloat(node.displacement) << m_Newline;

                if (!node.constraints.empty())
                {
                    m_Output << "  constraints " << node.constraints.size() << m_Newline;
                    for (float c : node.constraints)
                    {
                        m_Output << "    " << formatFloat(c) << m_Newline;
                    }
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeNodeImpl(const AABBMeshNode& node, const std::string& type,
                               const std::string& parent)
            {
                // AABB nodes only contain: parent, position, orientation, verts, faces, aabb
                m_Output << "node " << type << " " << node.name << m_Newline;
                m_Output << "  parent " << parent << m_Newline;
                m_Output << "  position 0.00000 0.00000 0.00000" << m_Newline;
                m_Output << "  orientation 0.00000 1.00000 0.00000 0.00000" << m_Newline;

                // Vertices
                const auto& mesh = node.mesh;
                if (!mesh.vertices.empty())
                {
                    m_Output << "  verts " << mesh.vertices.size() << m_Newline;
                    for (const auto& v : mesh.vertices)
                    {
                        m_Output << "    " << formatFloat(v.x) << " " << formatFloat(v.y) << " "
                                 << formatFloat(v.z) << m_Newline;
                    }
                }

                // Faces
                if (!mesh.faces.empty())
                {
                    m_Output << "  faces " << mesh.faces.size() << m_Newline;
                    for (const auto& f : mesh.faces)
                    {
                        m_Output << "    " << f.vertexIndices[0] << " " << f.vertexIndices[1] << " "
                                 << f.vertexIndices[2] << " 1 " << f.tvertIndices[0] << " "
                                 << f.tvertIndices[1] << " " << f.tvertIndices[2] << " "
                                 << f.surfaceMaterial << m_Newline;
                    }
                }

                // AABB tree — root entry must be on the same line as the aabb keyword
                if (node.aabbTree)
                {
                    writeAABBRoot(*node.aabbTree);
                }

                m_Output << "endnode" << m_Newline;
            }

            void writeAABBRoot(const AABBEntry& entry)
            {
                // Root node: "  aabb" followed by data on the same line
                m_Output << "  aabb"
                         << "  " << formatFloat(entry.boundMin.x) << " "
                         << formatFloat(entry.boundMin.y) << " " << formatFloat(entry.boundMin.z)
                         << "  " << formatFloat(entry.boundMax.x) << " "
                         << formatFloat(entry.boundMax.y) << " " << formatFloat(entry.boundMax.z)
                         << " ";
                if (entry.leafFace != 0xFFFFFFFF)
                {
                    m_Output << entry.leafFace << m_Newline;
                }
                else
                {
                    m_Output << "-1" << m_Newline;
                    if (entry.left)
                        writeAABBEntry(*entry.left);
                    if (entry.right)
                        writeAABBEntry(*entry.right);
                }
            }

            void writeAABBEntry(const AABBEntry& entry)
            {
                // Child nodes
                m_Output << "      " << formatFloat(entry.boundMin.x) << " "
                         << formatFloat(entry.boundMin.y) << " " << formatFloat(entry.boundMin.z)
                         << "  " << formatFloat(entry.boundMax.x) << " "
                         << formatFloat(entry.boundMax.y) << " " << formatFloat(entry.boundMax.z)
                         << " ";
                if (entry.leafFace != 0xFFFFFFFF)
                {
                    m_Output << entry.leafFace << m_Newline;
                }
                else
                {
                    m_Output << "-1" << m_Newline;
                    if (entry.left)
                        writeAABBEntry(*entry.left);
                    if (entry.right)
                        writeAABBEntry(*entry.right);
                }
            }

            void writeMeshData(const MeshData& mesh)
            {
                // Material properties
                writeMaterial(mesh.material);

                // Vertices
                if (!mesh.vertices.empty())
                {
                    m_Output << "  verts " << mesh.vertices.size() << m_Newline;
                    for (const auto& v : mesh.vertices)
                    {
                        m_Output << "    " << formatFloat(v.x) << " " << formatFloat(v.y) << " "
                                 << formatFloat(v.z) << m_Newline;
                    }
                }

                // Texture vertices (UV channel 0)
                if (!mesh.uvChannels[0].empty())
                {
                    m_Output << "  tverts " << mesh.uvChannels[0].size() << m_Newline;
                    for (const auto& uv : mesh.uvChannels[0])
                    {
                        m_Output << "    " << formatFloat(uv.x) << " " << formatFloat(uv.y) << " 0"
                                 << m_Newline;
                    }
                }

                // Additional UV channels
                if (!mesh.uvChannels[1].empty())
                {
                    m_Output << "  tverts1 " << mesh.uvChannels[1].size() << m_Newline;
                    for (const auto& uv : mesh.uvChannels[1])
                    {
                        m_Output << "    " << formatFloat(uv.x) << " " << formatFloat(uv.y) << " 0"
                                 << m_Newline;
                    }
                }

                // Vertex colors
                if (!mesh.vertexColors.empty())
                {
                    m_Output << "  colors " << mesh.vertexColors.size() << m_Newline;
                    for (uint32_t c : mesh.vertexColors)
                    {
                        float r = ((c >> 0) & 0xFF) / 255.0f;
                        float g = ((c >> 8) & 0xFF) / 255.0f;
                        float b = ((c >> 16) & 0xFF) / 255.0f;
                        m_Output << "    " << formatFloat(r) << " " << formatFloat(g) << " "
                                 << formatFloat(b) << m_Newline;
                    }
                }

                // Faces
                if (!mesh.faces.empty())
                {
                    m_Output << "  faces " << mesh.faces.size() << m_Newline;
                    for (const auto& f : mesh.faces)
                    {
                        // vertex indices, smooth group (1), texture vertex indices, surface
                        // material
                        m_Output << "    " << f.vertexIndices[0] << " " << f.vertexIndices[1] << " "
                                 << f.vertexIndices[2] << " 1 " << f.tvertIndices[0] << " "
                                 << f.tvertIndices[1] << " " << f.tvertIndices[2] << " "
                                 << f.surfaceMaterial << m_Newline;
                    }
                }
            }

            void writeMaterial(const MeshMaterial& mat)
            {
                // Bitmap (first texture)
                if (!mat.textures[0].empty() && mat.textures[0] != "null")
                {
                    m_Output << "  bitmap " << mat.textures[0] << m_Newline;
                }
                else
                {
                    m_Output << "  bitmap null" << m_Newline;
                }

                // Colors
                m_Output << "  diffuse " << formatFloat(mat.diffuse.r) << " "
                         << formatFloat(mat.diffuse.g) << " " << formatFloat(mat.diffuse.b)
                         << m_Newline;
                m_Output << "  ambient " << formatFloat(mat.ambient.r) << " "
                         << formatFloat(mat.ambient.g) << " " << formatFloat(mat.ambient.b)
                         << m_Newline;
                m_Output << "  specular " << formatFloat(mat.specular.r) << " "
                         << formatFloat(mat.specular.g) << " " << formatFloat(mat.specular.b)
                         << m_Newline;
                m_Output << "  shininess " << formatFloat(mat.shininess) << m_Newline;

                if (!mat.render)
                {
                    m_Output << "  render 0" << m_Newline;
                }
                if (!mat.shadow)
                {
                    m_Output << "  shadow 0" << m_Newline;
                }
                if (mat.beaming)
                {
                    m_Output << "  beaming 1" << m_Newline;
                }
                if (mat.rotatetexture)
                {
                    m_Output << "  rotatetexture 1" << m_Newline;
                }
                if (mat.transparencyHint != 0)
                {
                    m_Output << "  transparencyhint " << mat.transparencyHint << m_Newline;
                }
                if (mat.tileFade != 0)
                {
                    m_Output << "  tilefade " << mat.tileFade << m_Newline;
                }

                if (!mat.materialName.empty())
                {
                    m_Output << "  materialname " << mat.materialName << m_Newline;
                }
            }

            void writeAnimations()
            {
                for (const auto& anim : m_Model.animations)
                {
                    writeAnimation(anim);
                }
            }

            void writeAnimation(const Animation& anim)
            {
                m_Output << "newanim " << anim.name << " " << m_Model.name << m_Newline;
                m_Output << "  length " << formatFloat(anim.length) << m_Newline;
                m_Output << "  transtime " << formatFloat(anim.transitionTime) << m_Newline;

                if (!anim.animRoot.empty())
                {
                    m_Output << "  animroot " << anim.animRoot << m_Newline;
                }

                // Events
                for (const auto& event : anim.events)
                {
                    m_Output << "  event " << formatFloat(event.time) << " " << event.name
                             << m_Newline;
                }

                // Animation nodes
                if (anim.rootNode)
                {
                    writeAnimationNodeRecursive(*anim.rootNode, "NULL");
                }

                m_Output << "doneanim " << anim.name << " " << m_Model.name << m_Newline;
            }

            void writeAnimationNodeRecursive(const Node& node, const std::string& parentName)
            {
                writeAnimationNode(node, parentName);

                for (const auto& child : node.base().children)
                {
                    writeAnimationNodeRecursive(*child, node.base().name);
                }
            }

            void writeAnimationNode(const Node& node, const std::string& parentName)
            {
                const NodeBase& base = node.base();

                // Determine node type name
                const char* typeName = nodeTypeName(node.type);

                m_Output << "  node " << typeName << " " << base.name << m_Newline;
                m_Output << "    parent " << parentName << m_Newline;

                // Write controller keys
                writeControllerKeys(base);

                // Write emitter controller keys if this is an emitter
                if (node.type == NodeType::Emitter)
                {
                    const auto& emitter = std::get<EmitterNode>(node.data);
                    writeEmitterControllerKeys(emitter);
                }

                m_Output << "  endnode" << m_Newline;
            }

            void writeControllerKeys(const NodeBase& base)
            {
                // Position keys
                if (base.positionController && !base.positionController->keyframes.empty())
                {
                    const auto& kf = base.positionController->keyframes;
                    m_Output << "    positionkey " << kf.size() << m_Newline;
                    for (const auto& k : kf)
                    {
                        m_Output << "      " << formatFloat(k.time) << " " << formatFloat(k.value.x)
                                 << " " << formatFloat(k.value.y) << " " << formatFloat(k.value.z)
                                 << m_Newline;
                    }
                }

                // Orientation keys
                if (base.orientationController && !base.orientationController->keyframes.empty())
                {
                    const auto& kf = base.orientationController->keyframes;
                    m_Output << "    orientationkey " << kf.size() << m_Newline;
                    for (const auto& k : kf)
                    {
                        // Convert quaternion to axis-angle
                        float w = std::clamp(k.value.w, -1.0f, 1.0f);
                        float angle = 2.0f * std::acos(w);
                        glm::vec3 axis(0.0f, 0.0f, 1.0f);
                        float s = std::sqrt(1.0f - w * w);
                        if (s > 0.001f)
                        {
                            axis = glm::vec3(k.value.x / s, k.value.y / s, k.value.z / s);
                        }

                        m_Output << "      " << formatFloat(k.time) << " " << formatFloat(axis.x)
                                 << " " << formatFloat(axis.y) << " " << formatFloat(axis.z) << " "
                                 << formatFloat(angle) << m_Newline;
                    }
                }

                if (base.scaleController && !base.scaleController->keyframes.empty())
                {
                    const auto& kf = base.scaleController->keyframes;
                    m_Output << "    scalekey " << kf.size() << m_Newline;
                    for (const auto& k : kf)
                    {
                        m_Output << "      " << formatFloat(k.time) << " " << formatFloat(k.value)
                                 << m_Newline;
                    }
                }
            }

            void writeEmitterControllerKeys(const EmitterNode& emitter)
            {
                if (emitter.birthRateController && !emitter.birthRateController->keyframes.empty())
                {
                    writeFloatControllerKey("birthratekey", emitter.birthRateController->keyframes);
                }

                if (emitter.lifeExpController && !emitter.lifeExpController->keyframes.empty())
                {
                    writeFloatControllerKey("lifeexpkey", emitter.lifeExpController->keyframes);
                }

                if (emitter.velocityController && !emitter.velocityController->keyframes.empty())
                {
                    writeFloatControllerKey("velocitykey", emitter.velocityController->keyframes);
                }

                if (emitter.alphaStartController &&
                    !emitter.alphaStartController->keyframes.empty())
                {
                    writeFloatControllerKey("alphastartkey",
                                            emitter.alphaStartController->keyframes);
                }
                if (emitter.alphaMidController && !emitter.alphaMidController->keyframes.empty())
                {
                    writeFloatControllerKey("alphamidkey", emitter.alphaMidController->keyframes);
                }
                if (emitter.alphaEndController && !emitter.alphaEndController->keyframes.empty())
                {
                    writeFloatControllerKey("alphaendkey", emitter.alphaEndController->keyframes);
                }

                if (emitter.sizeStartController && !emitter.sizeStartController->keyframes.empty())
                {
                    writeFloatControllerKey("sizestartkey", emitter.sizeStartController->keyframes);
                }
                if (emitter.sizeMidController && !emitter.sizeMidController->keyframes.empty())
                {
                    writeFloatControllerKey("sizemidkey", emitter.sizeMidController->keyframes);
                }
                if (emitter.sizeEndController && !emitter.sizeEndController->keyframes.empty())
                {
                    writeFloatControllerKey("sizeendkey", emitter.sizeEndController->keyframes);
                }

                // Color keys
                if (emitter.colorStartController &&
                    !emitter.colorStartController->keyframes.empty())
                {
                    writeColorControllerKey("colorstartkey",
                                            emitter.colorStartController->keyframes);
                }
                if (emitter.colorMidController && !emitter.colorMidController->keyframes.empty())
                {
                    writeColorControllerKey("colormidkey", emitter.colorMidController->keyframes);
                }
                if (emitter.colorEndController && !emitter.colorEndController->keyframes.empty())
                {
                    writeColorControllerKey("colorendkey", emitter.colorEndController->keyframes);
                }
            }

            void writeFloatControllerKey(const char* name,
                                         const std::vector<FloatKeyframe>& keyframes)
            {
                m_Output << "    " << name << " " << keyframes.size() << m_Newline;
                for (const auto& k : keyframes)
                {
                    m_Output << "      " << formatFloat(k.time) << " " << formatFloat(k.value)
                             << m_Newline;
                }
            }

            void writeColorControllerKey(const char* name,
                                         const std::vector<ColorKeyframe>& keyframes)
            {
                m_Output << "    " << name << " " << keyframes.size() << m_Newline;
                for (const auto& k : keyframes)
                {
                    m_Output << "      " << formatFloat(k.time) << " " << formatFloat(k.value.r)
                             << " " << formatFloat(k.value.g) << " " << formatFloat(k.value.b)
                             << m_Newline;
                }
            }
        };

    } // namespace

    auto writeAscii(const Model& model, const WriteOptions& options) -> Result<std::string>
    {
        AsciiMdlWriter writer(model, options);
        return writer.write();
    }

} // namespace borealis::nwn::mdl
