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
 * @file Controller.hpp
 * @brief Animation controller data structures.
 *
 * This file defines structures for animation controllers, which store
 * keyframe data for animating node properties like position, orientation,
 * scale, colors, and various emitter parameters.
 */

#include <vector>
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Raw controller key data from binary format.
     *
     * This structure matches the binary MDL format and contains
     * metadata about a controller's keyframes. The actual keyframe
     * times and values are stored separately in controller data arrays.
     */
    struct ControllerKey
    {
        ControllerType type{}; ///< What property this controller animates.
        int16_t rowCount{1}; ///< Number of keyframes.
        int16_t keyOffset{0}; ///< Offset to time values in data array.
        int16_t dataOffset{0}; ///< Offset to value data in data array.
        int8_t columnCount{0}; ///< Values per keyframe (determines data type).
        bool isBezier{false}; ///< True if columnCount indicates bezier data.
    };

    /**
     * @brief Single keyframe with time and value.
     *
     * Stores a value at a specific time for animation interpolation.
     * For bezier interpolation, also stores tangent values.
     *
     * @tparam T The value type (Vec3, Quat, float, etc.)
     */
    template <typename T>
    struct Keyframe
    {
        float time{0.0f}; ///< Time in seconds from animation start.
        T value{}; ///< The value at this keyframe.
        T inTangent{}; ///< Incoming bezier tangent (bezier only).
        T outTangent{}; ///< Outgoing bezier tangent (bezier only).
    };

    /** @brief Position keyframe (Vec3 value). */
    using PositionKeyframe = Keyframe<glm::vec3>;

    /** @brief Orientation keyframe (quaternion value). */
    using OrientationKeyframe = Keyframe<glm::quat>;

    /** @brief Scale keyframe (uniform scale factor). */
    using ScaleKeyframe = Keyframe<float>;

    /** @brief Color keyframe (RGB value). */
    using ColorKeyframe = Keyframe<glm::vec3>;

    /** @brief Generic float keyframe. */
    using FloatKeyframe = Keyframe<float>;

    /**
     * @brief Position animation controller.
     *
     * Stores keyframes for animating a node's position.
     * Supports both linear and bezier interpolation.
     */
    struct PositionController
    {
        std::vector<PositionKeyframe> keyframes; ///< Position keyframes.
        bool isBezier{false}; ///< Use bezier interpolation if true.
    };

    /**
     * @brief Orientation animation controller.
     *
     * Stores keyframes for animating a node's rotation.
     * Uses spherical linear interpolation (slerp) between keyframes.
     */
    struct OrientationController
    {
        std::vector<OrientationKeyframe> keyframes; ///< Rotation keyframes.
    };

    /**
     * @brief Scale animation controller.
     *
     * Stores keyframes for animating a node's uniform scale.
     */
    struct ScaleController
    {
        std::vector<ScaleKeyframe> keyframes; ///< Scale keyframes.
        bool isBezier{false}; ///< Use Hermite interpolation if true.
    };

    /**
     * @brief Color animation controller.
     *
     * Stores keyframes for animating RGB colors (lights, emitters).
     */
    struct ColorController
    {
        std::vector<ColorKeyframe> keyframes; ///< Color keyframes.
    };

    /**
     * @brief Generic float animation controller.
     *
     * Used for animating single-value properties like alpha,
     * radius, birth rate, and other emitter parameters.
     */
    struct FloatController
    {
        std::vector<FloatKeyframe> keyframes; ///< Float keyframes.
    };

} // namespace borealis::nwn::mdl
