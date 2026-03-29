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
 * @file Model.hpp
 * @brief Complete model structure and helper methods.
 *
 * This file defines the Model struct which represents a fully loaded
 * MDL model including its node hierarchy, animations, bounding volume,
 * and resource path.
 */

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Animation.hpp"
#include "Node.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Complete model structure.
     *
     * Represents a fully loaded MDL model with all its data including
     * the node hierarchy, animations, bounding volumes, and metadata.
     */
    struct Model
    {
        std::string name; ///< Model name (from file or header).
        std::string superModelName; ///< Parent model for animation inheritance.
        ModelClassification classification{ModelClassification::Unknown}; ///< Model type.
        bool fog{true}; ///< Whether fog affects this model.
        float animationScale{1.0f}; ///< Scale factor for animations.

        /// @name Bounding Volume
        /// @{
        glm::vec3 boundingBoxMin{0.0f}; ///< Axis-aligned bounding box minimum.
        glm::vec3 boundingBoxMax{0.0f}; ///< Axis-aligned bounding box maximum.
        float radius{0.0f}; ///< Bounding sphere radius.
        /// @}

        std::unique_ptr<Node> rootNode; ///< Root of the node hierarchy.
        std::vector<Animation> animations; ///< All animations for this model.

        /**
         * @brief Resource path for loading textures.
         *
         * Set to the directory containing the MDL file when loaded from
         * filesystem. Used by texture loaders to find associated textures.
         */
        std::filesystem::path resourcePath;

        /**
         * @brief Find a node by name.
         *
         * Performs a recursive depth-first search of the node hierarchy.
         *
         * @param nodeName Name of the node to find.
         * @return Pointer to the node, or nullptr if not found.
         */
        auto findNode(const std::string& nodeName) -> Node*;

        /**
         * @brief Find a node by name (const version).
         * @param nodeName Name of the node to find.
         * @return Const pointer to the node, or nullptr if not found.
         */
        [[nodiscard]] auto findNode(const std::string& nodeName) const -> const Node*;

        /**
         * @brief Find an animation by name.
         * @param animName Name of the animation (e.g., "walk", "attack1").
         * @return Pointer to the animation, or nullptr if not found.
         */
        auto findAnimation(const std::string& animName) -> Animation*;

        /**
         * @brief Find an animation by name (const version).
         * @param animName Name of the animation.
         * @return Const pointer to the animation, or nullptr if not found.
         */
        [[nodiscard]] auto findAnimation(const std::string& animName) const -> const Animation*;

        /**
         * @brief Get all mesh nodes in the model.
         *
         * Traverses the node hierarchy and collects all nodes that
         * contain mesh data (TriMesh, SkinMesh, AnimMesh, DanglyMesh, AABBMesh).
         *
         * @return Vector of pointers to mesh nodes.
         */
        [[nodiscard]] auto getMeshNodes() const -> std::vector<const Node*>;
    };

    // Implementation of inline methods

    inline auto Model::findNode(const std::string& nodeName) -> Node*
    {
        if (!rootNode)
            return nullptr;

        std::function<Node*(Node*)> search = [&](Node* node) -> Node*
        {
            if (node->base().name == nodeName)
                return node;
            for (auto& child : node->base().children)
            {
                if (auto found = search(child.get()))
                    return found;
            }
            return nullptr;
        };

        return search(rootNode.get());
    }

    inline auto Model::findNode(const std::string& nodeName) const -> const Node*
    {
        return const_cast<Model*>(this)->findNode(nodeName);
    }

    inline auto Model::findAnimation(const std::string& animName) -> Animation*
    {
        for (auto& anim : animations)
        {
            if (anim.name == animName)
                return &anim;
        }
        return nullptr;
    }

    inline auto Model::findAnimation(const std::string& animName) const -> const Animation*
    {
        return const_cast<Model*>(this)->findAnimation(animName);
    }

    inline auto Model::getMeshNodes() const -> std::vector<const Node*>
    {
        std::vector<const Node*> meshNodes;

        std::function<void(const Node*)> collect = [&](const Node* node)
        {
            if (auto flags = static_cast<uint32_t>(node->type);
                flags & static_cast<uint32_t>(NodeFlags::HasMesh))
            {
                meshNodes.emplace_back(node);
            }
            for (const auto& child : node->base().children)
            {
                collect(child.get());
            }
        };

        if (rootNode)
        {
            collect(rootNode.get());
        }

        return meshNodes;
    }

} // namespace borealis::nwn::mdl
