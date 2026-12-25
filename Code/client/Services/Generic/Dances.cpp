#include <TiltedOnlinePCH.h>

#include "Dances.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// From the game's own skeleton.nif. All bones point along their Z axis; arms bend towards Y and knees away from it.
const Dances::Bone Dances::cBones[]{
    {"NPC COM [COM ]", -1, {0.0000f, 0.0000f, 68.9113f}, {1.0000f, 0.0000f, 0.0000f, 0.0000f}},
    {"NPC Pelvis [Pelv]", 0, {0.0000f, 0.0000f, 0.0000f}, {1.0000f, 0.0000f, 0.0000f, 0.0000f}},
    {"NPC Spine [Spn0]", 0, {0.0000f, -5.2399f, 3.7916f}, {0.9998f, -0.0218f, 0.0000f, 0.0000f}},
    {"NPC Spine1 [Spn1]", 2, {0.0000f, 0.0000f, 8.7487f}, {0.9972f, 0.0754f, 0.0000f, 0.0000f}},
    {"NPC Spine2 [Spn2]", 3, {0.0000f, -0.0171f, 9.8641f}, {0.9927f, -0.1204f, 0.0000f, 0.0000f}},
    {"NPC Neck [Neck]", 4, {0.0000f, 0.0270f, 22.0395f}, {0.9996f, -0.0291f, -0.0002f, -0.0053f}},
    {"NPC Head [Head]", 5, {0.0000f, 0.0000f, 7.3928f}, {0.9954f, 0.0955f, 0.0004f, -0.0001f}},
    {"NPC L Clavicle [LClv]", 4, {-1.6951f, 5.8875f, 19.4543f}, {-0.5211f, -0.0629f, 0.8040f, -0.2795f}},
    {"NPC L UpperArm [LUar]", 7, {0.0000f, 0.0000f, 14.0440f}, {0.8728f, -0.3182f, -0.3608f, -0.0824f}},
    {"NPC L Forearm [LLar]", 8, {0.0000f, 0.0000f, 22.8340f}, {0.9760f, -0.2177f, 0.0000f, 0.0000f}},
    {"NPC L Hand [LHnd]", 9, {0.0000f, 0.0000f, 16.0467f}, {0.7299f, 0.0318f, -0.0428f, -0.6814f}},
    {"NPC R Clavicle [RClv]", 4, {1.6951f, 5.8875f, 19.4543f}, {0.5211f, 0.0629f, 0.8040f, -0.2795f}},
    {"NPC R UpperArm [RUar]", 11, {0.0000f, 0.0000f, 14.0440f}, {0.8728f, -0.3182f, 0.3608f, 0.0824f}},
    {"NPC R Forearm [RLar]", 12, {0.0000f, 0.0000f, 22.8340f}, {0.9760f, -0.2179f, 0.0000f, 0.0001f}},
    {"NPC R Hand [RHnd]", 13, {0.0000f, 0.0000f, 16.0467f}, {0.7299f, 0.0318f, 0.0428f, 0.6814f}},
    {"NPC L Thigh [LThg]", 1, {-6.6151f, 0.0004f, 0.0000f}, {-0.0497f, -0.0199f, 0.9984f, -0.0175f}},
    {"NPC L Calf [LClf]", 15, {0.0000f, 0.0000f, 35.5953f}, {0.9979f, 0.0650f, 0.0002f, 0.0076f}},
    {"NPC L Foot [Lft ]", 16, {0.0000f, 0.0000f, 27.9497f}, {0.8386f, -0.5281f, 0.0047f, -0.1334f}},
    {"NPC R Thigh [RThg]", 1, {6.6151f, 0.0004f, 0.0000f}, {0.0497f, 0.0199f, 0.9984f, -0.0175f}},
    {"NPC R Calf [RClf]", 18, {0.0000f, 0.0000f, 35.5953f}, {0.9979f, 0.0650f, -0.0002f, -0.0076f}},
    {"NPC R Foot [Rft ]", 19, {0.0000f, 0.0000f, 27.9497f}, {0.8386f, -0.5281f, -0.0047f, 0.1334f}},
};

