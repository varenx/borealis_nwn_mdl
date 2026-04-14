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
#include "borealis/nwn/mdl/Writer.hpp"

#include <algorithm>
#include <cstring>
#include <variant>

#include "internal/MdlStructures.hpp"

namespace borealis::nwn::mdl
{

    using namespace internal;

    namespace
    {
        constexpr uint32_t UNSET_TOKEN = 0xFFFFFFFFu;

        // Fixed proxy-struct sizes from the NWN MDL v5 spec.
        constexpr uint32_t kModelHeaderSize = sizeof(ModelHeader);
        constexpr uint32_t kAnimHeaderSize = sizeof(AnimationHeader);
        constexpr uint32_t kNodeHeaderSize = sizeof(NodeHeader);
        constexpr uint32_t kMeshHeaderSize = sizeof(MeshHeader);
        constexpr uint32_t kSkinHeaderSize = sizeof(SkinMeshHeader);
        constexpr uint32_t kAnimMeshHeaderSize = sizeof(AnimMeshHeader);
        constexpr uint32_t kDanglyHeaderSize = sizeof(DanglyMeshHeader);
        constexpr uint32_t kAABBMeshHeaderSize = sizeof(AABBMeshHeader);
        constexpr uint32_t kLightHeaderSize = sizeof(LightNodeData);
        constexpr uint32_t kEmitterHeaderSize = sizeof(EmitterNodeData);
        constexpr uint32_t kReferenceHeaderSize = sizeof(ReferenceNodeData);

        class BinaryWriter
        {
        public:
            auto write(const Model& model) -> Result<std::vector<std::byte>>;

        private:
            std::vector<uint8_t> m_Core;
            std::vector<uint8_t> m_Volatile;

            // --- low-level helpers ---

            auto reserveCore(uint32_t n) -> uint32_t
            {
                const uint32_t pos = static_cast<uint32_t>(m_Core.size());
                m_Core.resize(pos + n, 0);
                return pos;
            }

            auto reserveVolatile(uint32_t n) -> uint32_t
            {
                const uint32_t pos = static_cast<uint32_t>(m_Volatile.size());
                m_Volatile.resize(pos + n, 0);
                return pos;
            }

            template <typename T>
            static void patch(std::vector<uint8_t>& buf, uint32_t offset, const T& value)
            {
                std::memcpy(buf.data() + offset, &value, sizeof(T));
            }

            template <typename T>
            static auto readRef(std::vector<uint8_t>& buf, uint32_t offset) -> T&
            {
                return *reinterpret_cast<T*>(buf.data() + offset);
            }

            // Write a null-terminated, zero-padded fixed-width string.
            static void writeFixedString(char* dst, size_t capacity, const std::string& s)
            {
                std::memset(dst, 0, capacity);
                const size_t copy = std::min(s.size(), capacity == 0 ? 0 : capacity - 1);
                if (copy > 0)
                    std::memcpy(dst, s.data(), copy);
            }

            static auto makeArrayHeader(uint32_t offset, uint32_t count) -> ArrayHeader
            {
                return ArrayHeader{offset, count, count};
            }

            // --- volatile layout ---

            // Offsets into the volatile block for a single mesh.
            struct MeshVolatileLayout
            {
                uint32_t verts{UNSET_TOKEN};
                uint32_t tverts[4]{UNSET_TOKEN, UNSET_TOKEN, UNSET_TOKEN, UNSET_TOKEN};
                uint32_t normals{UNSET_TOKEN};
                uint32_t indices{UNSET_TOKEN};
                uint32_t tangents{UNSET_TOKEN};
                uint32_t handedness{UNSET_TOKEN};
                uint32_t colors{UNSET_TOKEN};
                uint32_t skinWeights{UNSET_TOKEN};
                uint32_t skinBoneRefs{UNSET_TOKEN};
            };

            // Compute the volatile-block layout for a mesh and append the
            // bytes. Returns the layout with offsets populated.
            auto appendMeshVolatile(const MeshData& mesh, bool isSkin,
                                    const std::vector<float>& skinWeights,
                                    const std::vector<int16_t>& skinBoneRefs)
                -> MeshVolatileLayout;

            // --- core layout ---

            // Append a proxy list's element bytes and return its ArrayHeader.
            template <typename T>
            auto appendCoreList(const std::vector<T>& elements) -> ArrayHeader
            {
                if (elements.empty())
                    return makeArrayHeader(0, 0);
                const uint32_t offset = reserveCore(
                    static_cast<uint32_t>(sizeof(T) * elements.size()));
                std::memcpy(m_Core.data() + offset, elements.data(),
                            sizeof(T) * elements.size());
                return makeArrayHeader(offset, static_cast<uint32_t>(elements.size()));
            }

            // Emit a node sub-tree. Returns the core-block byte offset of the
            // node's fixed header.
            auto emitNode(const Node* node) -> uint32_t;

            // Emit an animation's node tree and return the ProxyAnimation
            // struct's core-block offset.
            auto emitAnimation(const Animation& anim, const std::string& modelName) -> uint32_t;

