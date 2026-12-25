#include <TiltedOnlinePCH.h>

#include "HandMoves.h"

#include <glm/gtc/quaternion.hpp>

#include "Dances.h"
#include "HandPoses.h"

#include <Actor.h>
#include <Misc/BSFixedString.h>
#include <NetImmerse/NiNode.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <numbers>

namespace
{
using Clock = std::chrono::steady_clock;

// The same as BEAT in the UI's duel
constexpr float cBeat = 0.45f;
constexpr float cReveal = 3.f * cBeat;
constexpr float cEnd = 3.2f;
constexpr float cBlend = 0.2f;
constexpr float cOpenTime = 0.12f;
constexpr float cShake = 0.45f;

// In case nobody says when to stop. Helping somebody up takes less.
constexpr float cReachEnd = 5.f;
constexpr float cDanceEnd = 300.f;
// How far an arm reaches to its own side and across the body
constexpr float cReachOut = 1.3f;
constexpr float cReachAcross = 0.7f;

constexpr size_t cBoneCount = std::size(cHandBones);

struct Bone
{
    NiTransform local;
    NiTransform world;
    int16_t parent;
    int16_t unk6A[3];
    NiAVObject* pNode; // 70, only for bones that carry something. Its transform is the one that counts then
    const char* pName; // 78
};
static_assert(offsetof(Bone, pNode) == 0x70);
static_assert(sizeof(Bone) == 0x80);

// The skeleton of an actor, a BSFlattenedBoneTree. Its bones aren't nodes, they are in a table.
struct BoneTree : NiNode
{
    uint32_t boneCount; // 128
    uint32_t nodeCount;
    Bone* pBones; // 130
};
static_assert(offsetof(BoneTree, boneCount) == 0x128);
static_assert(offsetof(BoneTree, pBones) == 0x130);

struct Playing
{
    uint32_t Move;
    Clock::time_point Start;
    float End;
    bool IsReaching;
    glm::quat Arm; // Only when reaching, relative to the actor
    uint32_t Forearm;
    std::array<uint32_t, cBoneCount> Bones;
    bool IsDancing;
    uint32_t Dance;
    float DanceTime; // When it started
    std::array<uint32_t, Dances::cBoneCount> Body;
};

std::mutex s_lock;
Map<const BoneTree*, Playing> s_playing;
std::atomic<bool> s_isAnyPlaying{false};

// The three ways to update a node and all below it. The tree's own are the only place where its bones get their final
// position, after whatever animation there is.
constexpr size_t cFirstUpdate = 0x2C;
constexpr size_t cUpdateCount = 3;
using TUpdate = void(BoneTree*, void*, uint32_t);
TUpdate* s_realUpdates[cUpdateCount]{};

glm::mat3 GetRotation(const NiTransform& acTransform) noexcept
{
    // The game keeps rows, glm columns
    glm::mat3 result;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            result[column][row] = acTransform.Rotation[row][column];
    return result;
}

void SetRotation(NiTransform& aTransform, const glm::mat3& acRotation) noexcept
{
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            aTransform.Rotation[row][column] = acRotation[column][row];
}

void Turn(BoneTree* apTree, const uint32_t aBone, const glm::quat& acRotation, const float aWeight) noexcept
{
    if (aBone >= apTree->boneCount)
        return;

    Bone& bone = apTree->pBones[aBone];
    NiTransform& local = bone.pNode ? bone.pNode->local : bone.local;
    SetRotation(local, glm::mat3_cast(glm::slerp(glm::quat_cast(GetRotation(local)), acRotation, aWeight)));
}

// Negative, that is how the game's rows turn into a rotation around X
glm::quat Bend(const float aAngle) noexcept
{
    return glm::quat(glm::cos(-aAngle / 2.f), glm::sin(-aAngle / 2.f), 0.f, 0.f);
}

const NiTransform& GetWorld(const Bone& acBone) noexcept
{
    return acBone.pNode ? acBone.pNode->world : acBone.world;
}

void Reach(BoneTree* apTree, const Playing& acPlaying, const float aWeight) noexcept
{
    const uint32_t cArm = acPlaying.Bones[0];
    if (cArm >= apTree->boneCount || apTree->pBones[cArm].parent < 0)
        return;

    // Whatever the chest is doing, those who are down hang their head
    const glm::mat3 cChest = GetRotation(GetWorld(apTree->pBones[apTree->pBones[cArm].parent]));
    const glm::mat3 cArmRotation = glm::transpose(cChest) * GetRotation(apTree->world) * glm::mat3_cast(acPlaying.Arm);

    Turn(apTree, cArm, glm::quat_cast(cArmRotation), aWeight);
    Turn(apTree, acPlaying.Forearm, Bend(cReachBend), aWeight);
    Turn(apTree, acPlaying.Bones[1], cReachHand, aWeight);
    // The open hand
    for (size_t i = 2; i < cBoneCount; ++i)
        Turn(apTree, acPlaying.Bones[i], cHandBones[i].Moves[1], aWeight);
}

void Dance(BoneTree* apTree, const Playing& acPlaying, const float aTime, const float aWeight) noexcept
{
    const Dances::Pose cPose = Dances::GetPose(acPlaying.Dance, acPlaying.DanceTime + aTime);
    for (size_t i = 0; i < Dances::cBoneCount; ++i)
        Turn(apTree, acPlaying.Body[i], cPose.Rotations[i], aWeight);

    if (acPlaying.Body[0] >= apTree->boneCount)
        return;
    Bone& center = apTree->pBones[acPlaying.Body[0]];
    glm::vec3& position = (center.pNode ? center.pNode->local : center.local).Translation;
    position = glm::mix(position, cPose.Center, aWeight);
}

void Pose(BoneTree* apTree, const Playing& acPlaying, const float aTime) noexcept
{
    const float cWeight = glm::smoothstep(0.f, 1.f, glm::min(aTime, acPlaying.End - aTime) / cBlend);
    if (acPlaying.IsReaching)
    {
        Reach(apTree, acPlaying, cWeight);
        return;
    }
    if (acPlaying.IsDancing)
    {
        Dance(apTree, acPlaying, aTime, cWeight);
        return;
    }

    const float cOpen = glm::clamp((aTime - cReveal) / cOpenTime, 0.f, 1.f);
    const float cRaise = aTime < cReveal ? cShake * glm::abs(glm::sin(std::numbers::pi_v<float> * aTime / cBeat)) : 0.f;

    Turn(apTree, acPlaying.Forearm, Bend(cElbowBend + cRaise), cWeight);

    for (size_t i = 0; i < cBoneCount; ++i)
        Turn(apTree, acPlaying.Bones[i], glm::slerp(cHandBones[i].Moves[0], cHandBones[i].Moves[acPlaying.Move], cOpen), cWeight);
}

void PoseIfPlaying(BoneTree* apTree) noexcept
{
    if (!s_isAnyPlaying)
        return;

    Playing playing{};
    float time = 0.f;
    {
        std::scoped_lock lock(s_lock);
        const auto it = s_playing.find(apTree);
        if (it == s_playing.end())
            return;

        time = std::chrono::duration<float>(Clock::now() - it->second.Start).count();
        if (time >= it->second.End)
        {
            s_playing.erase(it);
            s_isAnyPlaying = !s_playing.empty();
            return;
        }
        playing = it->second;
    }
    Pose(apTree, playing, time);
}

template <size_t Index> void HookUpdate(BoneTree* apThis, void* apData, uint32_t aFlags)
{
    PoseIfPlaying(apThis);
    s_realUpdates[Index](apThis, apData, aFlags);
}

// All skeletons share one vtable
bool Hook(BoneTree* apTree) noexcept
{
    if (s_realUpdates[0])
        return true;

    TUpdate** ppSlots = *reinterpret_cast<TUpdate***>(apTree) + cFirstUpdate;
    DWORD protection = 0;
    if (!VirtualProtect(ppSlots, sizeof(TUpdate*) * cUpdateCount, PAGE_READWRITE, &protection))
        return false;

    std::copy_n(ppSlots, cUpdateCount, s_realUpdates);
    ppSlots[0] = &HookUpdate<0>;
    ppSlots[1] = &HookUpdate<1>;
    ppSlots[2] = &HookUpdate<2>;
    VirtualProtect(ppSlots, sizeof(TUpdate*) * cUpdateCount, protection, &protection);
    return true;
}

BoneTree* GetTree(Actor* apActor) noexcept
{
    NiNode* pRoot = apActor->GetBody(false);
    if (!pRoot)
        return nullptr;

    BSFixedString name("NPC Root [Root]");
    NiAVObject* pTree = pRoot->GetByName(name);
    // Its first member is the name of the class
    if (!pTree || std::strcmp(*reinterpret_cast<const char* const*>(pTree->GetRTTI()), "BSFlattenedBoneTree") != 0)
        return nullptr;
    return static_cast<BoneTree*>(pTree);
}

uint32_t FindBone(const BoneTree* apTree, const char* apName) noexcept
{
    uint32_t i = 0;
    while (i < apTree->boneCount && (!apTree->pBones[i].pName || std::strcmp(apTree->pBones[i].pName, apName) != 0))
        ++i;
    return i;
}

void Start(Actor* apActor, Playing aPlaying) noexcept
{
    BoneTree* pTree = GetTree(apActor);
    if (!pTree || !Hook(pTree))
    {
        spdlog::warn("Can't move the hand of {:X}, its skeleton is unknown", apActor->formID);
        return;
    }

    aPlaying.Start = Clock::now();
    aPlaying.Forearm = FindBone(pTree, "NPC R Forearm [RLar]");
    for (size_t i = 0; i < cBoneCount; ++i)
        aPlaying.Bones[i] = FindBone(pTree, cHandBones[i].pName);
    for (size_t i = 0; aPlaying.IsDancing && i < Dances::cBoneCount; ++i)
        aPlaying.Body[i] = FindBone(pTree, Dances::cBones[i].pName);

    std::scoped_lock lock(s_lock);
    s_playing[pTree] = aPlaying;
    s_isAnyPlaying = true;
}
} // namespace

