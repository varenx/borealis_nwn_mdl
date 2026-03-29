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

#include <filesystem>
#include <span>
#include "MdlStructures.hpp"
#include "borealis/nwn/mdl/Model.hpp"

namespace borealis::nwn::mdl::internal
{

    class BinaryMdlParser
    {
    public:
        auto parse(std::span<const std::byte> data, const std::filesystem::path& resourcePath)
            -> Result<Model>;

    private:
        static void parseModelHeader(const ModelHeader& header, Model& model);
        auto parseAnimation(uint32_t offset) -> Animation;

        auto parseNode(uint32_t offset) -> std::unique_ptr<Node>;
        void parseNodeHeader(const NodeHeader& header, NodeBase& node) const;
        void parseControllers(const NodeHeader& header, NodeBase& node) const;

        [[nodiscard]] auto parseDummyNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseLightNode(uint32_t offset) const -> std::unique_ptr<Node>;
        void parseLightControllers(const NodeHeader& header, LightNode& light) const;
        [[nodiscard]] auto parseEmitterNode(uint32_t offset) const -> std::unique_ptr<Node>;
        void parseEmitterControllers(const NodeHeader& header, EmitterNode& emitter) const;
        [[nodiscard]] auto parseCameraNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseReferenceNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseTriMeshNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseSkinMeshNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseAnimMeshNode(uint32_t offset) const -> std::unique_ptr<Node>;
        [[nodiscard]] auto parseDanglyMeshNode(uint32_t offset) const -> std::unique_ptr<Node>;
        auto parseAABBMeshNode(uint32_t offset) -> std::unique_ptr<Node>;

        void parseMeshData(const MeshHeader& header, MeshData& mesh) const;
        auto parseAABBTree(uint32_t offset) -> std::unique_ptr<AABBEntry>;

        void parseChildren(const NodeHeader& header, NodeBase& node);

        template <typename T>
        auto resolveModelPtr(uint32_t offset) const -> const T*
        {
            if (offset == 0 || offset == 0xFFFFFFFF)
                return nullptr;
            return reinterpret_cast<const T*>(m_ModelData + offset);
        }

        template <typename T>
        auto resolveRawPtr(uint32_t offset) const -> const T*
        {
            if (offset == 0xFFFFFFFF)
                return nullptr;
            return reinterpret_cast<const T*>(m_RawData + offset);
        }

        template <typename T>
        auto readArray(const ArrayHeader& header) const -> std::span<const T>
        {
            if (header.count == 0 || header.offset == 0)
            {
                return {};
            }
            return {resolveModelPtr<T>(header.offset), header.count};
        }

        const std::byte* m_ModelData{nullptr};
        const std::byte* m_RawData{nullptr};
        size_t m_ModelDataSize{0};
        size_t m_RawDataSize{0};
    };

} // namespace borealis::nwn::mdl::internal
