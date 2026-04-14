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
 * @file Animation.hpp
 * @brief Animation data structures.
 *
 * This file defines structures for storing animation data including
 * timed events and the animation node tree that contains keyframe
 * controllers for animating model nodes.
 */

#include <memory>
#include <string>
#include <vector>
#include "Node.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Animation event triggered at a specific time.
     *
     * Events are used to synchronize game logic with animation playback,
     * such as footstep sounds or weapon impact effects.
     */
    struct AnimationEvent
    {
        float time{0.0f}; ///< Time in seconds from animation start.
        std::string name; ///< Event identifier string.
    };

    /**
     * @brief Complete animation data.
     *
     * Contains metadata about the animation and a node tree that mirrors
     * the model's node hierarchy but contains only animation keyframe data.
     */
    struct Animation
    {
        std::string name; ///< Animation name (e.g., "walk", "attack1").
        float length{0.0f}; ///< Duration in seconds.
        float transitionTime{0.25f}; ///< Blend time when transitioning to this animation.
        std::string animRoot; ///< Root node name (may differ from model root).

        /// Uniform scale applied to animation-controller positions at playback time.
        /// Captured from the owning model's `setanimationscale` at load/merge time so
        /// animations inherited from a supermodel retain the supermodel's scale.
        float animationScale{1.0f};

        std::vector<AnimationEvent> events; ///< Timed events during playback.

        /**
         * @brief Animation node tree.
         *
         * Mirrors the model node tree but contains only nodes with animation
         * controllers. Nodes without animation data may be omitted.
         */
        std::unique_ptr<Node> rootNode;
    };

} // namespace borealis::nwn::mdl
