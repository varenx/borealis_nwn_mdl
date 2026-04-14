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

#include <cstdint>

namespace borealis::nwn::mdl::internal
{

#pragma pack(push, 1)

    struct FileHeader
    {
        uint32_t zero; // Always 0 for binary format
        uint32_t rawDataOffset; // Offset to raw vertex/UV data section
        uint32_t rawDataSize; // Size of raw data section
    };
    static_assert(sizeof(FileHeader) == 12);

    struct Vec2
    {
        float x, y;
    };

    struct Vec3
    {
        float x, y, z;
    };

    // Binary on-disk quaternion layout is xyzw (spec nwn-mdl-format v5 §qbone_ref_inv,
    // §Base Animated Controllers). Fields must stay in this order because this struct
    // is read directly from #pragma pack(1) binary buffers.
    struct Quaternion
    {
        float x, y, z, w;
    };

    struct ArrayHeader
    {
        uint32_t offset;
        uint32_t count;
        uint32_t allocated;
    };

    struct GeometryHeader
    {
        uint32_t geometryRoutines[2];
        char name[64];
        uint32_t geometryOffset;
        uint32_t nodeCount;
        ArrayHeader rtArray1;
        ArrayHeader rtArray2;
        uint32_t unknown2;
        uint8_t geometryType;
        uint8_t padding[3];
    };

    struct ModelHeader : GeometryHeader
    {
        // Deprecated: on-disk bytes 112 (m_bIsTile) and 113 (m_bIsCharacter).
        // Per the NWN MDL v5 spec these fields may contain garbage from the
        // original 32-bit heap. Use `classification` (m_nTypeMask) instead.
        uint8_t deprecatedTileCharFlags[2];
        uint8_t classification;
        uint8_t fog;
        uint32_t refCount;
        ArrayHeader animations;
        uint32_t superModelOffset;
        Vec3 boundMin;
        Vec3 boundMax;
        float radius;
        float animationScale;
        char superModelName[64];
    };

    struct AnimationHeader : GeometryHeader
    {
        float length;
        float transitionTime;
        char animRoot[64];
        ArrayHeader events;
    };

    struct AnimationEvent
    {
        float time;
        char name[32];
    };

    struct ControllerKeyData
    {
        int32_t type;
        int16_t rows;
        int16_t keyOffset;
        int16_t dataOffset;
        int8_t columns;
        int8_t padding;
    };

    struct FaceData
    {
        Vec3 planeNormal;
        float planeDistance;
        uint32_t surface;
        int16_t adjacentFaces[3];
        uint16_t vertexIndices[3];
    };

    struct NodeHeader
    {
        uint32_t nodeRoutines[6];
        uint32_t inheritColor;
        int32_t partNumber;
        char name[32];
        uint32_t geometryHeaderOffset;
        uint32_t parentNodeOffset;
        ArrayHeader children;
        ArrayHeader controllerKeys;
        ArrayHeader controllerData;
        uint32_t flags;
    };

    struct LightNodeData : NodeHeader
    {
        float flareRadius;
        ArrayHeader something1;
        ArrayHeader flareSizes;
        ArrayHeader flarePositions;
        ArrayHeader flareColorShifts;
        ArrayHeader textureNames;
        uint32_t lightPriority;
        uint32_t ambientOnly;
        uint32_t dynamicType;
        uint32_t affectDynamic;
        uint32_t shadow;
        uint32_t generateFlare;
        uint32_t fadingLight;
    };

    struct EmitterNodeData : NodeHeader
    {
        float deadSpace;
        float blastRadius;
        float blastLength;
        uint32_t xGrid;
        uint32_t yGrid;
        uint32_t spawnType;
        char update[32];
        char render[32];
        char blend[32];
        char texture[64];
        char chunkName[16];
        uint32_t twoSidedTex;
        uint32_t loop;
        uint16_t renderOrder;
        uint16_t pad;
        uint32_t emitterFlags;
    };

