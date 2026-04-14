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

#include <charconv>
#include <filesystem>
#include <string_view>
#include <unordered_map>
#include "borealis/nwn/mdl/Model.hpp"

namespace borealis::nwn::mdl::internal
{

    class AsciiMdlParser
    {
    public:
        auto parse(std::string_view text, const std::filesystem::path& resourcePath)
            -> Result<Model>;

    private:
        void skipWhitespace();
        void skipSpacesOnly();
        void skipWhitespaceAndComments();
        void skipLine();
        void skipToNextLine();
        auto readToken() -> std::string_view;
        auto peekToken() -> std::string_view;
        auto matchToken(std::string_view expected) -> bool;
        auto readFloat() -> float;
        auto readInt() -> int;
        auto readVec3() -> glm::vec3;
        auto readVec2() -> glm::vec2;
        auto readQuat() -> glm::quat;

        void parseModelHeader(Model& model);
        void parseGeometry(Model& model);
        auto parseAnimation(const std::string& modelName) -> Animation;

        auto parseNode() -> std::unique_ptr<Node>;
        void parseNodeAttributes(Node& node, std::string_view nodeType);

        void parseLightAttributes(LightNode& node);
        void parseEmitterAttributes(EmitterNode& node);
        void parseReferenceAttributes(ReferenceNode& node);
        void parseMeshAttributes(MeshData& mesh, std::string_view nodeType);
        void parseSkinAttributes(SkinMeshNode& node);
        void parseAnimMeshAttributes(AnimMeshNode& node);
        void parseDanglyAttributes(DanglyMeshNode& node);
        void parseAABBAttributes(AABBMeshNode& node);

        void parseVertices(MeshData& mesh, int count);
        void parseTVerts(MeshData& mesh, int channel, int count);
        void parseFaces(MeshData& mesh, int count);
        void parseColors(MeshData& mesh, int count);
        void parseWeights(SkinMeshNode& node, int count);
        void parseConstraints(DanglyMeshNode& node, int count);
        auto parseAABBEntry() -> std::unique_ptr<AABBEntry>;
        void parseMultiMaterial(AABBMeshNode& node, int count);
        void parseNormals(MeshData& mesh, int count);
        void parseTangents(MeshData& mesh, int count);
        static void expandMesh(MeshData& mesh);

        void parseControllerKey(NodeBase& node, std::string_view keyType);
        void parseEmitterControllerKey(EmitterNode& emitter, std::string_view keyType);

        std::unordered_map<std::string, Node*> m_NodesByName;
        std::vector<std::pair<std::string, std::string>> m_PendingParents;

        std::string_view m_Text;
        size_t m_Pos{0};
        size_t m_Line{1};
        std::filesystem::path m_ResourcePath;
    };

} // namespace borealis::nwn::mdl::internal