            // Controllers
            void emitControllers(const Node* node, ArrayHeader& keysHeader,
                                 ArrayHeader& dataHeader);
            void emitLightControllerFields(const LightNode& light,
                                           std::vector<ControllerKeyData>& keys,
                                           std::vector<float>& data);
            void emitEmitterControllerFields(const EmitterNode& emitter,
                                             std::vector<ControllerKeyData>& keys,
                                             std::vector<float>& data);

            // AABB tree
            auto emitAABBTree(const AABBEntry* entry) -> uint32_t;

            // Type-specific mesh emitters — fill the extension-specific fields
            // into the buffer at `nodeOffset`.
            void fillMeshHeader(MeshHeader& h, const MeshData& mesh,
                                const MeshVolatileLayout& layout);
        };

        auto BinaryWriter::appendMeshVolatile(const MeshData& mesh, bool isSkin,
                                              const std::vector<float>& skinWeights,
                                              const std::vector<int16_t>& skinBoneRefs)
            -> MeshVolatileLayout
        {
            MeshVolatileLayout layout;
            const uint32_t N = static_cast<uint32_t>(mesh.vertices.size());
            if (N == 0)
                return layout;

            // Per spec: vertices → UVs → normals → indices → tangents →
            // handedness → colours. For skin, weights/boneRefs follow.
            layout.verts = reserveVolatile(N * sizeof(Vec3));
            for (uint32_t i = 0; i < N; ++i)
            {
                Vec3 v{mesh.vertices[i].x, mesh.vertices[i].y, mesh.vertices[i].z};
                std::memcpy(m_Volatile.data() + layout.verts + i * sizeof(Vec3), &v,
                            sizeof(Vec3));
            }

            for (int ch = 0; ch < 4; ++ch)
            {
                if (mesh.uvChannels[ch].size() == N)
                {
                    layout.tverts[ch] = reserveVolatile(N * sizeof(Vec2));
                    for (uint32_t i = 0; i < N; ++i)
                    {
                        Vec2 uv{mesh.uvChannels[ch][i].x, mesh.uvChannels[ch][i].y};
                        std::memcpy(m_Volatile.data() + layout.tverts[ch] +
                                        i * sizeof(Vec2),
                                    &uv, sizeof(Vec2));
                    }
                }
            }

            if (mesh.normals.size() == N)
            {
                layout.normals = reserveVolatile(N * sizeof(Vec3));
                for (uint32_t i = 0; i < N; ++i)
                {
                    Vec3 v{mesh.normals[i].x, mesh.normals[i].y, mesh.normals[i].z};
                    std::memcpy(m_Volatile.data() + layout.normals + i * sizeof(Vec3),
                                &v, sizeof(Vec3));
                }
            }

            if (!mesh.indices.empty())
            {
                layout.indices = reserveVolatile(
                    static_cast<uint32_t>(sizeof(uint16_t) * mesh.indices.size()));
                std::memcpy(m_Volatile.data() + layout.indices, mesh.indices.data(),
                            sizeof(uint16_t) * mesh.indices.size());
            }

            if (mesh.tangents.size() == N)
            {
                layout.tangents = reserveVolatile(N * 3 * sizeof(float));
                for (uint32_t i = 0; i < N; ++i)
                {
                    const float v[3] = {mesh.tangents[i].x, mesh.tangents[i].y,
                                        mesh.tangents[i].z};
                    std::memcpy(m_Volatile.data() + layout.tangents + i * 3 * sizeof(float),
                                v, 3 * sizeof(float));
                }
            }

            if (mesh.handedness.size() == N)
            {
                layout.handedness = reserveVolatile(N * sizeof(float));
                std::memcpy(m_Volatile.data() + layout.handedness, mesh.handedness.data(),
                            N * sizeof(float));
            }

            if (mesh.vertexColors.size() == N)
            {
                layout.colors = reserveVolatile(N * sizeof(uint32_t));
                std::memcpy(m_Volatile.data() + layout.colors, mesh.vertexColors.data(),
                            N * sizeof(uint32_t));
            }

            if (isSkin && skinWeights.size() == N * 4 && skinBoneRefs.size() == N * 4)
            {
                layout.skinWeights = reserveVolatile(N * 4 * sizeof(float));
                std::memcpy(m_Volatile.data() + layout.skinWeights, skinWeights.data(),
                            N * 4 * sizeof(float));

                layout.skinBoneRefs = reserveVolatile(N * 4 * sizeof(int16_t));
                std::memcpy(m_Volatile.data() + layout.skinBoneRefs, skinBoneRefs.data(),
                            N * 4 * sizeof(int16_t));
            }

            return layout;
        }

