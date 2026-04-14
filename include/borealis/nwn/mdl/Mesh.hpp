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

/**
 * @file Mesh.hpp
 * @brief Mesh data structures for MDL models.
 *
 * This file defines structures for storing mesh geometry data including
 * vertices, normals, texture coordinates, faces, and material properties.
 * It also defines specialized structures for skin weights, AABB collision
 * trees, and light flares.
 */

#include <array>
#include <memory>
#include <string>
#include <vector>
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Material properties for mesh rendering.
     *
     * Contains colors, texture references, and rendering flags that
     * control how a mesh is rendered.
     */
    struct MeshMaterial
    {
        glm::vec3 diffuse{0.8f, 0.8f, 0.8f}; ///< Diffuse color (RGB, 0-1).
        glm::vec3 ambient{0.2f, 0.2f, 0.2f}; ///< Ambient color (RGB, 0-1).
        glm::vec3 specular{0.0f, 0.0f, 0.0f}; ///< Specular color (RGB, 0-1).
        float shininess{0.0f}; ///< Specular exponent.
        std::array<std::string, 3> textures; ///< Texture names (up to 3 slots).
        std::string materialName; ///< MTR material file name (optional).
        bool shadow{true}; ///< Whether mesh casts shadows.
        bool render{true}; ///< Whether mesh is rendered.
        bool beaming{false}; ///< Beaming effect flag.
        bool rotatetexture{false}; ///< Rotate texture flag.
        uint32_t transparencyHint{0}; ///< Transparency sorting hint.
        uint32_t tileFade{0}; ///< Tile fade group.
    };

    /**
     * @brief Triangle face with adjacency and material info.
     *
     * Represents a single triangle in the mesh with its plane equation,
     * surface material, adjacent face indices, and vertex indices.
     * In binary format this structure is 32 bytes.
     */
    struct Face
    {
        glm::vec3 planeNormal{0.0f, 0.0f, 1.0f}; ///< Face plane normal vector.
        float planeDistance{0.0f}; ///< Distance from origin to plane.
        uint32_t surfaceMaterial{0}; ///< Surface material/walkable index.
        std::array<int16_t, 3> adjacentFaces{-1, -1, -1}; ///< Adjacent face indices (-1 if none).
        std::array<uint16_t, 3> vertexIndices{0, 0, 0}; ///< Position vertex indices.
        std::array<uint16_t, 3> tvertIndices{0, 0, 0}; ///< Texture vertex indices (ASCII format).
    };

    /**
     * @brief Core mesh geometry data.
     *
     * Contains all vertex attributes, faces, and material data for a mesh.
     * This structure is used by TriMeshNode, SkinMeshNode, AnimMeshNode,
     * DanglyMeshNode, and AABBMeshNode.
     */
    struct MeshData
    {
        std::vector<glm::vec3> vertices; ///< Vertex positions.
        std::vector<glm::vec3> normals; ///< Vertex normals (may be empty).
        std::array<std::vector<glm::vec2>, 4> uvChannels; ///< UV coordinates (up to 4 channels).
        std::vector<uint32_t> vertexColors; ///< Vertex colors as packed RGBA (may be empty).
        std::vector<Face> faces; ///< Triangle faces with adjacency.
        std::vector<uint16_t> indices; ///< Flat triangle indices (3 per face).

        /// Per-vertex tangent vectors for normal mapping (NWN:EE `m_hTangentToken`).
        /// Populated when the mesh's renderhint is `normalandspecmapped` or
        /// `normaltangents` and the binary file carried baked tangent data.
        std::vector<glm::vec3> tangents;

        /// Per-vertex handedness sign (+1.0 / -1.0) paired with `tangents`
        /// (NWN:EE `m_hHandednessToken`).
        std::vector<float> handedness;

        /**
         * @brief Maps expanded vertex index to original vertex index.
         *
         * Only populated when mesh is expanded from shared vertices to
         * per-face-corner vertices. Used for looking up skin weights
         * when vertices have been duplicated.
         */
        std::vector<uint16_t> originalVertexIndices;

        glm::vec3 boundingBoxMin{0.0f}; ///< Axis-aligned bounding box minimum.
        glm::vec3 boundingBoxMax{0.0f}; ///< Axis-aligned bounding box maximum.
        glm::vec3 averagePoint{0.0f}; ///< Average of all vertex positions.
        float radius{0.0f}; ///< Bounding sphere radius.

        MeshMaterial material; ///< Material properties.
        TriangleMode triangleMode{TriangleMode::Triangles}; ///< How indices are interpreted.
    };

    /**
     * @brief Bone weight data for a single vertex.
     *
     * Used in SkinMesh nodes to define how bones influence each vertex.
     * Each vertex can be influenced by up to 4 bones.
     */
    struct SkinWeight
    {
        std::array<std::string, 4> boneNames; ///< Names of influencing bones.
        std::array<float, 4> weights{0.0f, 0.0f, 0.0f, 0.0f}; ///< Bone weights (sum to 1.0).
        int count{0}; ///< Number of active bone influences (1-4).
    };

    /**
     * @brief AABB tree node for collision detection.
     *
     * Used in AABBMesh nodes to provide hierarchical collision testing.
     * Interior nodes have left/right children; leaf nodes have a face index.
     */
    /**
     * @brief AABB split-direction bitmask (spec §AABB Node Fields).
     *
     * The `direction` field on an AABB entry is encoded as `1 << bit` where
     * bits 0..2 map to +X/+Y/+Z and bits 3..5 map to -X/-Y/-Z. Decoders may
     * use this bitmask to reconstruct which axis the split plane lives on,
     * and in which direction the child bounds lie relative to this node.
     */
    enum class AABBDirection : uint32_t
    {
        None = 0,
        PositiveX = 1u << 0, ///< Child bounds lie on the +X side of the split.
        PositiveY = 1u << 1, ///< Child bounds lie on the +Y side.
        PositiveZ = 1u << 2, ///< Child bounds lie on the +Z side.
        NegativeX = 1u << 3, ///< Child bounds lie on the -X side.
        NegativeY = 1u << 4, ///< Child bounds lie on the -Y side.
        NegativeZ = 1u << 5, ///< Child bounds lie on the -Z side.
    };

    struct AABBEntry
    {
        glm::vec3 boundMin{0.0f}; ///< Bounding box minimum corner.
        glm::vec3 boundMax{0.0f}; ///< Bounding box maximum corner.
        std::unique_ptr<AABBEntry> left; ///< Left child node (nullptr for leaves).
        std::unique_ptr<AABBEntry> right; ///< Right child node (nullptr for leaves).
        uint32_t leafFace{0xFFFFFFFF}; ///< Face index if leaf (0xFFFFFFFF if not leaf).

        /// Split-plane bitmask — see AABBDirection. Stored as raw uint32 so
        /// unknown bit combinations from non-conformant compilers round-trip
        /// untouched.
        uint32_t direction{0};

        /** @brief Check whether this node is a leaf (holds a face index). */
        [[nodiscard]] auto isLeaf() const -> bool
        {
            return leafFace != 0xFFFFFFFFu;
        }

        /** @brief Return the split direction as a typed bitmask. */
        [[nodiscard]] auto directionMask() const -> AABBDirection
        {
            return static_cast<AABBDirection>(direction);
        }
    };

    /**
     * @brief Walkmesh surface types for `multimaterial` lists on AABB nodes.
     *
     * Every face of a walkmesh AABB carries a material index pointing into the
     * node's `multimaterial` string list. The names below are the canonical
     * entries observed in the NWN / NWN:EE corpus; unknown names should fall
     * back to `Unknown` without rejecting the file.
     */
    enum class WalkSurfaceType : uint8_t
    {
        Unknown = 0,
        Dirt,
        Obscuring,
        Grass,
        Stone,
        Wood,
        Water,
        Nonwalk,
        Transparent,
        Carpet,
        Metal,
        Puddles,
        Swamp,
        Mud,
        Leaves,
        Lava,
        BottomlessPit,
        DeepWater,
        Door,
        Snow,
        Sand,
        Trigger,
        BareBones,
        Stonebridge,
        Temp1,
        Temp2,
        Temp3,
        Temp4,
        Temp5,
        Temp6,
        Temp7,
    };

    /** @brief Convert a surface-type string from ASCII `multimaterial` to the enum. */
    inline auto walkSurfaceTypeFromName(std::string_view name) -> WalkSurfaceType
    {
        auto iequals = [](std::string_view a, std::string_view b)
        {
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); ++i)
            {
                char ca = a[i];
                char cb = b[i];
                if ('A' <= ca && ca <= 'Z')
                    ca = static_cast<char>(ca - 'A' + 'a');
                if ('A' <= cb && cb <= 'Z')
                    cb = static_cast<char>(cb - 'A' + 'a');
                if (ca != cb)
                    return false;
            }
            return true;
        };

        if (iequals(name, "Dirt"))
            return WalkSurfaceType::Dirt;
        if (iequals(name, "Obscuring"))
            return WalkSurfaceType::Obscuring;
        if (iequals(name, "Grass"))
            return WalkSurfaceType::Grass;
        if (iequals(name, "Stone"))
            return WalkSurfaceType::Stone;
        if (iequals(name, "Wood"))
            return WalkSurfaceType::Wood;
        if (iequals(name, "Water"))
            return WalkSurfaceType::Water;
        if (iequals(name, "Nonwalk"))
            return WalkSurfaceType::Nonwalk;
        if (iequals(name, "Transparent"))
            return WalkSurfaceType::Transparent;
        if (iequals(name, "Carpet"))
            return WalkSurfaceType::Carpet;
        if (iequals(name, "Metal"))
            return WalkSurfaceType::Metal;
        if (iequals(name, "Puddles"))
            return WalkSurfaceType::Puddles;
        if (iequals(name, "Swamp"))
            return WalkSurfaceType::Swamp;
        if (iequals(name, "Mud"))
            return WalkSurfaceType::Mud;
        if (iequals(name, "Leaves"))
            return WalkSurfaceType::Leaves;
        if (iequals(name, "Lava"))
            return WalkSurfaceType::Lava;
        if (iequals(name, "BottomlessPit"))
            return WalkSurfaceType::BottomlessPit;
        if (iequals(name, "DeepWater"))
            return WalkSurfaceType::DeepWater;
        if (iequals(name, "Door"))
            return WalkSurfaceType::Door;
        if (iequals(name, "Snow"))
            return WalkSurfaceType::Snow;
        if (iequals(name, "Sand"))
            return WalkSurfaceType::Sand;
        if (iequals(name, "Trigger"))
            return WalkSurfaceType::Trigger;
        if (iequals(name, "BareBones"))
            return WalkSurfaceType::BareBones;
        if (iequals(name, "Stonebridge"))
            return WalkSurfaceType::Stonebridge;
        if (iequals(name, "Temp1"))
            return WalkSurfaceType::Temp1;
        if (iequals(name, "Temp2"))
            return WalkSurfaceType::Temp2;
        if (iequals(name, "Temp3"))
            return WalkSurfaceType::Temp3;
        if (iequals(name, "Temp4"))
            return WalkSurfaceType::Temp4;
        if (iequals(name, "Temp5"))
            return WalkSurfaceType::Temp5;
        if (iequals(name, "Temp6"))
            return WalkSurfaceType::Temp6;
        if (iequals(name, "Temp7"))
            return WalkSurfaceType::Temp7;
        return WalkSurfaceType::Unknown;
    }

    /**
     * @brief Lens flare configuration for light nodes.
     *
     * Defines multiple flare elements that appear when looking at a light.
     * Each element has its own texture, size, position, and color shift.
     */
    struct LightFlare
    {
        std::vector<std::string> textureNames; ///< Texture for each flare element.
        std::vector<float> sizes; ///< Size of each flare element.
        std::vector<float> positions; ///< Position along view ray (0=light, 1=camera).
        std::vector<glm::vec3> colorShifts; ///< Color tint for each element.
    };

} // namespace borealis::nwn::mdl
