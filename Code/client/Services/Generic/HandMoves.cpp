#include <TiltedOnlinePCH.h>

#include "HandMoves.h"

#include <glm/gtc/quaternion.hpp>

#include "HandPoses.h"

#include <Actor.h>
#include <Misc/BSFixedString.h>
#include <NetImmerse/NiNode.h>

#include <algorithm>
#include <array>
#include <atomic>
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
constexpr float cShake = 0.6f;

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

// The skeleton of an actor. Its bones aren't nodes, they are in a table.
struct BSFlattenedBoneTree : NiNode
{
    uint32_t boneCount; // 128
    uint32_t nodeCount;
    Bone* pBones; // 130
};
static_assert(offsetof(BSFlattenedBoneTree, boneCount) == 0x128);
static_assert(offsetof(BSFlattenedBoneTree, pBones) == 0x130);

struct Playing
{
    uint32_t Move;
    Clock::time_point Start;
    uint32_t Forearm;
    std::array<uint32_t, cBoneCount> Bones;
};

std::mutex s_lock;
Map<const BSFlattenedBoneTree*, Playing> s_playing;
std::atomic<bool> s_isAnyPlaying{false};

// The three ways to update a node and all below it. The tree's own are the only place where its bones get their final
// position, after whatever animation there is.
constexpr size_t cFirstUpdate = 0x2C;
constexpr size_t cUpdateCount = 3;
using TUpdate = void(BSFlattenedBoneTree*, void*, uint32_t);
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

void Turn(BSFlattenedBoneTree* apTree, const uint32_t aBone, const glm::quat& acRotation, const float aWeight) noexcept
{
    if (aBone >= apTree->boneCount)
        return;

    Bone& bone = apTree->pBones[aBone];
    NiTransform& local = bone.pNode ? bone.pNode->local : bone.local;
    SetRotation(local, glm::mat3_cast(glm::slerp(glm::quat_cast(GetRotation(local)), acRotation, aWeight)));
}

void Pose(BSFlattenedBoneTree* apTree, const Playing& acPlaying, const float aTime) noexcept
{
    const float cWeight = glm::smoothstep(0.f, 1.f, glm::min(aTime, cEnd - aTime) / cBlend);
    const float cOpen = glm::clamp((aTime - cReveal) / cOpenTime, 0.f, 1.f);
    const float cRaise = aTime < cReveal ? cShake * glm::abs(glm::sin(std::numbers::pi_v<float> * aTime / cBeat)) : 0.f;

    // Negative, that is how the game's rows turn into a rotation around X
    const float cElbow = -(cElbowBend + cRaise) / 2.f;
    Turn(apTree, acPlaying.Forearm, glm::quat(glm::cos(cElbow), glm::sin(cElbow), 0.f, 0.f), cWeight);

    for (size_t i = 0; i < cBoneCount; ++i)
        Turn(apTree, acPlaying.Bones[i], glm::slerp(cHandBones[i].Moves[0], cHandBones[i].Moves[acPlaying.Move], cOpen), cWeight);
}

void PoseIfPlaying(BSFlattenedBoneTree* apTree) noexcept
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
        if (time >= cEnd)
        {
            s_playing.erase(it);
            s_isAnyPlaying = !s_playing.empty();
            return;
        }
        playing = it->second;
    }
    Pose(apTree, playing, time);
}

template <size_t Index> void HookUpdate(BSFlattenedBoneTree* apThis, void* apData, uint32_t aFlags)
{
    PoseIfPlaying(apThis);
    s_realUpdates[Index](apThis, apData, aFlags);
}

// All skeletons share one vtable
bool Hook(BSFlattenedBoneTree* apTree) noexcept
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

BSFlattenedBoneTree* GetTree(Actor* apActor) noexcept
{
    NiNode* pRoot = apActor->GetNiNode();
    if (!pRoot)
        return nullptr;

    BSFixedString name("NPC Root [Root]");
    NiAVObject* pTree = pRoot->GetByName(name);
    // Its first member is the name of the class
    if (!pTree || std::strcmp(*reinterpret_cast<const char* const*>(pTree->GetRTTI()), "BSFlattenedBoneTree") != 0)
        return nullptr;
    return static_cast<BSFlattenedBoneTree*>(pTree);
}

uint32_t FindBone(const BSFlattenedBoneTree* apTree, const char* apName) noexcept
{
    uint32_t i = 0;
    while (i < apTree->boneCount && (!apTree->pBones[i].pName || std::strcmp(apTree->pBones[i].pName, apName) != 0))
        ++i;
    return i;
}
} // namespace

void HandMoves::Play(Actor* apActor, const uint32_t aMove) noexcept
{
    if (aMove >= cCount)
        return;

    BSFlattenedBoneTree* pTree = GetTree(apActor);
    if (!pTree || !Hook(pTree))
    {
        spdlog::warn("Can't move the hand of {:X}, its skeleton is unknown", apActor->formID);
        return;
    }

    Playing playing{aMove, Clock::now(), FindBone(pTree, "NPC R Forearm [RLar]")};
    for (size_t i = 0; i < cBoneCount; ++i)
        playing.Bones[i] = FindBone(pTree, cHandBones[i].pName);

    std::scoped_lock lock(s_lock);
    s_playing[pTree] = playing;
    s_isAnyPlaying = true;
}
