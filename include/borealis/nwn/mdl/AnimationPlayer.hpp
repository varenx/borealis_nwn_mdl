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
 * @file AnimationPlayer.hpp
 * @brief Animation playback and interpolation.
 *
 * This file defines the AnimationPlayer class which handles playing
 * animations on models, interpolating keyframes, and providing
 * animated transforms for rendering.
 */

#include <functional>
#include <string>
#include <unordered_map>
#include "Animation.hpp"
#include "Controller.hpp"
#include "Model.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Animation playback state.
     */
    enum class PlaybackState
    {
        Stopped, ///< Animation is not playing.
        Playing, ///< Animation is actively playing.
        Paused ///< Animation is paused at current time.
    };

    /**
     * @brief Callback type for animation events.
     *
     * Called when an animation event is reached during playback.
     */
    using EventCallback = std::function<void(const std::string& eventName)>;

    /**
     * @brief Interpolated transform for a single node.
     *
     * Contains the current animated position, orientation, and scale
     * for a node during animation playback.
     */
    struct AnimatedTransform
    {
        glm::vec3 position{0.0f}; ///< Animated position.
        glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f}; ///< Animated rotation.
        float scale{1.0f}; ///< Animated scale.
        bool hasAnimation{false}; ///< True if node has animation data.
    };

    /**
     * @brief Interpolated emitter properties for particle rendering.
     *
     * Contains current values for all animatable emitter parameters.
     */
    struct AnimatedEmitterProperties
    {
        float birthRate{0.0f}; ///< Current birth rate.
        float lifeExp{1.0f}; ///< Current particle lifetime.
        float velocity{0.0f}; ///< Current velocity.
        float randVel{0.0f}; ///< Current random velocity.
        float spread{0.0f}; ///< Current spread angle.
        float particleRot{0.0f}; ///< Current particle rotation.
        float mass{0.0f}; ///< Current mass.
        glm::vec3 colorStart{1.0f, 1.0f, 1.0f}; ///< Current start color.
        glm::vec3 colorMid{1.0f, 1.0f, 1.0f}; ///< Current mid color.
        glm::vec3 colorEnd{1.0f, 1.0f, 1.0f}; ///< Current end color.
        float alphaStart{1.0f}; ///< Current start alpha.
        float alphaMid{1.0f}; ///< Current mid alpha.
        float alphaEnd{0.0f}; ///< Current end alpha.
        float sizeStart{1.0f}; ///< Current start size.
        float sizeMid{1.0f}; ///< Current mid size.
        float sizeEnd{1.0f}; ///< Current end size.
        float xSize{0.0f}; ///< Current X dimension.
        float ySize{0.0f}; ///< Current Y dimension.
        float fps{0.0f}; ///< Current animation FPS.
        float grav{0.0f}; ///< Current gravity.
        bool hasAnimation{false}; ///< True if emitter has animation data.
    };

    /**
     * @brief Animation playback controller.
     *
     * Manages animation playback on a model, handling keyframe interpolation,
     * event firing, and providing animated transforms for rendering.
     *
     * @note Not thread-safe. Update and rendering access should be synchronized.
     */
    class AnimationPlayer
    {
    public:
        AnimationPlayer() = default;
        ~AnimationPlayer() = default;

        /**
         * @brief Set the model to animate.
         * @param model Pointer to the model (must remain valid during playback).
         */
        void setModel(Model* model);

        /// @name Playback Control
        /// @{

        /**
         * @brief Play an animation by name.
         * @param animName Name of the animation to play.
         */
        void play(const std::string& animName);

        /**
         * @brief Play an animation by index.
         * @param animIndex Index into the model's animation list.
         */
        void play(size_t animIndex);

        /**
         * @brief Stop playback and reset to beginning.
         */
        void stop();

        /**
         * @brief Pause playback at current time.
         */
        void pause();

        /**
         * @brief Resume paused playback.
         */
        void resume();

        /// @}

        /**
         * @brief Update animation state.
         *
         * Call this each frame to advance the animation and update
         * interpolated transforms.
         *
         * @param deltaTime Time elapsed since last update in seconds.
         */
        void update(float deltaTime);

        /// @name Playback Settings
        /// @{

        /**
         * @brief Set whether animation loops.
         * @param loop True to loop, false to stop at end.
         */
        void setLooping(bool loop)
        {
            m_Looping = loop;
        }

        /**
         * @brief Check if looping is enabled.
         * @return True if animation will loop.
         */
        auto isLooping() const -> bool
        {
            return m_Looping;
        }

        /**
         * @brief Set playback speed multiplier.
         * @param speed Speed multiplier (1.0 = normal, 2.0 = double speed).
         */
        void setPlaybackSpeed(float speed)
        {
            m_PlaybackSpeed = speed;
        }

        /**
         * @brief Get playback speed multiplier.
         * @return Current speed multiplier.
         */
        auto getPlaybackSpeed() const -> float
        {
            return m_PlaybackSpeed;
        }

        /// @}

        /// @name State Queries
        /// @{

        /**
         * @brief Get current playback state.
         * @return Current state (Stopped, Playing, or Paused).
         */
        auto getState() const -> PlaybackState
        {
            return m_State;
        }

        /**
         * @brief Get current playback time.
         * @return Time in seconds from animation start.
         */
        auto getCurrentTime() const -> float
        {
            return m_CurrentTime;
        }

        /**
         * @brief Get the length of the current animation.
         * @return Duration in seconds, or 0 if no animation.
         */
        auto getAnimationLength() const -> float;

        /**
         * @brief Get the name of the current animation.
         * @return Animation name, or empty if none playing.
         */
        auto getCurrentAnimationName() const -> const std::string&
        {
            return m_CurrentAnimName;
        }

        /**
         * @brief Get the index of the current animation.
         * @return Animation index in the model's animation list.
         */
        auto getCurrentAnimationIndex() const -> size_t
        {
            return m_CurrentAnimIndex;
        }

        /// @}

        /**
         * @brief Seek to a specific time in the animation.
         * @param time Time in seconds from animation start.
         */
        void setTime(float time);

        /// @name Animation Queries
        /// @{

        /**
         * @brief Get names of all animations in the model.
         * @return Vector of animation names.
         */
        auto getAnimationNames() const -> std::vector<std::string>;

        /**
         * @brief Get number of animations in the model.
         * @return Animation count.
         */
        auto getAnimationCount() const -> size_t;

        /// @}

        /// @name Animated Data Access
        /// @{

        /**
         * @brief Get interpolated transforms for all animated nodes.
         * @return Map of node name to animated transform.
         */
        auto getAnimatedTransforms() const
            -> const std::unordered_map<std::string, AnimatedTransform>&
        {
            return m_AnimatedTransforms;
        }

        /**
         * @brief Get world-space bone matrices for skinned meshes.
         * @return Map of bone name to world-space transform matrix.
         */
        auto getBoneMatrices() const -> const std::unordered_map<std::string, glm::mat4>&
        {
            return m_BoneMatrices;
        }

        /**
         * @brief Get animated emitter properties.
         *
         * Returns current interpolated values for emitter parameters.
         * If stopped, returns the last known values.
         *
         * @return Map of emitter node name to animated properties.
         */
        auto getAnimatedEmitterProperties() const
            -> const std::unordered_map<std::string, AnimatedEmitterProperties>&
        {
            if (m_State == PlaybackState::Stopped && !m_PersistentEmitterProperties.empty())
            {
                return m_PersistentEmitterProperties;
            }
            return m_AnimatedEmitterProperties;
        }

        /// @}

        /**
         * @brief Set callback for animation events.
         * @param callback Function called when events are reached.
         */
        void setEventCallback(EventCallback callback)
        {
            m_EventCallback = std::move(callback);
        }

    private:
        void applyAnimation();
        void applyAnimationToNode(const Node* animNode, const Node* modelNode);
        static auto findNodeByName(const Node* root, const std::string& name) -> const Node*;
        void calculateBoneMatrices();
        void calculateBoneMatricesRecursive(const Node* node, const glm::mat4& parentTransform);
        void processEvents(float prevTime, float currTime);

        Model* m_Model{nullptr};
        const Animation* m_CurrentAnim{nullptr};
        std::string m_CurrentAnimName;
        size_t m_CurrentAnimIndex{0};

        PlaybackState m_State{PlaybackState::Stopped};
        float m_CurrentTime{0.0f};
        float m_PlaybackSpeed{1.0f};
        bool m_Looping{true};

        std::unordered_map<std::string, AnimatedTransform> m_AnimatedTransforms;
        std::unordered_map<std::string, glm::mat4> m_BoneMatrices;
        std::unordered_map<std::string, AnimatedEmitterProperties> m_AnimatedEmitterProperties;
        std::unordered_map<std::string, AnimatedEmitterProperties> m_PersistentEmitterProperties;

        EventCallback m_EventCallback;
        size_t m_LastEventIndex{0};
    };

} // namespace borealis::nwn::mdl