void HandMoves::Play(Actor* apActor, const uint32_t aMove) noexcept
{
    if (aMove < cCount)
        Start(apActor, {.Move = aMove, .End = cEnd});
}

void HandMoves::ReachFor(Actor* apActor, const Actor* apOther) noexcept
{
    // Actors turn clockwise, and look along Y
    const float cAngle = std::atan2(apOther->position.x - apActor->position.x, apOther->position.y - apActor->position.y) - apActor->rotation.z;
    const float cTurn = glm::clamp(std::remainder(cAngle, 2.f * std::numbers::pi_v<float>), -cReachAcross, cReachOut);
    Start(apActor, {.End = cReachEnd, .IsReaching = true, .Arm = glm::angleAxis(-cTurn, glm::vec3(0.f, 0.f, 1.f)) * cReachArm});
}

void HandMoves::Dance(Actor* apActor, const uint32_t aDance, const float aTime) noexcept
{
    Start(apActor, {.End = cDanceEnd, .IsDancing = true, .Dance = aDance, .DanceTime = aTime});
}

void HandMoves::LetGo(Actor* apActor) noexcept
{
    const BoneTree* pTree = GetTree(apActor);
    std::scoped_lock lock(s_lock);
    if (!s_playing.contains(pTree))
        return;

    Playing& playing = s_playing[pTree];
    if (playing.IsReaching || playing.IsDancing)
        playing.End = glm::min(playing.End, std::chrono::duration<float>(Clock::now() - playing.Start).count() + cBlend);
}