namespace
{
using glm::quat;
using glm::vec3;

enum BoneIndex
{
    kCenter,
    kPelvis,
    kSpine,
    kSpine1,
    kChest,
    kNeck,
    kHead,
    kArms,             // Collarbone, upper arm, forearm and hand, left and then right
    kLegs = kArms + 8, // Thigh, calf and foot, left and then right
};

constexpr float cBeat = 0.5f;
constexpr float cPi = std::numbers::pi_v<float>;

// X is to the right, Y ahead, Z up. For arms and feet X is away from the body instead.
struct Arm
{
    vec3 Elbow{0.35f, 0.05f, -0.93f};
    // Where the forearm bends to
    vec3 Towards{0.f, 1.f, 0.f};
    float Bend = 0.35f;
};

struct Foot
{
    vec3 Offset{0.f};
    // Raises the heel
    float Pitch = 0.f;
};

struct Stance
{
    // All of it, feet included
    float Turn = 0.f;
    // Knees are never quite straight
    vec3 Hips{0.f, 0.f, -3.f};
    // Forward, to the right, and turned to the left
    vec3 HipTilt{0.f};
    vec3 Chest{0.f};
    vec3 Head{0.f};
    Arm Arms[2];
    Foot Feet[2];
};

float Wave(const float aBeats, const float aPeriod, const float aOffset = 0.f) noexcept
{
    return std::sin(2.f * cPi * (aBeats - aOffset) / aPeriod);
}

// 1 between both beats and 0 outside, with soft edges
float Between(const float aBeats, const float aFrom, const float aTo, const float aEdge = 0.35f) noexcept
{
    return glm::smoothstep(aFrom - aEdge, aFrom + aEdge, aBeats) * (1.f - glm::smoothstep(aTo - aEdge, aTo + aEdge, aBeats));
}

quat Tilt(const vec3& acAngles) noexcept
{
    return glm::angleAxis(acAngles.z, vec3(0.f, 0.f, 1.f)) * glm::angleAxis(acAngles.y, vec3(0.f, 1.f, 0.f)) * glm::angleAxis(-acAngles.x, vec3(1.f, 0.f, 0.f));
}

Arm Mix(const Arm& acFirst, const Arm& acSecond, const float aWeight) noexcept
{
    return {glm::mix(acFirst.Elbow, acSecond.Elbow, aWeight), glm::mix(acFirst.Towards, acSecond.Towards, aWeight), glm::mix(acFirst.Bend, acSecond.Bend, aWeight)};
}

// Feet take turns, so that nobody spins on the spot like a statue
void Step(Stance& aStance, const float aBeats, const float aHeight) noexcept
{
    const float cStep = Wave(aBeats, 2.f);
    aStance.Feet[0].Offset.z += aHeight * std::max(0.f, cStep);
    aStance.Feet[1].Offset.z += aHeight * std::max(0.f, -cStep);
}

// Somebody long dead, trying
Stance Draugr(const float aBeats) noexcept
{
    const float cSway = Wave(aBeats, 4.f);
    Stance stance;
    stance.Hips = {6.f * cSway, -2.f, -7.f - 2.f * std::abs(cSway)};
    stance.HipTilt = {0.f, 0.1f * cSway, 0.15f * cSway};
    stance.Chest = {0.3f, 0.3f * cSway, 0.35f * Wave(aBeats, 4.f, 0.5f)};
    stance.Head = {-0.1f, 0.45f * Wave(aBeats, 4.f, 1.f), 0.2f * cSway};
    for (int side = 0; side < 2; ++side)
    {
        const float cLift = Wave(aBeats, 4.f, 2.f * side);
        stance.Arms[side] = {{0.1f, 0.95f, -0.15f + 0.45f * cLift}, {0.f, 0.f, 1.f}, 0.35f + 0.25f * cLift};
        stance.Feet[side].Offset = {4.f, 5.f * Wave(aBeats, 4.f, 2.f * side + 1.f), 7.f * std::max(0.f, side ? -cSway : cSway)};
    }
    return stance;
}

// Both arms to one side and the hips to the other, and some clapping overhead
Stance Pendulum(const float aBeats) noexcept
{
    const float cBar = std::fmod(aBeats, 8.f);
    const float cClap = Between(cBar, 4.f, 7.8f);
    const float cSwing = Wave(aBeats, 2.f);
    const float cBounce = std::abs(Wave(aBeats, 2.f, 0.5f));
    Stance stance;
    stance.Hips = {-9.f * cSwing, 0.f, -6.f - 3.f * cBounce};
    stance.HipTilt = {0.f, -0.16f * cSwing, 0.f};
    stance.Chest = {0.05f, 0.2f * cSwing, 0.f};
    stance.Head = {0.f, -0.15f * cSwing, 0.f};
    for (int side = 0; side < 2; ++side)
    {
        const float cOut = side ? cSwing : -cSwing;
        const Arm cLow{{0.15f + 0.85f * cOut, 0.35f, -0.75f}, {0.f, 1.f, 0.f}, 0.15f};
        const Arm cHigh{{0.55f, 0.15f, 0.85f}, {-1.f, 0.1f, 0.3f}, 0.65f + 0.55f * cBounce};
        stance.Arms[side] = Mix(cLow, cHigh, cClap);
        stance.Feet[side].Offset.x = 6.f;
        stance.Feet[side].Pitch = 0.5f * std::max(0.f, cOut);
    }
    return stance;
}

// Nobody in Riverwood may ever hit one
Stance Chicken(const float aBeats) noexcept
{
    const float cFlap = Wave(aBeats, 1.f);
    const float cPeck = std::pow(std::abs(Wave(aBeats, 2.f)), 3.f);
    const float cSpin = glm::smoothstep(12.f, 15.8f, aBeats);
    Stance stance;
    stance.Turn = 2.f * cPi * cSpin;
    stance.Hips = {3.f * Wave(aBeats, 4.f), -6.f, -15.f - 3.f * cFlap};
    stance.HipTilt = {0.25f, 0.08f * Wave(aBeats, 4.f), 0.f};
    stance.Chest = {0.3f, 0.f, 0.25f * Wave(aBeats, 4.f)};
    stance.Head = {-0.55f + 0.75f * cPeck, 0.f, 0.35f * Wave(aBeats, 8.f)};
    for (int side = 0; side < 2; ++side)
    {
        stance.Arms[side] = {{0.95f, -0.2f, -0.2f + 0.5f * cFlap}, {-0.6f, 0.35f, -0.9f}, 2.25f};
        stance.Feet[side].Offset.x = 5.f;
    }
    Step(stance, aBeats * 2.f, 5.f);
    return stance;
}

// Dwarven automatons only know right angles, and stop between one and the next
Stance Automaton(const float aBeats) noexcept
{
    struct Key
    {
        float Yaw, Head, Lean;
        float Raise[2], Up[2];
    };
    static constexpr Key cKeys[]{
        {0.f, 0.f, 0.f, {0.f, 0.f}, {-1.f, 1.f}},         {0.f, 0.7f, 0.f, {0.f, 0.f}, {1.f, -1.f}},    {0.6f, 0.f, 0.f, {0.f, 0.f}, {1.f, 1.f}},
        {0.6f, -0.7f, 0.2f, {-0.7f, 0.5f}, {-1.f, 1.f}},  {0.f, 0.f, 0.2f, {0.5f, -0.7f}, {1.f, -1.f}}, {-0.6f, 0.f, 0.f, {0.f, 0.f}, {1.f, 1.f}},
        {-0.6f, 0.7f, -0.2f, {0.5f, 0.5f}, {-1.f, -1.f}}, {0.f, 0.f, -0.2f, {0.f, 0.f}, {-1.f, -1.f}},
    };
    const int cIndex = static_cast<int>(aBeats) % 8;
    const Key& cTo = cKeys[cIndex];
    const Key& cFrom = cKeys[(cIndex + 7) % 8];
    const float cPart = glm::smoothstep(0.f, 0.3f, aBeats - std::floor(aBeats));
    // The jolt of coming to a stop
    const float cJolt = std::sin(cPart * cPi);

    Stance stance;
    stance.Hips.z = -4.f - 3.f * cJolt;
    stance.HipTilt.z = 0.35f * glm::mix(cFrom.Yaw, cTo.Yaw, cPart);
    stance.Chest = {0.05f * cJolt, glm::mix(cFrom.Lean, cTo.Lean, cPart), glm::mix(cFrom.Yaw, cTo.Yaw, cPart)};
    stance.Head.z = glm::mix(cFrom.Head, cTo.Head, cPart);
    for (int side = 0; side < 2; ++side)
    {
        const float cUp = cPi * 0.5f * glm::mix(cFrom.Up[side], cTo.Up[side], cPart);
        stance.Arms[side] = {{1.f, 0.f, glm::mix(cFrom.Raise[side], cTo.Raise[side], cPart)}, {0.f, std::cos(cUp), std::sin(cUp)}, cPi * 0.5f};
        stance.Feet[side].Offset.x = 4.f;
    }
    return stance;
}

// One arm for a trunk, and very heavy feet
Stance Mammoth(const float aBeats) noexcept
{
    const float cSway = Wave(aBeats, 4.f);
    const float cCall = Between(std::fmod(aBeats, 8.f), 5.f, 7.6f, 0.5f);
    Stance stance;
    stance.Hips = {-7.f * cSway, -7.f * (1.f - cCall), -10.f + 4.f * cCall};
    stance.HipTilt = {0.3f * (1.f - cCall), -0.1f * cSway, 0.f};
    stance.Chest = {0.35f - 0.6f * cCall, -0.15f * cSway, 0.f};
    stance.Head = {-0.3f - 0.2f * cCall, 0.f, 0.2f * cSway * (1.f - cCall)};
    const Arm cTrunk{{-0.35f + 0.3f * cSway, 0.9f, -0.35f}, {0.4f * cSway, 0.3f, -1.f}, 0.7f};
    const Arm cTrumpet{{-0.2f, 0.75f, 0.75f}, {0.f, 0.2f, 1.f}, 0.6f + 0.25f * Wave(aBeats, 0.5f)};
    stance.Arms[1] = Mix(cTrunk, cTrumpet, cCall);
    // The other hand holds the elbow of the trunk
    stance.Arms[0] = {{0.05f, 0.75f, -0.65f + 0.7f * cCall}, {-1.f, 0.2f, 0.2f}, 1.45f};
    for (int side = 0; side < 2; ++side)
    {
        const float cLift = std::max(0.f, side ? -cSway : cSway);
        stance.Feet[side].Offset = {7.f, 0.f, 15.f * cLift * cLift * (1.f - cCall)};
    }
    return stance;
}

// Fus, ro... and the third one takes the feet off the ground
Stance Shout(const float aBeats) noexcept
{
    const float cBar = std::fmod(aBeats, 4.f);
    const float cFus = Between(cBar, 0.1f, 0.6f, 0.2f);
    const float cRo = Between(cBar, 1.1f, 1.6f, 0.2f);
    const float cWind = Between(cBar, 1.75f, 2.05f, 0.25f);
    const float cDah = Between(cBar, 2.15f, 3.3f, 0.15f);
    const float cHop = cBar > 2.1f && cBar < 2.9f ? std::sin((cBar - 2.1f) / 0.8f * cPi) : 0.f;
    Stance stance;
    stance.Hips = {0.f, -4.f * cWind + 8.f * cDah, -6.f - 9.f * cWind - 3.f * (cFus + cRo) + 14.f * cHop};
    stance.HipTilt = {0.1f * cWind, 0.f, 0.f};
    stance.Chest = {0.4f * cWind - 0.3f * cDah, 0.f, 0.45f * (cRo - cFus)};
    stance.Head = {0.25f * cWind - 0.35f * cDah, 0.f, 0.f};
    for (int side = 0; side < 2; ++side)
    {
        const float cPunch = side ? cFus : cRo;
        const Arm cGuard{{0.45f, -0.35f, -0.85f}, {0.f, 1.f, 0.4f}, 1.9f};
        const Arm cStrike{{0.1f, 1.f, 0.05f}, {0.f, 0.f, 1.f}, 0.1f};
        const Arm cBack{{0.75f, -0.65f, -0.35f}, {0.f, 1.f, 0.f}, 0.1f};
        stance.Arms[side] = Mix(Mix(cGuard, cStrike, cPunch), cBack, cDah);
        stance.Feet[side].Offset = {5.f, side ? -7.f : 7.f, 14.f * cHop};
        stance.Feet[side].Pitch = 0.6f * cHop;
    }
    return stance;
}

// Hands on hips and kicks, as in any tavern
Stance Jig(const float aBeats) noexcept
{
    const float cHop = std::abs(Wave(aBeats, 2.f));
    const float cSide = Wave(aBeats, 2.f);
    Stance stance;
    stance.Turn = 2.f * cPi * glm::smoothstep(8.f, 15.8f, aBeats);
    stance.Hips = {3.f * cSide, -2.f, -6.f + 6.f * cHop};
    stance.HipTilt = {0.f, 0.f, 0.25f * cSide};
    stance.Chest = {-0.08f, 0.1f * cSide, -0.3f * cSide};
    stance.Head = {0.f, 0.2f * Wave(aBeats, 4.f), 0.f};
    for (int side = 0; side < 2; ++side)
    {
        const float cKick = std::max(0.f, side ? -cSide : cSide);
        stance.Arms[side] = {{0.85f, -0.35f, -0.6f}, {-1.f, 0.35f, -0.35f}, 1.7f};
        stance.Feet[side].Offset = {3.f, 34.f * cKick, 4.f * cHop + 20.f * cKick};
        stance.Feet[side].Pitch = -0.35f * cKick;
    }
    return stance;
}

// As if there were a dragon at their feet
Stance Victory(const float aBeats) noexcept
{
    const float cBar = std::fmod(aBeats, 8.f);
    const float cFlex = Between(cBar, 5.f, 7.7f);
    const float cHop = std::abs(Wave(aBeats, 2.f)) * (1.f - cFlex);
    const float cSide = Wave(aBeats, 2.f);
    Stance stance;
    stance.Hips = {0.f, 0.f, -9.f + 16.f * cHop - 2.f * cFlex};
    stance.Chest = {-0.12f, 0.12f * cSide * (1.f - cFlex), 0.4f * Wave(aBeats, 4.f) * cFlex};
    stance.Head = {-0.3f * (1.f - cFlex), 0.f, 0.4f * Wave(aBeats, 4.f) * cFlex};
    for (int side = 0; side < 2; ++side)
    {
        const float cPump = 0.5f + 0.5f * (side ? cSide : -cSide);
        const Arm cFist{{0.45f, 0.1f, 0.35f + 0.65f * cPump}, {-0.15f, 0.2f, 1.f}, 1.5f - 1.3f * cPump};
        const Arm cMuscle{{1.f, 0.f, 0.12f}, {-0.25f, 0.f, 1.f}, 1.75f + 0.25f * Wave(aBeats, 1.f)};
        stance.Arms[side] = Mix(cFist, cMuscle, cFlex);
        stance.Feet[side].Offset = {6.f, 0.f, 13.f * cHop};
        stance.Feet[side].Pitch = 0.7f * cHop;
    }
    return stance;
}

using TDance = Stance(float) noexcept;
constexpr TDance* cDances[]{Draugr, Pendulum, Chicken, Automaton, Mammoth, Shout, Jig, Victory};
static_assert(std::size(cDances) == Dances::cCount);

// Pointing along acAlong, and bending towards acTowards
quat Point(const vec3& acAlong, const vec3& acTowards) noexcept
{
    const vec3 cZ = glm::normalize(acAlong);
    const vec3 cY = glm::normalize(acTowards - cZ * glm::dot(acTowards, cZ));
    return glm::quat_cast(glm::mat3(glm::cross(cY, cZ), cY, cZ));
}

quat RotateX(const float aAngle) noexcept
{
    return glm::angleAxis(aAngle, vec3(1.f, 0.f, 0.f));
}
} // namespace

