#pragma once

#include <glm/gtc/quaternion.hpp>

#include <array>

// Whole body moves of the emote wheel. The game has no such animations: this says where hips, feet and arms go at a given
// moment, and works out how the bones have to turn for that.
namespace Dances
{
constexpr uint32_t cCount = 8;
// Every dance repeats after this many seconds
constexpr float cLoop = 8.f;

struct Bone
{
    const char* pName;
    int Parent;
    glm::vec3 Offset;
    glm::quat Rest;
};

constexpr size_t cBoneCount = 21;
extern const Bone cBones[cBoneCount];

struct Pose
{
    // Relative to the parent, like the game keeps them
    std::array<glm::quat, cBoneCount> Rotations;
    // Of the first bone, the others keep their place
    glm::vec3 Center;
};

Pose GetPose(uint32_t aDance, float aTime) noexcept;
} // namespace Dances
