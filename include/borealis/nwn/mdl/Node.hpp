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
 * @file Node.hpp
 * @brief MDL node hierarchy and node type definitions.
 *
 * This file defines the node types that form the hierarchical structure
 * of MDL models. Each node type contains specific data for its purpose:
 * transforms, meshes, lights, emitters, etc.
 *
 * The Node struct uses std::variant to provide type-safe polymorphism
 * for the different node types.
 */

#include <memory>
#include <string>
#include <variant>
#include <vector>
#include "Controller.hpp"
#include "Mesh.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    // Forward declaration
    struct Node;

    /**
     * @brief Base node data common to all node types.
     *
     * Contains the name, transform, controller data, and child nodes
     * that all node types share.
     */
    struct NodeBase
    {
        std::string name; ///< Node name (unique within model).
        int32_t partNumber{-1}; ///< Part number for compositing (-1 if not a part).
        uint32_t inheritColor{0}; ///< Whether to inherit parent color.

        /// @name Raw Controller Data
        /// Raw data from the binary format, used during parsing.
        /// @{
        std::vector<ControllerKey> controllerKeys; ///< Controller metadata.
        std::vector<float> controllerData; ///< Controller keyframe data.
        /// @}

        /// @name Parsed Controllers
        /// Extracted from raw data for easier access.
        /// @{
        std::optional<PositionController> positionController; ///< Position animation.
        std::optional<OrientationController> orientationController; ///< Rotation animation.
        std::optional<ScaleController> scaleController; ///< Scale animation.
        /// @}

        /// @name Default Transform
        /// Rest pose transform values, extracted from controllers or set to defaults.
        /// @{
        glm::vec3 position{0.0f, 0.0f, 0.0f}; ///< Local position.
        glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f}; ///< Local rotation.
        float scale{1.0f}; ///< Uniform scale.
        /// @}

        std::vector<std::unique_ptr<Node>> children; ///< Child nodes.
    };

    /**
     * @brief Transform-only node with no additional data.
     *
     * Used as a grouping node or attachment point in the hierarchy.
     */
    struct DummyNode : NodeBase
    {
    };

    /**
     * @brief Point or spot light source.
     *
     * Contains light properties including color, radius, and optional lens flare.
     */
    struct LightNode : NodeBase
    {
        float flareRadius{0.0f}; ///< Lens flare size.
        uint32_t lightPriority{5}; ///< Rendering priority (0-5).
        bool ambientOnly{false}; ///< Only contribute to ambient lighting.
        uint32_t dynamicType{1}; ///< Dynamic light type (0-2).
        bool affectDynamic{true}; ///< Affect dynamic objects.
        bool shadow{true}; ///< Cast shadows.
        bool generateFlare{false}; ///< Generate lens flare effect.
        bool fadingLight{true}; ///< Light fades with distance.
        LightFlare flare; ///< Lens flare configuration.

        /// @name Animated Properties
        /// Can be animated via controllers.
        /// @{
        glm::vec3 color{1.0f, 1.0f, 1.0f}; ///< Light color (RGB, 0-1).
        float radius{5.0f}; ///< Light range.
        float multiplier{1.0f}; ///< Intensity multiplier.
        /// @}
    };

    /**
     * @brief Particle system emitter.
     *
     * Contains all parameters for particle emission, appearance, and physics.
     * Many properties can be animated via controllers.
     */
    struct EmitterNode : NodeBase
    {
        /// @name Emitter Type
        /// String identifiers for emitter behavior.
        /// @{
        std::string update{"fountain"}; ///< Update type: fountain, single, explosion, lightning.
        std::string render{"normal"}; ///< Render type: normal, linked, billboard_to_local_z, etc.
        std::string blend{"normal"}; ///< Blend mode: normal, punch-through, lighten.
        std::string texture; ///< Particle texture name.
        std::string chunkName; ///< Chunk model name (for chunk emitters).
        /// @}

        /// @name Emitter Configuration
        /// @{
        float deadSpace{0.0f}; ///< Dead space around emitter.
        float blastRadius{0.0f}; ///< Blast radius for explosions.
        float blastLength{0.0f}; ///< Blast length.
        uint32_t xGrid{1}; ///< Sprite sheet X divisions.
        uint32_t yGrid{1}; ///< Sprite sheet Y divisions.
        uint32_t spawnType{0}; ///< 0=particles/sec, 1=particles/meter.
        bool twoSidedTex{false}; ///< Two-sided texture rendering.
        bool loop{false}; ///< Loop animation.
        uint16_t renderOrder{0}; ///< Render sorting order.
        uint32_t flags{0}; ///< EmitterFlags bitmask.
        /// @}

        /// @name Emission Parameters
        /// Control how particles are spawned.
        /// @{
        float birthRate{10.0f}; ///< Particles per second.
        float lifeExp{1.0f}; ///< Particle lifetime in seconds.
        float velocity{0.0f}; ///< Initial velocity.
        float randVel{0.0f}; ///< Random velocity variance.
        float spread{0.0f}; ///< Emission cone angle (degrees, 0-360).
        float particleRot{0.0f}; ///< Particle rotation speed (rotations/sec).
        float mass{0.0f}; ///< Particle mass (positive=falls, negative=floats).
        /// @}

        /// @name Particle Colors
        /// Color at start, middle, and end of particle lifetime.
        /// @{
        glm::vec3 colorStart{1.0f, 1.0f, 1.0f}; ///< Start color.
        glm::vec3 colorMid{1.0f, 1.0f, 1.0f}; ///< Mid-life color.
        glm::vec3 colorEnd{1.0f, 1.0f, 1.0f}; ///< End color.
        /// @}

        /// @name Particle Alpha
        /// Opacity at start, middle, and end of particle lifetime.
        /// @{
        float alphaStart{1.0f}; ///< Start alpha.
        float alphaMid{1.0f}; ///< Mid-life alpha.
        float alphaEnd{0.0f}; ///< End alpha.
        /// @}

        /// @name Particle Size
        /// Size at start, middle, and end of particle lifetime.
        /// @{
        float sizeStart{1.0f}; ///< Start size.
        float sizeMid{1.0f}; ///< Mid-life size.
        float sizeEnd{1.0f}; ///< End size.
        float sizeStartY{0.0f}; ///< Start Y size (if non-uniform).
        float sizeMidY{0.0f}; ///< Mid-life Y size.
        float sizeEndY{0.0f}; ///< End Y size.
        /// @}

        /// @name Lifetime Percentages
        /// Where in the particle lifetime the mid values apply.
        /// @{
        float percentStart{0.0f}; ///< Start percentage.
        float percentMid{0.5f}; ///< Mid percentage.
        float percentEnd{1.0f}; ///< End percentage.
        /// @}

        /// @name Emitter Dimensions
        /// @{
        float xSize{0.0f}; ///< Horizontal spawn area (cm).
        float ySize{0.0f}; ///< Vertical spawn area (cm).
        /// @}

        /// @name Sprite Animation
        /// @{
        float fps{0.0f}; ///< Sprite animation FPS.
        float frameStart{0.0f}; ///< Start frame.
        float frameEnd{0.0f}; ///< End frame.
        /// @}

        /// @name Physics
        /// @{
        float bounceCo{0.0f}; ///< Bounce coefficient.
        float grav{0.0f}; ///< Gravity strength (m/s^2).
        float drag{0.0f}; ///< Drag coefficient.
        float threshold{0.0f}; ///< Kill radius from gravity center.
        /// @}

        /// @name Point-to-Point
        /// @{
        float p2pBezier2{0.0f}; ///< Source tangent arc length.
        float p2pBezier3{0.0f}; ///< Target tangent arc length.
        float combineTime{0.0f}; ///< Transition time.
        /// @}

        /// @name Lightning Effect
        /// @{
        float lightningDelay{0.0f}; ///< Lightning delay.
        float lightningRadius{0.0f}; ///< Lightning radius.
        float lightningScale{0.0f}; ///< Lightning scale.
        /// @}

        /// @name Motion Blur
        /// @{
        float blurLength{0.0f}; ///< Motion blur length.
        /// @}

        /// @name Animated Controllers
        /// Controllers for keyframe animation of emitter properties.
        /// @{
        std::optional<FloatController> birthRateController;
        std::optional<FloatController> lifeExpController;
        std::optional<FloatController> velocityController;
        std::optional<FloatController> randVelController;
        std::optional<FloatController> spreadController;
        std::optional<FloatController> particleRotController;
        std::optional<FloatController> massController;
        std::optional<ColorController> colorStartController;
        std::optional<ColorController> colorMidController;
        std::optional<ColorController> colorEndController;
        std::optional<FloatController> alphaStartController;
        std::optional<FloatController> alphaMidController;
        std::optional<FloatController> alphaEndController;
        std::optional<FloatController> sizeStartController;
        std::optional<FloatController> sizeMidController;
        std::optional<FloatController> sizeEndController;
        std::optional<FloatController> xSizeController;
        std::optional<FloatController> ySizeController;
        std::optional<FloatController> fpsController;
        std::optional<FloatController> gravController;
        /// @}
    };

    /**
     * @brief Camera viewpoint node.
     */
    struct CameraNode : NodeBase
    {
        // Camera parameters (currently unused in NWN models)
    };

    /**
     * @brief Reference to an external model.
     *
     * Used to attach external models at this node's location.
     */
    struct ReferenceNode : NodeBase
    {
        std::string refModel; ///< Name of the external model to load.
        bool reattachable{false}; ///< Whether the reference can be swapped at runtime.
    };

    /**
     * @brief Static triangle mesh.
     *
     * Contains geometry data for a non-animated mesh.
     */
    struct TriMeshNode : NodeBase
    {
        MeshData mesh; ///< Geometry and material data.
    };

    /**
     * @brief Skeletal mesh with bone weights.
     *
     * Contains geometry data plus bone influences for skeletal animation.
     */
    struct SkinMeshNode : NodeBase
    {
        MeshData mesh; ///< Geometry and material data.
        std::vector<SkinWeight> weights; ///< Per-vertex weights (ASCII format).
        std::vector<float> skinWeights; ///< Packed weights (4 per vertex, binary).
        std::vector<int16_t> skinBoneRefs; ///< Bone references (4 per vertex).
        /// `indexmapping[64]`: bone slot → owning-model node partNumber. `MAX_SKIN_BONES = 64`.
        std::array<int16_t, 64> boneNodeNumbers{};
        /// Node names for each bone slot, resolved against the owning model's node
        /// hierarchy at parse time. This is what the renderer should key on — the raw
        /// `boneNodeNumbers` are authored in the owning model's partNumber namespace
        /// and become meaningless after a supermodel merge where partNumbers collide.
        std::array<std::string, 64> boneNames;
        std::vector<glm::quat> qBoneRefInv; ///< Inverse bone rotations.
        std::vector<glm::vec3> tBoneRefInv; ///< Inverse bone translations.
    };

    /**
     * @brief Vertex-animated mesh.
     *
     * Contains geometry data plus multiple vertex/UV/normal sets for
     * morphing animation.
     */
    struct AnimMeshNode : NodeBase
    {
        MeshData mesh; ///< Base geometry and material data.
        float samplePeriod{0.0f}; ///< Time between vertex samples.
        std::vector<glm::vec3> animVertices; ///< Vertex keyframe data.
        std::vector<glm::vec2> animTexCoords; ///< UV keyframe data.
        std::vector<glm::vec3> animNormals; ///< Normal keyframe data (if present).
        uint32_t vertexSetCount{0}; ///< Number of vertex animation sets.
        uint32_t textureSetCount{0}; ///< Number of UV animation sets.
    };

    /**
     * @brief Physics-simulated mesh (cloth/hair).
     *
     * Contains geometry data plus constraint values for simple
     * spring-based physics simulation.
     */
    struct DanglyMeshNode : NodeBase
    {
        MeshData mesh; ///< Geometry and material data.
        std::vector<float> constraints; ///< Per-vertex constraint (0=fixed, 1=free).
        float displacement{0.0f}; ///< Maximum displacement distance.
        float tightness{0.0f}; ///< Spring tightness.
        float period{0.0f}; ///< Oscillation period.
    };

    /**
     * @brief Collision mesh with AABB tree.
     *
     * Contains geometry data plus a hierarchical bounding box tree
     * for efficient collision detection.
     */
    struct AABBMeshNode : NodeBase
    {
        MeshData mesh; ///< Geometry and material data.
        std::unique_ptr<AABBEntry> aabbTree; ///< AABB tree root.

        /// Walk-surface material names for walkmesh `aabb` nodes. Each
        /// entry on a face's `surfaceMaterial` indexes into this list.
        /// Empty for non-walkmesh AABB nodes.
        std::vector<std::string> multiMaterial;
    };

    /**
     * @brief Variant type containing all possible node data types.
     */
    using NodeVariant =
        std::variant<DummyNode, LightNode, EmitterNode, CameraNode, ReferenceNode, TriMeshNode,
                     SkinMeshNode, AnimMeshNode, DanglyMeshNode, AABBMeshNode>;

    /**
     * @brief Unified node type with type information.
     *
     * Wraps NodeVariant with a type enum and provides helper methods
     * for accessing the base node data and computing transforms.
     */
    struct Node
    {
        NodeVariant data; ///< Type-specific node data.
        NodeType type{NodeType::Dummy}; ///< Node type identifier.

        /**
         * @brief Get reference to base node data.
         * @return Reference to the NodeBase portion of this node.
         */
        auto base() -> NodeBase&
        {
            return std::visit([](auto& node) -> NodeBase& { return node; }, data);
        }

        /**
         * @brief Get const reference to base node data.
         * @return Const reference to the NodeBase portion of this node.
         */
        [[nodiscard]] auto base() const -> const NodeBase&
        {
            return std::visit([](const auto& node) -> const NodeBase& { return node; }, data);
        }

        /**
         * @brief Compute the local transformation matrix.
         * @return 4x4 transformation matrix from position, orientation, and scale.
         */
        [[nodiscard]] auto getLocalTransform() const -> glm::mat4
        {
            const auto& b = base();
            return createTransformMatrix(b.position, b.orientation, b.scale);
        }
    };

    /**
     * @brief Determine NodeType from binary format flags.
     * @param flags Raw node flags from binary MDL file.
     * @return Corresponding NodeType value.
     */
    inline auto nodeTypeFromFlags(uint32_t flags) -> NodeType
    {
        if (flags & static_cast<uint32_t>(NodeFlags::HasAABB))
            return NodeType::AABBMesh;
        if (flags & static_cast<uint32_t>(NodeFlags::HasDangly))
            return NodeType::DanglyMesh;
        if (flags & static_cast<uint32_t>(NodeFlags::HasAnim))
            return NodeType::AnimMesh;
        if (flags & static_cast<uint32_t>(NodeFlags::HasSkin))
            return NodeType::SkinMesh;
        if (flags & static_cast<uint32_t>(NodeFlags::HasMesh))
            return NodeType::TriMesh;
        if (flags & static_cast<uint32_t>(NodeFlags::HasReference))
            return NodeType::Reference;
        if (flags & static_cast<uint32_t>(NodeFlags::HasCamera))
            return NodeType::Camera;
        if (flags & static_cast<uint32_t>(NodeFlags::HasEmitter))
            return NodeType::Emitter;
        if (flags & static_cast<uint32_t>(NodeFlags::HasLight))
            return NodeType::Light;
        return NodeType::Dummy;
    }

} // namespace borealis::nwn::mdl