    struct ReferenceNodeData : NodeHeader
    {
        char refModel[64];
        uint32_t reattachable;
    };

    struct MeshHeader : NodeHeader
    {
        uint32_t meshRoutines[2];
        ArrayHeader faces;
        Vec3 boundMin;
        Vec3 boundMax;
        float radius;
        Vec3 average;
        Vec3 diffuse;
        Vec3 ambient;
        Vec3 specular;
        float shininess;
        uint32_t shadow;
        uint32_t beaming;
        uint32_t render;
        uint32_t transparencyHint;
        uint32_t renderHint;
        char textures[3][64];
        char materialName[64];
        uint32_t tileFade;
        ArrayHeader vertexIndices;
        ArrayHeader leftOverFaces;
        ArrayHeader vertexIndicesCount;
        ArrayHeader rawVertexIndices;
        uint32_t something3Offset;
        uint32_t something3Count;
        uint8_t triangleMode;
        uint8_t pad[3];
        uint32_t tempMeshData;
        uint32_t vertsOffset;
        uint16_t vertexCount;
        uint16_t textureCount;
        uint32_t tvertsOffset[4];
        uint32_t normalsOffset;
        uint32_t colorsOffset;
        // NWN:EE tangent-related volatile tokens. The three *basisRow fields and
        // *halfAngleToken are deprecated holdovers from original NWN; current
        // engines only use tangentToken and handednessToken.
        uint32_t tangentBasisRow1Token; ///< Deprecated (m_hTangentBasisRow1).
        uint32_t tangentBasisRow2Token; ///< Deprecated (m_hTangentBasisRow2).
        uint32_t tangentBasisRow3Token; ///< Deprecated (m_hTangentBasisRow3).
        uint32_t tangentToken; ///< NWN:EE volatile offset to float[N*3] tangents.
        uint32_t halfAngleToken; ///< Deprecated (m_hHalfAngleToken).
        uint32_t handednessToken; ///< NWN:EE volatile offset to float[N] handedness.
        uint8_t lightMapped;
        uint8_t rotateTexture;
        uint16_t pad2;
        float faceNormalSumDiv2;
        uint32_t unknown1;
    };

    struct SkinMeshHeader : MeshHeader
    {
        ArrayHeader weights;
        uint32_t skinWeightsOffset;
        uint32_t skinBoneRefsOffset;
        uint32_t nodeToBoneMapOffset;
        uint32_t nodeToBoneCount;
        ArrayHeader qBoneRefInv;
        ArrayHeader tBoneRefInv;
        ArrayHeader boneConstantIndices;
        /// `indexmapping[64]` per the MDL v5 spec — bone slot → node partNumber.
        /// `MAX_SKIN_BONES = 64`; earlier revisions of this struct used 17 and silently
        /// dropped any bone past slot 16 because the header was 92 bytes shorter than
        /// the on-disk layout.
        int16_t boneNodeNumbers[64];
    };
    struct AnimMeshHeader : MeshHeader
    {
        float samplePeriod;
        ArrayHeader animVerts;
        ArrayHeader animTVerts;
        ArrayHeader animNormals;
        uint32_t vertexSetsOffset;
        uint32_t textureSetsOffset;
        uint32_t vertexSetCount;
        uint32_t textureSetCount;
    };

    struct DanglyMeshHeader : MeshHeader
    {
        ArrayHeader constraints;
        float displacement;
        float tightness;
        float period;
    };

    struct AABBMeshHeader : MeshHeader
    {
        uint32_t aabbTreeOffset;
    };

    struct AABBEntryData
    {
        Vec3 boundMin;
        Vec3 boundMax;
        uint32_t leftOffset;
        uint32_t rightOffset;
        uint32_t leafFace;
        uint32_t direction; ///< Spec: split-axis bitmask (see AABBDirection).
    };

#pragma pack(pop)

} // namespace borealis::nwn::mdl::internal
