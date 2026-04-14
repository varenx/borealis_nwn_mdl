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
 * @file Types.hpp
 * @brief Core type definitions and utilities for the MDL library.
 *
 * This file contains fundamental type aliases, enumerations, and utility
 * functions used throughout the library. It provides math types based on
 * GLM, error handling via std::expected, and MDL-specific enumerations
 * for node types, controller types, and other format-specific values.
 */

#include <array>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace borealis::nwn::mdl
{

    /**
     * @defgroup MathUtils Math Utilities
     * @brief Helper functions for common math operations.
     * @{
     */

    /**
     * @brief Convert a quaternion to a 4x4 rotation matrix.
     * @param q The quaternion to convert.
     * @return The equivalent rotation matrix.
     */
    inline auto quatToMatrix(const glm::quat& q) -> glm::mat4
    {
        return glm::mat4_cast(q);
    }

    /**
     * @brief Extract a quaternion from a 4x4 matrix.
     * @param m The matrix (rotation component is extracted).
     * @return The equivalent quaternion.
     */
    inline auto matrixToQuat(const glm::mat4& m) -> glm::quat
    {
        return glm::quat_cast(m);
    }

    /**
     * @brief Create a transformation matrix from position, orientation, and scale.
     * @param position Translation component.
     * @param orientation Rotation as a quaternion.
     * @param scale Uniform scale factor (default 1.0).
     * @return Combined transformation matrix (T * R * S order).
     */
    inline auto createTransformMatrix(const glm::vec3& position, const glm::quat& orientation,
                                      float scale = 1.0f) -> glm::mat4
    {
        glm::mat4 result = glm::translate(glm::mat4(1.0f), position);
        result *= quatToMatrix(orientation);
        if (scale != 1.0f)
        {
            result = glm::scale(result, glm::vec3(scale));
        }
        return result;
    }

    /**
     * @brief Create a quaternion from axis-angle representation.
     * @param x X component of the rotation axis.
     * @param y Y component of the rotation axis.
     * @param z Z component of the rotation axis.
     * @param angleDeg Rotation angle in degrees.
     * @return The resulting quaternion.
     */
    inline auto quatFromAxisAngle(float x, float y, float z, float angleDeg) -> glm::quat
    {
        float angleRad = glm::radians(angleDeg);
        return glm::angleAxis(angleRad, glm::normalize(glm::vec3(x, y, z)));
    }

    /**
     * @brief Spherical linear interpolation between two quaternions.
     * @param a Start quaternion.
     * @param b End quaternion.
     * @param t Interpolation factor (0.0 to 1.0).
     * @return Interpolated quaternion.
     */
    inline auto slerp(const glm::quat& a, const glm::quat& b, float t) -> glm::quat
    {
        return glm::slerp(a, b, t);
    }

    /**
     * @brief Linear interpolation between two 3D vectors.
     * @param a Start vector.
     * @param b End vector.
     * @param t Interpolation factor (0.0 to 1.0).
     * @return Interpolated vector.
     */
    inline auto lerp(const glm::vec3& a, const glm::vec3& b, float t) -> glm::vec3
    {
        return glm::mix(a, b, t);
    }

    /**
     * @brief Linear interpolation between two scalar values.
     * @param a Start value.
     * @param b End value.
     * @param t Interpolation factor (0.0 to 1.0).
     * @return Interpolated value.
     */
    inline auto lerp(float a, float b, float t) -> float
    {
        return glm::mix(a, b, t);
    }

    /** @} */ // end of MathUtils

    /**
     * @defgroup ErrorHandling Error Handling
     * @brief Error types and result wrapper.
     * @{
     */

    /**
     * @brief Error information returned by fallible operations.
     */
    struct Error
    {
        std::string message; ///< Human-readable error description.
        int code{0}; ///< Optional error code.

        Error() = default;

        /**
         * @brief Construct an error with message and optional code.
         * @param msg Error description.
         * @param c Error code (default 0).
         */
        explicit Error(std::string msg, int c = 0) : message(std::move(msg)), code(c)
        {
        }
    };

    /**
     * @brief Result type for fallible operations.
     *
     * Uses std::expected to return either a value of type T on success,
     * or an Error on failure. Check with has_value() or the bool operator,
     * access the value with operator* or value(), and get errors with error().
     *
     * @tparam T The success value type.
     */
    template <typename T>
    using Result = std::expected<T, Error>;

    /** @} */ // end of ErrorHandling

    /**
     * @defgroup RawData Raw Data Types
     * @brief Types for memory-based model loading.
     * @{
     */

    /**
     * @brief Non-owning view into raw model data.
     *
     * Used when loading models from archives or memory buffers.
     * The caller must ensure the data remains valid during loading.
     */
    struct RawModelData
    {
        const std::byte* data{nullptr}; ///< Pointer to raw bytes.
        std::size_t size{0}; ///< Size in bytes.
    };

    /**
     * @brief Map of model names to their raw data.
     *
     * Keys should be lowercase model names without the .mdl extension.
     * Used for loading models and their supermodels from memory.
     */
    using ModelDataMap = std::unordered_map<std::string, RawModelData>;

    /** @} */ // end of RawData

    /**
     * @defgroup NodeEnums Node Enumerations
     * @brief Enumerations for MDL node types and flags.
     * @{
     */

    /**
     * @brief Binary flags indicating node capabilities.
     *
     * These flags are read from the binary MDL format and indicate
     * what data structures are present in a node.
     */
    enum class NodeFlags : uint32_t
    {
        HasHeader = 0x00000001, ///< Base node header present (always set).
        HasLight = 0x00000002, ///< Light node data present.
        HasEmitter = 0x00000004, ///< Particle emitter data present.
        HasCamera = 0x00000008, ///< Camera data present.
        HasReference = 0x00000010, ///< External model reference present.
        HasMesh = 0x00000020, ///< Mesh geometry data present.
        HasSkin = 0x00000040, ///< Skeletal skinning data present.
        HasAnim = 0x00000080, ///< Vertex animation data present.
        HasDangly = 0x00000100, ///< Dangly mesh physics data present.
        HasAABB = 0x00000200, ///< AABB collision tree present.
        HasUnknown = 0x00000400 ///< Unknown flag (unused).
    };

    /**
     * @brief Bitwise OR operator for NodeFlags.
     */
    inline auto operator|(NodeFlags a, NodeFlags b) -> NodeFlags
    {
        return static_cast<NodeFlags>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
    }

    /**
     * @brief Bitwise AND operator for NodeFlags.
     */
    inline auto operator&(NodeFlags a, NodeFlags b) -> NodeFlags
    {
        return static_cast<NodeFlags>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
    }

    /**
     * @brief Check if a flag is set in a flags value.
     * @param flags The flags to check.
     * @param test The flag to test for.
     * @return True if the test flag is set.
     */
    inline auto hasFlag(NodeFlags flags, NodeFlags test) -> bool
    {
        return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(test)) != 0;
    }

    /**
     * @brief High-level node type classification.
     *
     * These values represent combinations of NodeFlags that define
     * specific node types in the MDL format.
     */
    enum class NodeType : uint32_t
    {
        Dummy = 0x00000001, ///< Transform-only node (no geometry).
        Light = 0x00000003, ///< Point/spot light source.
        Emitter = 0x00000005, ///< Particle system emitter.
        Camera = 0x00000009, ///< Camera viewpoint.
        Reference = 0x00000011, ///< Reference to external model.
        TriMesh = 0x00000021, ///< Static triangle mesh.
        SkinMesh = 0x00000061, ///< Skeletal mesh with bone weights.
        AnimMesh = 0x000000A1, ///< Vertex-animated mesh.
        DanglyMesh = 0x00000121, ///< Physics-simulated mesh (cloth/hair).
        AABBMesh = 0x00000221, ///< Collision mesh with AABB tree.
        Unknown421 = 0x00000421 ///< Unknown mesh type.
    };

    /**
     * @brief Get the ASCII name for a node type.
     * @param type The node type.
     * @return String name matching MDL ASCII format keywords.
     */
    inline auto nodeTypeName(NodeType type) -> const char*
    {
        switch (type)
        {
        case NodeType::Dummy:
            return "dummy";
        case NodeType::Light:
            return "light";
        case NodeType::Emitter:
            return "emitter";
        case NodeType::Camera:
            return "camera";
        case NodeType::Reference:
            return "reference";
        case NodeType::TriMesh:
            return "trimesh";
        case NodeType::SkinMesh:
            return "skin";
        case NodeType::AnimMesh:
            return "animmesh";
        case NodeType::DanglyMesh:
            return "danglymesh";
        case NodeType::AABBMesh:
            return "aabb";
        case NodeType::Unknown421:
            return "unknown421";
        default:
            return "unknown";
        }
    }

    /** @} */ // end of NodeEnums

    /**
     * @defgroup ModelEnums Model Enumerations
     * @brief Enumerations for model-level properties.
     * @{
     */

    /**
     * @brief Model classification/purpose.
     *
     * Determines how the engine uses the model.
     */
    enum class ModelClassification : uint8_t
    {
        Unknown = 0, ///< Unknown or generic model.
        Effect = 1, ///< Visual effect model.
        Tile = 2, ///< Tileset model.
        Character = 4, ///< Character/creature model.
        Door = 8 ///< Door model.
    };

    /**
     * @brief Geometry section type in binary format.
     *
     * Identifies what kind of data follows the geometry header.
     */
    enum class GeometryType : uint8_t
    {
        Geometry = 1, ///< Generic geometry (unused).
        Model = 2, ///< Model data.
        Animation = 5 ///< Animation data.
    };

    /** @} */ // end of ModelEnums

    /**
     * @defgroup ControllerEnums Controller Enumerations
     * @brief Enumerations for animation controller types.
     * @{
     */

    /**
     * @brief Animation controller type identifiers.
     *
     * These values identify what property a controller animates.
     * Each controller type has specific data formats and column counts.
     */
    enum class ControllerType : int32_t
    {
        // Common to all nodes
        Position = 8, ///< Node position (Vec3).
        Orientation = 20, ///< Node rotation (Quat).
        Scale = 36, ///< Node uniform scale (float).
        Wirecolor = 20004, ///< Wireframe color (Vec3).

        // Light controllers
        Color = 76, ///< Light color (Vec3).
        Radius = 88, ///< Light radius (float).
        ShadowRadius = 96, ///< Shadow casting radius (float).
        VerticalDisplacement = 100, ///< Vertical offset (float).
        Multiplier = 140, ///< Light intensity multiplier (float).

        // Emitter controllers
        AlphaEnd = 80, ///< Particle end alpha (float).
        AlphaStart = 84, ///< Particle start alpha (float).
        BirthRate = 88, ///< Particles per second (float).
        Bounce_Co = 92, ///< Bounce coefficient (float).
        ColorEnd = 96, ///< Particle end color (Vec3).
        ColorStart = 108, ///< Particle start color (Vec3).
        CombineTime = 120, ///< P2P combine time (float).
        Drag = 124, ///< Particle drag (float).
        FPS = 128, ///< Sprite animation FPS (float).
        FrameEnd = 132, ///< Sprite animation end frame (float).
        FrameStart = 136, ///< Sprite animation start frame (float).
        Grav = 140, ///< Gravity strength (float).
        LifeExp = 144, ///< Particle lifetime in seconds (float).
        Mass = 148, ///< Particle mass (float).
        P2P_Bezier2 = 152, ///< P2P source tangent (float).
        P2P_Bezier3 = 156, ///< P2P target tangent (float).
        ParticleRot = 160, ///< Particle rotation speed (float).
        RandVel = 164, ///< Random velocity variance (float).
        SizeStart = 168, ///< Particle start size (float).
        SizeEnd = 172, ///< Particle end size (float).
        SizeStart_Y = 176, ///< Particle start Y size (float).
        SizeEnd_Y = 180, ///< Particle end Y size (float).
        Spread = 184, ///< Emission cone angle in degrees (float).
        Threshold = 188, ///< Kill threshold distance (float).
        Velocity = 192, ///< Initial particle velocity (float).
        XSize = 196, ///< Emitter X dimension (float).
        YSize = 200, ///< Emitter Y dimension (float).
        BlurLength = 204, ///< Motion blur length (float).
        LightningDelay = 208, ///< Lightning delay (float).
        LightningRadius = 212, ///< Lightning radius (float).
        LightningScale = 216, ///< Lightning scale (float).
        Detonate = 228, ///< Detonate time (float).
        AlphaMid = 464, ///< Particle mid-life alpha (float).
        ColorMid = 468, ///< Particle mid-life color (Vec3).
        PercentStart = 480, ///< Start percentage keyframe (float).
        PercentMid = 481, ///< Mid percentage keyframe (float).
        PercentEnd = 482, ///< End percentage keyframe (float).
        SizeMid = 484, ///< Particle mid-life size (float).
        SizeMid_Y = 488, ///< Particle mid-life Y size (float).

        // Mesh controllers
        SelfIllumColor = 100, ///< Self-illumination color (Vec3).
        Alpha = 128 ///< Mesh alpha/transparency (float).
    };

    /** @} */ // end of ControllerEnums

    /**
     * @defgroup EmitterEnums Emitter Enumerations
     * @brief Enumerations for particle emitter properties.
     * @{
     */

    /**
     * @brief Particle emitter behavior flags.
     *
     * These flags control various aspects of particle behavior.
     */
    enum class EmitterFlags : uint32_t
    {
        P2P = 0x0001, ///< Point-to-point emitter.
        P2PSel = 0x0002, ///< P2P with selection.
        AffectedByWind = 0x0004, ///< Particles affected by wind.
        IsTinted = 0x0008, ///< Particles are tinted.
        Bounce = 0x0010, ///< Particles bounce off surfaces.
        Random = 0x0020, ///< Random spawn position.
        Inherit = 0x0040, ///< Inherit parent velocity.
        InheritVel = 0x0080, ///< Inherit velocity specifically.
        InheritLocal = 0x0100, ///< Inherit local transform.
        Splat = 0x0200, ///< Splat on impact.
        InheritPart = 0x0400 ///< Inherit from parent particle.
    };

    /** @} */ // end of EmitterEnums

    /**
     * @defgroup TextureEnums Texture Enumerations
     * @brief Enumerations for texture handling.
     * @{
     */

    /**
     * @brief PLT (palette) texture layer indices.
     *
     * PLT textures use 10 color layers for character customization.
     * Each pixel references one of these layers.
     */
    enum class PltPalette : uint8_t
    {
        Skin = 0, ///< Skin tone.
        Hair = 1, ///< Hair color.
        Metal1 = 2, ///< Primary metal color.
        Metal2 = 3, ///< Secondary metal color.
        Cloth1 = 4, ///< Primary cloth color.
        Cloth2 = 5, ///< Secondary cloth color.
        Leather1 = 6, ///< Primary leather color.
        Leather2 = 7, ///< Secondary leather color.
        Tattoo1 = 8, ///< Primary tattoo color.
        Tattoo2 = 9, ///< Secondary tattoo color.
        Count = 10 ///< Total number of layers.
    };

    /**
     * @brief Texture data format.
     *
     * Identifies the format of texture data, either as loaded
     * from file or after conversion.
     */
    enum class TextureFormat
    {
        Unknown, ///< Format not determined.
        RGBA8, ///< 32-bit RGBA (8 bits per channel).
        RGB8, ///< 24-bit RGB (8 bits per channel).
        DXT1, ///< DXT1/BC1 compressed (no alpha or 1-bit alpha).
        DXT3, ///< DXT3/BC2 compressed (explicit alpha).
        DXT5, ///< DXT5/BC3 compressed (interpolated alpha).
        PLT, ///< Palette-based texture.
        TGA, ///< TGA file format hint.
        DDS ///< DDS file format hint.
    };

    /** @} */ // end of TextureEnums

    /**
     * @defgroup MeshEnums Mesh Enumerations
     * @brief Enumerations for mesh properties.
     * @{
     */

    /**
     * @brief Triangle rendering mode.
     *
     * Determines how vertex indices are interpreted.
     */
    enum class TriangleMode : uint8_t
    {
        Triangles = 3, ///< Separate triangles (3 indices per face).
        TriangleStrip = 4 ///< Triangle strip (shared vertices).
    };

    /** @} */ // end of MeshEnums

} // namespace borealis::nwn::mdl
