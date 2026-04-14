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
#include "borealis/nwn/mdl/AnimationPlayer.hpp"
#include <algorithm>
#include <cmath>
#include "internal/KeyframeInterpolator.hpp"

namespace borealis::nwn::mdl
{

    void AnimationPlayer::setModel(Model* model)
    {
        m_Model = model;
        stop();
        m_AnimatedTransforms.clear();
        m_BoneMatrices.clear();
        m_AnimatedEmitterProperties.clear();
        m_PersistentEmitterProperties.clear();

        if (m_Model && m_Model->rootNode)
        {
            calculateBoneMatrices();
        }
    }

    void AnimationPlayer::play(const std::string& animName)
    {
        if (!m_Model)
        {
            return;
        }

        for (size_t i = 0; i < m_Model->animations.size(); ++i)
        {
            if (m_Model->animations[i].name == animName)
            {
                play(i);
                return;
            }
        }
    }

    void AnimationPlayer::play(size_t animIndex)
    {
        if (!m_Model || animIndex >= m_Model->animations.size())
        {
            return;
        }

        m_CurrentAnimIndex = animIndex;
        m_CurrentAnim = &m_Model->animations[animIndex];
        m_CurrentAnimName = m_CurrentAnim->name;
        m_CurrentTime = 0.0f;
        m_LastEventIndex = 0;
        m_State = PlaybackState::Playing;

        m_PersistentEmitterProperties.clear();
        applyAnimation();
    }

    void AnimationPlayer::stop()
    {
        m_State = PlaybackState::Stopped;
        m_CurrentTime = 0.0f;
        m_LastEventIndex = 0;
        m_CurrentAnim = nullptr;
        m_CurrentAnimName.clear();
        m_AnimatedTransforms.clear();
        m_AnimatedEmitterProperties.clear();
        m_PersistentEmitterProperties.clear();

        if (m_Model && m_Model->rootNode)
        {
            calculateBoneMatrices();
        }
    }

    void AnimationPlayer::pause()
    {
        if (m_State == PlaybackState::Playing)
        {
            m_State = PlaybackState::Paused;
        }
    }

    void AnimationPlayer::resume()
    {
        if (m_State == PlaybackState::Paused)
        {
            m_State = PlaybackState::Playing;
        }
    }

    void AnimationPlayer::update(float deltaTime)
    {
        if (m_State != PlaybackState::Playing || !m_CurrentAnim)
        {
            return;
        }

        float prevTime = m_CurrentTime;
        m_CurrentTime += deltaTime * m_PlaybackSpeed;

        if (m_CurrentTime >= m_CurrentAnim->length)
        {
            if (m_Looping)
            {
                processEvents(prevTime, m_CurrentAnim->length);
                m_CurrentTime = std::fmod(m_CurrentTime, m_CurrentAnim->length);
                m_LastEventIndex = 0;
                prevTime = 0.0f;
            }
            else
            {
                m_CurrentTime = m_CurrentAnim->length;
                m_State = PlaybackState::Stopped;
                applyAnimation();
                m_PersistentEmitterProperties = m_AnimatedEmitterProperties;
                return;
            }
        }

        processEvents(prevTime, m_CurrentTime);
        applyAnimation();
    }

    float AnimationPlayer::getAnimationLength() const
    {
        return m_CurrentAnim ? m_CurrentAnim->length : 0.0f;
    }

    void AnimationPlayer::setTime(float time)
    {
        if (!m_CurrentAnim)
        {
            return;
        }

        m_CurrentTime = std::clamp(time, 0.0f, m_CurrentAnim->length);
        m_LastEventIndex = 0;

        for (size_t i = 0; i < m_CurrentAnim->events.size(); ++i)
        {
            if (m_CurrentAnim->events[i].time <= m_CurrentTime)
            {
                m_LastEventIndex = i + 1;
            }
        }

        applyAnimation();
    }

    auto AnimationPlayer::getAnimationNames() const -> std::vector<std::string>
    {
        std::vector<std::string> names;
        if (m_Model)
        {
            names.reserve(m_Model->animations.size());
            for (const auto& anim : m_Model->animations)
            {
                names.emplace_back(anim.name);
            }
        }
        return names;
    }

    auto AnimationPlayer::getAnimationCount() const -> size_t
    {
        return m_Model ? m_Model->animations.size() : 0;
    }

    void AnimationPlayer::applyAnimation()
    {
        if (!m_CurrentAnim || !m_CurrentAnim->rootNode || !m_Model || !m_Model->rootNode)
        {
            return;
        }

        m_AnimatedTransforms.clear();
        m_AnimatedEmitterProperties.clear();

        // Per the NWN MDL v5 spec, an animation may be rooted at a named subtree
        // (animroot) rather than the whole model. Pair the animation's root with the
        // model node that matches its name so name-keyed recursion resolves properly.
        const Node* modelPair = m_Model->rootNode.get();
        const std::string& animRootName = m_CurrentAnim->animRoot;
        if (!animRootName.empty() && animRootName != m_Model->rootNode->base().name)
        {
            if (const Node* found = findNodeByName(m_Model->rootNode.get(), animRootName))
            {
                modelPair = found;
            }
        }

        applyAnimationToNode(m_CurrentAnim->rootNode.get(), modelPair);
        calculateBoneMatrices();
    }