        void BinaryWriter::fillMeshHeader(MeshHeader& h, const MeshData& mesh,
                                          const MeshVolatileLayout& layout)
        {
            h.boundMin = {mesh.boundingBoxMin.x, mesh.boundingBoxMin.y, mesh.boundingBoxMin.z};
            h.boundMax = {mesh.boundingBoxMax.x, mesh.boundingBoxMax.y, mesh.boundingBoxMax.z};
            h.radius = mesh.radius;
            h.average = {mesh.averagePoint.x, mesh.averagePoint.y, mesh.averagePoint.z};
            h.diffuse = {mesh.material.diffuse.x, mesh.material.diffuse.y,
                         mesh.material.diffuse.z};
            h.ambient = {mesh.material.ambient.x, mesh.material.ambient.y,
                         mesh.material.ambient.z};
            h.specular = {mesh.material.specular.x, mesh.material.specular.y,
                          mesh.material.specular.z};
            h.shininess = mesh.material.shininess;
            h.shadow = mesh.material.shadow ? 1u : 0u;
            h.beaming = mesh.material.beaming ? 1u : 0u;
            h.render = mesh.material.render ? 1u : 0u;
            h.transparencyHint = mesh.material.transparencyHint;
            h.renderHint = 0;
            for (int i = 0; i < 3; ++i)
                writeFixedString(h.textures[i], sizeof(h.textures[i]),
                                 mesh.material.textures[i]);
            writeFixedString(h.materialName, sizeof(h.materialName),
                             mesh.material.materialName);
            h.tileFade = mesh.material.tileFade;

            h.vertexIndices = makeArrayHeader(0, 0);
            h.leftOverFaces = makeArrayHeader(0, 0);
            h.vertexIndicesCount = makeArrayHeader(0, 0);
            h.rawVertexIndices = makeArrayHeader(0, 0); // patched below if indices exist
            h.something3Offset = UNSET_TOKEN;
            h.something3Count = 0;
            h.triangleMode = static_cast<uint8_t>(mesh.triangleMode);

            h.tempMeshData = 0;
            h.vertsOffset = layout.verts;
            h.vertexCount = static_cast<uint16_t>(mesh.vertices.size());
            h.textureCount = 0;
            for (int ch = 0; ch < 4; ++ch)
            {
                h.tvertsOffset[ch] = layout.tverts[ch];
                if (layout.tverts[ch] != UNSET_TOKEN)
                    h.textureCount = static_cast<uint16_t>(ch + 1);
            }
            h.normalsOffset = layout.normals;
            h.colorsOffset = layout.colors;
            h.tangentBasisRow1Token = UNSET_TOKEN;
            h.tangentBasisRow2Token = UNSET_TOKEN;
            h.tangentBasisRow3Token = UNSET_TOKEN;
            h.tangentToken = layout.tangents;
            h.halfAngleToken = UNSET_TOKEN;
            h.handednessToken = layout.handedness;
            h.lightMapped = 0;
            h.rotateTexture = mesh.material.rotatetexture ? 1u : 0u;
            h.faceNormalSumDiv2 = 0.0f;
            h.unknown1 = 0;
        }

        void BinaryWriter::emitControllers(const Node* node, ArrayHeader& keysHeader,
                                           ArrayHeader& dataHeader)
        {
            std::vector<ControllerKeyData> keys;
            std::vector<float> data;

            auto addTimes = [&](size_t count, auto getter) -> int16_t
            {
                const int16_t off = static_cast<int16_t>(data.size());
                for (size_t i = 0; i < count; ++i)
                    data.push_back(getter(i));
                return off;
            };

            const auto& base = node->base();

            // Position
            if (base.positionController && !base.positionController->keyframes.empty())
            {
                const auto& pc = *base.positionController;
                const size_t n = pc.keyframes.size();
                const bool bezier = pc.isBezier;
                const int columns = bezier ? 3 + 0x10 : 3;
                const int16_t keyOff =
                    addTimes(n, [&](size_t i) { return pc.keyframes[i].time; });
                const int16_t dataOff = static_cast<int16_t>(data.size());
                for (size_t i = 0; i < n; ++i)
                {
                    const auto& k = pc.keyframes[i];
                    data.push_back(k.value.x);
                    data.push_back(k.value.y);
                    data.push_back(k.value.z);
                    if (bezier)
                    {
                        data.push_back(k.inTangent.x);
                        data.push_back(k.inTangent.y);
                        data.push_back(k.inTangent.z);
                        data.push_back(k.outTangent.x);
                        data.push_back(k.outTangent.y);
                        data.push_back(k.outTangent.z);
                    }
                }
                keys.push_back(ControllerKeyData{
                    static_cast<int32_t>(ControllerType::Position),
                    static_cast<int16_t>(n), keyOff, dataOff,
                    static_cast<int8_t>(columns), 0});
            }

            // Orientation
            if (base.orientationController && !base.orientationController->keyframes.empty())
            {
                const auto& oc = *base.orientationController;
                const size_t n = oc.keyframes.size();
                const int16_t keyOff =
                    addTimes(n, [&](size_t i) { return oc.keyframes[i].time; });
                const int16_t dataOff = static_cast<int16_t>(data.size());
                for (size_t i = 0; i < n; ++i)
                {
                    const auto& q = oc.keyframes[i].value;
                    // Binary quaternion layout is x y z w.
                    data.push_back(q.x);
                    data.push_back(q.y);
                    data.push_back(q.z);
                    data.push_back(q.w);
                }
                keys.push_back(ControllerKeyData{
                    static_cast<int32_t>(ControllerType::Orientation),
                    static_cast<int16_t>(n), keyOff, dataOff, 4, 0});
            }

            // Scale
            if (base.scaleController && !base.scaleController->keyframes.empty())
            {
                const auto& sc = *base.scaleController;
                const size_t n = sc.keyframes.size();
                const bool bezier = sc.isBezier;
                const int columns = bezier ? 1 + 0x10 : 1;
                const int16_t keyOff =
                    addTimes(n, [&](size_t i) { return sc.keyframes[i].time; });
                const int16_t dataOff = static_cast<int16_t>(data.size());
                for (size_t i = 0; i < n; ++i)
                {
                    const auto& k = sc.keyframes[i];
                    data.push_back(k.value);
                    if (bezier)
                    {
                        data.push_back(k.inTangent);
                        data.push_back(k.outTangent);
                    }
                }
                keys.push_back(ControllerKeyData{
                    static_cast<int32_t>(ControllerType::Scale),
                    static_cast<int16_t>(n), keyOff, dataOff,
                    static_cast<int8_t>(columns), 0});
            }

            // Type-specific controllers.
            if (const auto* light = std::get_if<LightNode>(&node->data))
            {
                emitLightControllerFields(*light, keys, data);
            }
            else if (const auto* emitter = std::get_if<EmitterNode>(&node->data))
            {
                emitEmitterControllerFields(*emitter, keys, data);
            }

            keysHeader = appendCoreList(keys);
            dataHeader = appendCoreList(data);
        }

