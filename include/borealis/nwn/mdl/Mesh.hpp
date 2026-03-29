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
    struct AABBEntry
    {
        glm::vec3 boundMin{0.0f}; ///< Bounding box minimum corner.
        glm::vec3 boundMax{0.0f}; ///< Bounding box maximum corner.
        std::unique_ptr<AABBEntry> left; ///< Left child node (nullptr for leaves).
        std::unique_ptr<AABBEntry> right; ///< Right child node (nullptr for leaves).
        uint32_t leafFace{0xFFFFFFFF}; ///< Face index if leaf (0xFFFFFFFF if not leaf).
        uint32_t plane{0}; ///< Split plane information.
    };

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