    auto AnimationPlayer::findNodeByName(const Node* root, const std::string& name)
        -> const Node*
    {
        if (!root)
        {
            return nullptr;
        }
        if (root->base().name == name)
        {
            return root;
        }
        for (const auto& child : root->base().children)
        {
            if (const Node* hit = findNodeByName(child.get(), name))
            {
                return hit;
            }
        }
        return nullptr;
    }

    void AnimationPlayer::applyAnimationToNode(const Node* animNode, const Node* modelNode)
    {
        if (!animNode)
        {
            return;
        }

        if (!modelNode)
        {
            for (const auto& animChild : animNode->base().children)
            {
                applyAnimationToNode(animChild.get(), nullptr);
            }
            return;
        }

        const auto& animBase = animNode->base();
        const auto& modelBase = modelNode->base();

        AnimatedTransform transform;
        transform.position = modelBase.position;
        transform.orientation = modelBase.orientation;
        transform.scale = modelBase.scale;

        if (animBase.positionController && !animBase.positionController->keyframes.empty())
        {
            transform.position =
                internal::interpolatePosition(*animBase.positionController, m_CurrentTime);
            // Per NWN MDL v5 spec, `setanimationscale` uniformly scales animated
            // positions. Applied at playback so supermodel-inherited animations
            // honour their own owning-model scale.
            if (m_CurrentAnim->animationScale != 1.0f)
            {
                transform.position *= m_CurrentAnim->animationScale;
            }
            transform.hasAnimation = true;
        }

        if (animBase.orientationController && !animBase.orientationController->keyframes.empty())
        {
            transform.orientation =
                internal::interpolateOrientation(*animBase.orientationController, m_CurrentTime);
            transform.hasAnimation = true;
        }

        if (animBase.scaleController && !animBase.scaleController->keyframes.empty())
        {
            transform.scale = internal::interpolateScale(*animBase.scaleController, m_CurrentTime);
            transform.hasAnimation = true;
        }

        if (transform.hasAnimation)
        {
            m_AnimatedTransforms[animBase.name] = transform;
        }

        if (animNode->type == NodeType::Emitter)
        {
            if (const auto* animEmitter = std::get_if<EmitterNode>(&animNode->data))
            {
                AnimatedEmitterProperties emitterProps;
                if (modelNode->type == NodeType::Emitter)
                {
                    if (const auto* modelEmitter = std::get_if<EmitterNode>(&modelNode->data))
                    {
                        emitterProps.birthRate = modelEmitter->birthRate;
                        emitterProps.lifeExp = modelEmitter->lifeExp;
                        emitterProps.velocity = modelEmitter->velocity;
                        emitterProps.randVel = modelEmitter->randVel;
                        emitterProps.spread = modelEmitter->spread;
                        emitterProps.particleRot = modelEmitter->particleRot;
                        emitterProps.mass = modelEmitter->mass;
                        emitterProps.colorStart = modelEmitter->colorStart;
                        emitterProps.colorMid = modelEmitter->colorMid;
                        emitterProps.colorEnd = modelEmitter->colorEnd;
                        emitterProps.alphaStart = modelEmitter->alphaStart;
                        emitterProps.alphaMid = modelEmitter->alphaMid;
                        emitterProps.alphaEnd = modelEmitter->alphaEnd;
                        emitterProps.sizeStart = modelEmitter->sizeStart;
                        emitterProps.sizeMid = modelEmitter->sizeMid;
                        emitterProps.sizeEnd = modelEmitter->sizeEnd;
                        emitterProps.xSize = modelEmitter->xSize;
                        emitterProps.ySize = modelEmitter->ySize;
                        emitterProps.fps = modelEmitter->fps;
                        emitterProps.grav = modelEmitter->grav;
                    }
                }

                if (animEmitter->birthRateController &&
                    !animEmitter->birthRateController->keyframes.empty())
                {
                    emitterProps.birthRate = internal::interpolateFloat(
                        *animEmitter->birthRateController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->lifeExpController &&
                    !animEmitter->lifeExpController->keyframes.empty())
                {
                    emitterProps.lifeExp =
                        internal::interpolateFloat(*animEmitter->lifeExpController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->velocityController &&
                    !animEmitter->velocityController->keyframes.empty())
                {
                    emitterProps.velocity =
                        internal::interpolateFloat(*animEmitter->velocityController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->randVelController &&
                    !animEmitter->randVelController->keyframes.empty())
                {
                    emitterProps.randVel =
                        internal::interpolateFloat(*animEmitter->randVelController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->spreadController &&
                    !animEmitter->spreadController->keyframes.empty())
                {
                    emitterProps.spread =
                        internal::interpolateFloat(*animEmitter->spreadController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->particleRotController &&
                    !animEmitter->particleRotController->keyframes.empty())
                {
                    emitterProps.particleRot = internal::interpolateFloat(
                        *animEmitter->particleRotController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->massController && !animEmitter->massController->keyframes.empty())
                {
                    emitterProps.mass =
                        internal::interpolateFloat(*animEmitter->massController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->colorStartController &&
                    !animEmitter->colorStartController->keyframes.empty())
                {
                    emitterProps.colorStart = internal::interpolateColor(
                        *animEmitter->colorStartController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->colorMidController &&
                    !animEmitter->colorMidController->keyframes.empty())
                {
                    emitterProps.colorMid =
                        internal::interpolateColor(*animEmitter->colorMidController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->colorEndController &&
                    !animEmitter->colorEndController->keyframes.empty())
                {
                    emitterProps.colorEnd =
                        internal::interpolateColor(*animEmitter->colorEndController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->alphaStartController &&
                    !animEmitter->alphaStartController->keyframes.empty())
                {
                    emitterProps.alphaStart = internal::interpolateFloat(
                        *animEmitter->alphaStartController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->alphaMidController &&
                    !animEmitter->alphaMidController->keyframes.empty())
                {
                    emitterProps.alphaMid =
                        internal::interpolateFloat(*animEmitter->alphaMidController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->alphaEndController &&
                    !animEmitter->alphaEndController->keyframes.empty())
                {
                    emitterProps.alphaEnd =
                        internal::interpolateFloat(*animEmitter->alphaEndController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->sizeStartController &&
                    !animEmitter->sizeStartController->keyframes.empty())
                {
                    emitterProps.sizeStart = internal::interpolateFloat(
                        *animEmitter->sizeStartController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->sizeMidController &&
                    !animEmitter->sizeMidController->keyframes.empty())
                {
                    emitterProps.sizeMid =
                        internal::interpolateFloat(*animEmitter->sizeMidController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->sizeEndController &&
                    !animEmitter->sizeEndController->keyframes.empty())
                {
                    emitterProps.sizeEnd =
                        internal::interpolateFloat(*animEmitter->sizeEndController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->xSizeController &&
                    !animEmitter->xSizeController->keyframes.empty())
                {
                    emitterProps.xSize =
                        internal::interpolateFloat(*animEmitter->xSizeController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->ySizeController &&
                    !animEmitter->ySizeController->keyframes.empty())
                {
                    emitterProps.ySize =
                        internal::interpolateFloat(*animEmitter->ySizeController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->fpsController && !animEmitter->fpsController->keyframes.empty())
                {
                    emitterProps.fps =
                        internal::interpolateFloat(*animEmitter->fpsController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }
                if (animEmitter->gravController && !animEmitter->gravController->keyframes.empty())
                {
                    emitterProps.grav =
                        internal::interpolateFloat(*animEmitter->gravController, m_CurrentTime);
                    emitterProps.hasAnimation = true;
                }

                if (emitterProps.hasAnimation)
                {
                    m_AnimatedEmitterProperties[animBase.name] = emitterProps;
                }
            }
        }

        for (const auto& animChild : animBase.children)
        {
            const Node* matchingModelChild = nullptr;

            for (const auto& modelChild : modelBase.children)
            {
                if (modelChild->base().name == animChild->base().name)
                {
                    matchingModelChild = modelChild.get();
                    break;
                }
            }

            if (matchingModelChild)
            {
                applyAnimationToNode(animChild.get(), matchingModelChild);
            }
            else
            {
                applyAnimationToNode(animChild.get(), nullptr);
            }
        }
    }

    void AnimationPlayer::calculateBoneMatrices()
    {
        m_BoneMatrices.clear();

        if (m_Model && m_Model->rootNode)
        {
            calculateBoneMatricesRecursive(m_Model->rootNode.get(), glm::mat4(1.0f));
        }
    }

    void AnimationPlayer::calculateBoneMatricesRecursive(const Node* node,
                                                         const glm::mat4& parentTransform)
    {
        if (!node)
        {
            return;
        }

        const auto& base = node->base();

        glm::vec3 position = base.position;
        glm::quat orientation = base.orientation;
        float scale = base.scale;

        auto it = m_AnimatedTransforms.find(base.name);
        if (it != m_AnimatedTransforms.end())
        {
            position = it->second.position;
            orientation = it->second.orientation;
            scale = it->second.scale;
        }

        glm::mat4 localTransform = createTransformMatrix(position, orientation, scale);
        glm::mat4 worldTransform = parentTransform * localTransform;

        m_BoneMatrices[base.name] = worldTransform;

        for (const auto& child : base.children)
        {
            calculateBoneMatricesRecursive(child.get(), worldTransform);
        }
    }

    void AnimationPlayer::processEvents(float prevTime, float currTime)
    {
        if (!m_CurrentAnim || !m_EventCallback)
        {
            return;
        }

        for (size_t i = m_LastEventIndex; i < m_CurrentAnim->events.size(); ++i)
        {
            const auto& event = m_CurrentAnim->events[i];
            if (event.time > prevTime && event.time <= currTime)
            {
                m_EventCallback(event.name);
                m_LastEventIndex = i + 1;
            }
            else if (event.time > currTime)
            {
                break;
            }
        }
    }

} // namespace borealis::nwn::mdl