        void BinaryWriter::emitLightControllerFields(const LightNode& light,
                                                     std::vector<ControllerKeyData>& keys,
                                                     std::vector<float>& data)
        {
            // One-key constants for color, radius, multiplier.
            auto addScalar = [&](ControllerType type, float value)
            {
                const int16_t keyOff = static_cast<int16_t>(data.size());
                data.push_back(0.0f);
                const int16_t dataOff = static_cast<int16_t>(data.size());
                data.push_back(value);
                keys.push_back(ControllerKeyData{static_cast<int32_t>(type), 1, keyOff,
                                                 dataOff, 1, 0});
            };
            auto addVec3 = [&](ControllerType type, const glm::vec3& value)
            {
                const int16_t keyOff = static_cast<int16_t>(data.size());
                data.push_back(0.0f);
                const int16_t dataOff = static_cast<int16_t>(data.size());
                data.push_back(value.x);
                data.push_back(value.y);
                data.push_back(value.z);
                keys.push_back(ControllerKeyData{static_cast<int32_t>(type), 1, keyOff,
                                                 dataOff, 3, 0});
            };

            addVec3(ControllerType::Color, light.color);
            addScalar(ControllerType::Radius, light.radius);
            addScalar(ControllerType::Multiplier, light.multiplier);
        }

        void BinaryWriter::emitEmitterControllerFields(const EmitterNode& emitter,
                                                       std::vector<ControllerKeyData>& keys,
                                                       std::vector<float>& data)
        {
            auto addScalar = [&](ControllerType type, float value)
            {
                const int16_t keyOff = static_cast<int16_t>(data.size());
                data.push_back(0.0f);
                const int16_t dataOff = static_cast<int16_t>(data.size());
                data.push_back(value);
                keys.push_back(ControllerKeyData{static_cast<int32_t>(type), 1, keyOff,
                                                 dataOff, 1, 0});
            };
            auto addVec3 = [&](ControllerType type, const glm::vec3& value)
            {
                const int16_t keyOff = static_cast<int16_t>(data.size());
                data.push_back(0.0f);
                const int16_t dataOff = static_cast<int16_t>(data.size());
                data.push_back(value.x);
                data.push_back(value.y);
                data.push_back(value.z);
                keys.push_back(ControllerKeyData{static_cast<int32_t>(type), 1, keyOff,
                                                 dataOff, 3, 0});
            };

            addScalar(ControllerType::BirthRate, emitter.birthRate);
            addScalar(ControllerType::LifeExp, emitter.lifeExp);
            addScalar(ControllerType::Velocity, emitter.velocity);
            addScalar(ControllerType::RandVel, emitter.randVel);
            addScalar(ControllerType::Spread, emitter.spread);
            addScalar(ControllerType::ParticleRot, emitter.particleRot);
            addScalar(ControllerType::Mass, emitter.mass);
            addVec3(ControllerType::ColorStart, emitter.colorStart);
            addVec3(ControllerType::ColorMid, emitter.colorMid);
            addVec3(ControllerType::ColorEnd, emitter.colorEnd);
            addScalar(ControllerType::AlphaStart, emitter.alphaStart);
            addScalar(ControllerType::AlphaMid, emitter.alphaMid);
            addScalar(ControllerType::AlphaEnd, emitter.alphaEnd);
            addScalar(ControllerType::SizeStart, emitter.sizeStart);
            addScalar(ControllerType::SizeMid, emitter.sizeMid);
            addScalar(ControllerType::SizeEnd, emitter.sizeEnd);
            addScalar(ControllerType::XSize, emitter.xSize);
            addScalar(ControllerType::YSize, emitter.ySize);
            addScalar(ControllerType::FPS, emitter.fps);
            addScalar(ControllerType::Grav, emitter.grav);
        }