Dances::Pose Dances::GetPose(const uint32_t aDance, const float aTime) noexcept
{
    const Stance cStance = cDances[aDance % cCount](std::fmod(aTime, cLoop) / cBeat);

    // Where all bones are at rest, seen from the actor
    static const auto s_rest = []
    {
        std::array<std::pair<vec3, quat>, cBoneCount> rest;
        for (size_t i = 0; i < cBoneCount; ++i)
        {
            const auto [cPosition, cRotation] = cBones[i].Parent < 0 ? std::pair(vec3(0.f), glm::identity<quat>()) : rest[cBones[i].Parent];
            rest[i] = {cPosition + cRotation * cBones[i].Offset, cRotation * cBones[i].Rest};
        }
        return rest;
    }();

    const quat cTurn = glm::angleAxis(cStance.Turn, vec3(0.f, 0.f, 1.f));

    std::array<quat, cBoneCount> world;
    Pose pose;
    pose.Center = cBones[kCenter].Offset + cTurn * cStance.Hips;

    const auto cSet = [&](const size_t aBone, const quat& acWorld)
    {
        world[aBone] = acWorld;
        pose.Rotations[aBone] = aBone == kCenter ? acWorld : glm::inverse(world[cBones[aBone].Parent]) * acWorld;
    };
    // Turned from its rest, along with what it hangs from
    const auto cFollow = [&](const size_t aBone, const quat& acTurn)
    {
        const size_t cParent = cBones[aBone].Parent;
        cSet(aBone, world[cParent] * glm::inverse(s_rest[cParent].second) * acTurn * s_rest[aBone].second);
    };

    cSet(kCenter, cTurn * Tilt(cStance.HipTilt));
    cFollow(kPelvis, glm::identity<quat>());
    // Hips lead, the back makes up for part of it
    for (const size_t cBone : {kSpine, kSpine1, kChest})
        cFollow(cBone, Tilt(cStance.Chest / 3.f));
    for (const size_t cBone : {kNeck, kHead})
        cFollow(cBone, Tilt(cStance.Head / 2.f));

    for (int side = 0; side < 2; ++side)
    {
        const vec3 cMirror(side ? 1.f : -1.f, 1.f, 1.f);

        const Arm& cArm = cStance.Arms[side];
        const size_t cCollarbone = kArms + side * 4;
        const vec3 cElbow = glm::normalize(cArm.Elbow);
        // Shoulders go up with the arms
        cFollow(cCollarbone, glm::angleAxis(-cMirror.x * 0.45f * std::max(0.f, cElbow.z + 0.1f), vec3(0.f, 1.f, 0.f)));
        const quat cChest = world[kChest] * glm::inverse(s_rest[kChest].second);
        cSet(cCollarbone + 1, cChest * Point(cElbow * cMirror, cArm.Towards * cMirror));
        cSet(cCollarbone + 2, world[cCollarbone + 1] * RotateX(-cArm.Bend));
        cSet(cCollarbone + 3, world[cCollarbone + 2] * cBones[cCollarbone + 3].Rest);

        const Foot& cFoot = cStance.Feet[side];
        const size_t cThigh = kLegs + side * 3;
        const float cThighLength = cBones[cThigh + 1].Offset.z;
        const float cCalfLength = cBones[cThigh + 2].Offset.z;
        const vec3 cHip = pose.Center + world[kPelvis] * cBones[cThigh].Offset;
        // On tiptoe the ankle goes up, toes stay on the ground
        const vec3 cTiptoe(0.f, 0.f, 10.f * std::sin(std::max(0.f, cFoot.Pitch)));
        const vec3 cAnkle = cTurn * (s_rest[cThigh + 2].first + cTiptoe + cFoot.Offset * cMirror);
        const vec3 cLeg = cAnkle - cHip;
        const float cLength = std::clamp(glm::length(cLeg), 15.f, cThighLength + cCalfLength - 0.2f);
        const float cHipAngle = std::acos((cThighLength * cThighLength + cLength * cLength - cCalfLength * cCalfLength) / (2.f * cThighLength * cLength));
        const float cKneeAngle = cPi - std::acos((cThighLength * cThighLength + cCalfLength * cCalfLength - cLength * cLength) / (2.f * cThighLength * cCalfLength));
        // Knees go where the toes point, a bit outwards
        const quat cStraight = Point(cLeg, cTurn * (vec3(0.25f, 1.f, 0.f) * cMirror));
        cSet(cThigh, cStraight * RotateX(-cHipAngle));
        cSet(cThigh + 1, world[cThigh] * RotateX(cKneeAngle));
        cSet(cThigh + 2, cTurn * RotateX(-cFoot.Pitch) * s_rest[cThigh + 2].second);
    }
    return pose;
}