        auto BinaryWriter::emitAABBTree(const AABBEntry* entry) -> uint32_t
        {
            if (!entry)
                return 0;

            const uint32_t offset = reserveCore(sizeof(AABBEntryData));
            AABBEntryData data{};
            data.boundMin = {entry->boundMin.x, entry->boundMin.y, entry->boundMin.z};
            data.boundMax = {entry->boundMax.x, entry->boundMax.y, entry->boundMax.z};
            data.leafFace = entry->leafFace;
            data.direction = entry->direction;
            data.leftOffset = 0;
            data.rightOffset = 0;
            std::memcpy(m_Core.data() + offset, &data, sizeof(AABBEntryData));

            if (!entry->isLeaf())
            {
                const uint32_t left = emitAABBTree(entry->left.get());
                const uint32_t right = emitAABBTree(entry->right.get());
                auto& stored = readRef<AABBEntryData>(m_Core, offset);
                stored.leftOffset = left;
                stored.rightOffset = right;
            }
            return offset;
        }

        auto BinaryWriter::emitNode(const Node* node) -> uint32_t
        {
            // Determine the fixed-size header for this node type and
            // reserve it up-front. Post-header data is appended after.
            uint32_t headerSize = kNodeHeaderSize;
            switch (node->type)
            {
            case NodeType::Light:
                headerSize = kLightHeaderSize;
                break;
            case NodeType::Emitter:
                headerSize = kEmitterHeaderSize;
                break;
            case NodeType::Reference:
                headerSize = kReferenceHeaderSize;
                break;
            case NodeType::TriMesh:
                headerSize = kMeshHeaderSize;
                break;
            case NodeType::SkinMesh:
                headerSize = kSkinHeaderSize;
                break;
            case NodeType::AnimMesh:
                headerSize = kAnimMeshHeaderSize;
                break;
            case NodeType::DanglyMesh:
                headerSize = kDanglyHeaderSize;
                break;
            case NodeType::AABBMesh:
                headerSize = kAABBMeshHeaderSize;
                break;
            default:
                headerSize = kNodeHeaderSize;
                break;
            }

            const uint32_t nodeOffset = reserveCore(headerSize);

            // Controllers (keys + data) are appended first per the common
            // parser walk order. Both live in the core block.
            ArrayHeader keysHeader{};
            ArrayHeader dataHeader{};
            emitControllers(node, keysHeader, dataHeader);

            // Type-specific appended data.
            const auto& base = node->base();

            // Meshes share a core-block face array and volatile data.
            MeshVolatileLayout meshLayout{};
            ArrayHeader facesHeader = makeArrayHeader(0, 0);
            ArrayHeader rawIndicesHeader = makeArrayHeader(0, 0);
            auto emitMeshCore = [&](const MeshData& mesh, bool isSkin,
                                    const std::vector<float>& sw,
                                    const std::vector<int16_t>& sbr)
            {
                meshLayout = appendMeshVolatile(mesh, isSkin, sw, sbr);
                std::vector<FaceData> faces;
                faces.reserve(mesh.faces.size());
                for (const auto& f : mesh.faces)
                {
                    FaceData fd{};
                    fd.planeNormal = {f.planeNormal.x, f.planeNormal.y, f.planeNormal.z};
                    fd.planeDistance = f.planeDistance;
                    fd.surface = f.surfaceMaterial;
                    fd.adjacentFaces[0] = f.adjacentFaces[0];
                    fd.adjacentFaces[1] = f.adjacentFaces[1];
                    fd.adjacentFaces[2] = f.adjacentFaces[2];
                    fd.vertexIndices[0] = f.vertexIndices[0];
                    fd.vertexIndices[1] = f.vertexIndices[1];
                    fd.vertexIndices[2] = f.vertexIndices[2];
                    faces.push_back(fd);
                }
                facesHeader = appendCoreList(faces);

                // m_listVertexTokenIndices — a ProxyList of AURULONG offsets
                // into the volatile block. In practice most files emit a
                // single entry pointing to the index buffer; preserve that.
                std::vector<uint32_t> rawIndices;
                if (meshLayout.indices != UNSET_TOKEN)
                    rawIndices.push_back(meshLayout.indices);
                rawIndicesHeader = appendCoreList(rawIndices);
            };

            // Per-type appended data.
            uint32_t aabbTreeOffset = 0;
            ArrayHeader constraintsHeader = makeArrayHeader(0, 0);
            ArrayHeader animVertsHeader = makeArrayHeader(0, 0);
            ArrayHeader animTVertsHeader = makeArrayHeader(0, 0);
            ArrayHeader animNormalsHeader = makeArrayHeader(0, 0);
            ArrayHeader qBoneInvHeader = makeArrayHeader(0, 0);
            ArrayHeader tBoneInvHeader = makeArrayHeader(0, 0);
            ArrayHeader weightsHeader = makeArrayHeader(0, 0);
            ArrayHeader boneConstantHeader = makeArrayHeader(0, 0);
            ArrayHeader flareSizesHeader = makeArrayHeader(0, 0);
            ArrayHeader flarePositionsHeader = makeArrayHeader(0, 0);
            ArrayHeader flareColorShiftsHeader = makeArrayHeader(0, 0);
            ArrayHeader textureNamesHeader = makeArrayHeader(0, 0);

            if (const auto* tri = std::get_if<TriMeshNode>(&node->data))
            {
                emitMeshCore(tri->mesh, false, {}, {});
            }
            else if (const auto* skin = std::get_if<SkinMeshNode>(&node->data))
            {
                emitMeshCore(skin->mesh, true, skin->skinWeights, skin->skinBoneRefs);

                // qBoneRefInv as xyzw
                std::vector<Quaternion> qBones;
                qBones.reserve(skin->qBoneRefInv.size());
                for (const auto& q : skin->qBoneRefInv)
                    qBones.push_back({q.x, q.y, q.z, q.w});
                qBoneInvHeader = appendCoreList(qBones);

                std::vector<Vec3> tBones;
                tBones.reserve(skin->tBoneRefInv.size());
                for (const auto& t : skin->tBoneRefInv)
                    tBones.push_back({t.x, t.y, t.z});
                tBoneInvHeader = appendCoreList(tBones);
            }
            else if (const auto* anim = std::get_if<AnimMeshNode>(&node->data))
            {
                emitMeshCore(anim->mesh, false, {}, {});
                std::vector<Vec3> av;
                av.reserve(anim->animVertices.size());
                for (const auto& v : anim->animVertices)
                    av.push_back({v.x, v.y, v.z});
                animVertsHeader = appendCoreList(av);

                std::vector<Vec3> at;
                at.reserve(anim->animTexCoords.size());
                for (const auto& t : anim->animTexCoords)
                    at.push_back({t.x, t.y, 0.0f});
                animTVertsHeader = appendCoreList(at);

                std::vector<Vec3> an;
                an.reserve(anim->animNormals.size());
                for (const auto& n : anim->animNormals)
                    an.push_back({n.x, n.y, n.z});
                animNormalsHeader = appendCoreList(an);
            }
            else if (const auto* dangly = std::get_if<DanglyMeshNode>(&node->data))
            {
                emitMeshCore(dangly->mesh, false, {}, {});
                constraintsHeader = appendCoreList(dangly->constraints);
            }
            else if (const auto* aabb = std::get_if<AABBMeshNode>(&node->data))
            {
                emitMeshCore(aabb->mesh, false, {}, {});
                aabbTreeOffset = emitAABBTree(aabb->aabbTree.get());
            }
            else if (const auto* light = std::get_if<LightNode>(&node->data))
            {
                flareSizesHeader = appendCoreList(light->flare.sizes);
                flarePositionsHeader = appendCoreList(light->flare.positions);
                std::vector<Vec3> shifts;
                shifts.reserve(light->flare.colorShifts.size());
                for (const auto& c : light->flare.colorShifts)
                    shifts.push_back({c.x, c.y, c.z});
                flareColorShiftsHeader = appendCoreList(shifts);

                // Texture names: per spec this is a ProxyList of int32
                // offsets to inline null-terminated strings in the core
                // block. Emit the strings first, then the offset array.
                std::vector<uint32_t> nameOffsets;
                nameOffsets.reserve(light->flare.textureNames.size());
                for (const auto& name : light->flare.textureNames)
                {
                    const uint32_t off = reserveCore(
                        static_cast<uint32_t>(name.size() + 1));
                    std::memcpy(m_Core.data() + off, name.data(), name.size());
                    m_Core[off + name.size()] = 0;
                    nameOffsets.push_back(off);
                }
                textureNamesHeader = appendCoreList(nameOffsets);
            }

            // Emit children after all type-specific data so the node's
            // layout matches what the parser expects.
            std::vector<uint32_t> childOffsets;
            childOffsets.reserve(base.children.size());
            for (const auto& child : base.children)
            {
                childOffsets.push_back(emitNode(child.get()));
            }
            const ArrayHeader childrenHeader = appendCoreList(childOffsets);

            // Now fill the fixed header (which we reserved at nodeOffset).
            NodeHeader baseHeader{};
            writeFixedString(baseHeader.name, sizeof(baseHeader.name), base.name);
            baseHeader.inheritColor = base.inheritColor;
            baseHeader.partNumber = base.partNumber;
            baseHeader.children = childrenHeader;
            baseHeader.controllerKeys = keysHeader;
            baseHeader.controllerData = dataHeader;
            baseHeader.flags = static_cast<uint32_t>(node->type);
            baseHeader.geometryHeaderOffset = 0;
            baseHeader.parentNodeOffset = 0;

            std::memcpy(m_Core.data() + nodeOffset, &baseHeader, sizeof(NodeHeader));

            // Now the type-specific extension fields.
            switch (node->type)
            {
            case NodeType::TriMesh:
            {
                MeshHeader h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* tri = std::get_if<TriMeshNode>(&node->data);
                fillMeshHeader(h, tri->mesh, meshLayout);
                h.faces = facesHeader;
                h.rawVertexIndices = rawIndicesHeader;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(MeshHeader));
                break;
            }
            case NodeType::SkinMesh:
            {
                SkinMeshHeader h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* skin = std::get_if<SkinMeshNode>(&node->data);
                fillMeshHeader(static_cast<MeshHeader&>(h), skin->mesh, meshLayout);
                h.faces = facesHeader;
                h.rawVertexIndices = rawIndicesHeader;
                h.weights = weightsHeader;
                h.skinWeightsOffset = meshLayout.skinWeights;
                h.skinBoneRefsOffset = meshLayout.skinBoneRefs;
                h.nodeToBoneMapOffset = 0;
                h.nodeToBoneCount = 0;
                h.qBoneRefInv = qBoneInvHeader;
                h.tBoneRefInv = tBoneInvHeader;
                h.boneConstantIndices = boneConstantHeader;
                for (size_t i = 0;
                     i < sizeof(h.boneNodeNumbers) / sizeof(h.boneNodeNumbers[0]); ++i)
                {
                    if (i < skin->boneNodeNumbers.size())
                        h.boneNodeNumbers[i] = skin->boneNodeNumbers[i];
                    else
                        h.boneNodeNumbers[i] = -1;
                }
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(SkinMeshHeader));
                break;
            }
            case NodeType::AnimMesh:
            {
                AnimMeshHeader h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* anim = std::get_if<AnimMeshNode>(&node->data);
                fillMeshHeader(static_cast<MeshHeader&>(h), anim->mesh, meshLayout);
                h.faces = facesHeader;
                h.rawVertexIndices = rawIndicesHeader;
                h.samplePeriod = anim->samplePeriod;
                h.animVerts = animVertsHeader;
                h.animTVerts = animTVertsHeader;
                h.animNormals = animNormalsHeader;
                h.vertexSetsOffset = 0;
                h.textureSetsOffset = 0;
                h.vertexSetCount = anim->vertexSetCount;
                h.textureSetCount = anim->textureSetCount;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(AnimMeshHeader));
                break;
            }
            case NodeType::DanglyMesh:
            {
                DanglyMeshHeader h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* dangly = std::get_if<DanglyMeshNode>(&node->data);
                fillMeshHeader(static_cast<MeshHeader&>(h), dangly->mesh, meshLayout);
                h.faces = facesHeader;
                h.rawVertexIndices = rawIndicesHeader;
                h.constraints = constraintsHeader;
                h.displacement = dangly->displacement;
                h.tightness = dangly->tightness;
                h.period = dangly->period;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(DanglyMeshHeader));
                break;
            }
            case NodeType::AABBMesh:
            {
                AABBMeshHeader h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* aabbNode = std::get_if<AABBMeshNode>(&node->data);
                fillMeshHeader(static_cast<MeshHeader&>(h), aabbNode->mesh, meshLayout);
                h.faces = facesHeader;
                h.rawVertexIndices = rawIndicesHeader;
                h.aabbTreeOffset = aabbTreeOffset;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(AABBMeshHeader));
                break;
            }
            case NodeType::Light:
            {
                LightNodeData h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* light = std::get_if<LightNode>(&node->data);
                h.flareRadius = light->flareRadius;
                h.flareSizes = flareSizesHeader;
                h.flarePositions = flarePositionsHeader;
                h.flareColorShifts = flareColorShiftsHeader;
                h.textureNames = textureNamesHeader;
                h.lightPriority = light->lightPriority;
                h.ambientOnly = light->ambientOnly ? 1 : 0;
                h.dynamicType = light->dynamicType;
                h.affectDynamic = light->affectDynamic ? 1 : 0;
                h.shadow = light->shadow ? 1 : 0;
                h.generateFlare = light->generateFlare ? 1 : 0;
                h.fadingLight = light->fadingLight ? 1 : 0;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(LightNodeData));
                break;
            }
            case NodeType::Emitter:
            {
                EmitterNodeData h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* emitter = std::get_if<EmitterNode>(&node->data);
                h.deadSpace = emitter->deadSpace;
                h.blastRadius = emitter->blastRadius;
                h.blastLength = emitter->blastLength;
                h.xGrid = emitter->xGrid;
                h.yGrid = emitter->yGrid;
                h.spawnType = emitter->spawnType;
                writeFixedString(h.update, sizeof(h.update), emitter->update);
                writeFixedString(h.render, sizeof(h.render), emitter->render);
                writeFixedString(h.blend, sizeof(h.blend), emitter->blend);
                writeFixedString(h.texture, sizeof(h.texture), emitter->texture);
                writeFixedString(h.chunkName, sizeof(h.chunkName), emitter->chunkName);
                h.twoSidedTex = emitter->twoSidedTex ? 1 : 0;
                h.loop = emitter->loop ? 1 : 0;
                h.renderOrder = emitter->renderOrder;
                h.pad = 0;
                h.emitterFlags = emitter->flags;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(EmitterNodeData));
                break;
            }
            case NodeType::Reference:
            {
                ReferenceNodeData h{};
                std::memcpy(&h, &baseHeader, sizeof(NodeHeader));
                const auto* ref = std::get_if<ReferenceNode>(&node->data);
                writeFixedString(h.refModel, sizeof(h.refModel), ref->refModel);
                h.reattachable = ref->reattachable ? 1u : 0u;
                std::memcpy(m_Core.data() + nodeOffset, &h, sizeof(ReferenceNodeData));
                break;
            }
            default:
                // Dummy / Camera: nothing beyond the base header.
                break;
            }

            return nodeOffset;
        }

        auto BinaryWriter::emitAnimation(const Animation& anim, const std::string& modelName)
            -> uint32_t
        {
            const uint32_t animOffset = reserveCore(kAnimHeaderSize);

            // Events list is appended right after the animation header.
            std::vector<internal::AnimationEvent> events;
            events.reserve(anim.events.size());
            for (const auto& e : anim.events)
            {
                internal::AnimationEvent raw{};
                raw.time = e.time;
                writeFixedString(raw.name, sizeof(raw.name), e.name);
                events.push_back(raw);
            }
            const ArrayHeader eventsHeader = appendCoreList(events);

            // Node tree.
            const uint32_t rootOffset =
                anim.rootNode ? emitNode(anim.rootNode.get()) : 0;

            // Fill the AnimationHeader.
            AnimationHeader header{};
            writeFixedString(header.name, sizeof(header.name), anim.name);
            header.geometryOffset = rootOffset;
            header.nodeCount = 0;
            header.rtArray1 = makeArrayHeader(0, 0);
            header.rtArray2 = makeArrayHeader(0, 0);
            header.unknown2 = 0;
            header.geometryType = static_cast<uint8_t>(GeometryType::Animation);
            header.length = anim.length;
            header.transitionTime = anim.transitionTime;
            writeFixedString(header.animRoot, sizeof(header.animRoot), anim.animRoot);
            header.events = eventsHeader;
            std::memcpy(m_Core.data() + animOffset, &header, sizeof(AnimationHeader));

            (void)modelName; // name is baked into the animation header, not needed here.
            return animOffset;
        }

        auto BinaryWriter::write(const Model& model) -> Result<std::vector<std::byte>>
        {
            if (!model.rootNode)
            {
                return std::unexpected(Error("Cannot write model with no root node"));
            }

            // Reserve ProxyModel at offset 0; fill in at the end.
            const uint32_t modelOffset = reserveCore(kModelHeaderSize);

            // Emit animation offset array placeholder: we need per-animation
            // core offsets to know what to write here, but the list header
            // points to the (currently empty) list. Emit animations first and
            // collect their offsets; then emit the offset array and point the
            // ModelHeader's `animations` list at it.
            std::vector<uint32_t> animOffsets;
            animOffsets.reserve(model.animations.size());
            for (const auto& anim : model.animations)
            {
                animOffsets.push_back(emitAnimation(anim, model.name));
            }
            const ArrayHeader animsHeader = appendCoreList(animOffsets);

            // Emit the main geometry root node.
            const uint32_t rootOffset = emitNode(model.rootNode.get());

            // Fill ModelHeader.
            ModelHeader header{};
            writeFixedString(header.name, sizeof(header.name), model.name);
            header.geometryOffset = rootOffset;
            header.nodeCount = 0;
            header.rtArray1 = makeArrayHeader(0, 0);
            header.rtArray2 = makeArrayHeader(0, 0);
            header.unknown2 = 0;
            header.geometryType = static_cast<uint8_t>(GeometryType::Model);
            header.deprecatedTileCharFlags[0] = 0;
            header.deprecatedTileCharFlags[1] = 0;
            header.classification = static_cast<uint8_t>(model.classification);
            header.fog = model.fog ? 1 : 0;
            header.refCount = 0;
            header.animations = animsHeader;
            header.superModelOffset = 0;
            header.boundMin = {model.boundingBoxMin.x, model.boundingBoxMin.y,
                               model.boundingBoxMin.z};
            header.boundMax = {model.boundingBoxMax.x, model.boundingBoxMax.y,
                               model.boundingBoxMax.z};
            header.radius = model.radius;
            header.animationScale = model.animationScale;
            writeFixedString(header.superModelName, sizeof(header.superModelName),
                             model.superModelName);
            std::memcpy(m_Core.data() + modelOffset, &header, sizeof(ModelHeader));

            // Concatenate: 12-byte file header + core + volatile.
            std::vector<std::byte> out;
            out.resize(12 + m_Core.size() + m_Volatile.size());

            FileHeader fh{};
            fh.zero = 0;
            fh.rawDataOffset = static_cast<uint32_t>(m_Core.size());
            fh.rawDataSize = static_cast<uint32_t>(m_Volatile.size());
            std::memcpy(out.data(), &fh, sizeof(FileHeader));
            std::memcpy(out.data() + 12, m_Core.data(), m_Core.size());
            std::memcpy(out.data() + 12 + m_Core.size(), m_Volatile.data(),
                        m_Volatile.size());

            return out;
        }
    } // namespace

    auto writeBinary(const Model& model) -> Result<std::vector<std::byte>>
    {
        BinaryWriter writer;
        return writer.write(model);
    }

} // namespace borealis::nwn::mdl
