#include <TiltedOnlinePCH.h>

#include "HandMoves.h"

#include <glm/gtc/quaternion.hpp>

#include "HandPoses.h"

#include <Actor.h>
#include <Misc/BSFixedString.h>
#include <NetImmerse/NiNode.h>
#include <PlayerCharacter.h>

#include <atomic>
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

// From CommonLibSSE: UpdateAnimation is the same slot of every reference
constexpr size_t cUpdateAnimation = 0x7D;
using TUpdateAnimation = void(Actor*, float);

struct Playing
{
    uint32_t Move;
    Clock::time_point Start;
};

std::mutex s_lock;
Map<uint32_t, Playing> s_playing;
std::atomic<bool> s_isAnyPlaying{false};
// The player has a vtable of its own, everybody else shares one
TUpdateAnimation* s_realPlayerUpdate = nullptr;
TUpdateAnimation* s_realUpdate = nullptr;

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

void UpdateWorld(NiAVObject* apObject) noexcept
{
    if (const NiAVObject* pParent = apObject->parent)
    {
        const glm::mat3 cParent = GetRotation(pParent->world);
        SetRotation(apObject->world, cParent * GetRotation(apObject->local));
        const glm::vec3 cOffset = cParent * apObject->local.Translation;
        apObject->world.Translation = pParent->world.Translation + pParent->world.Scale * cOffset;
        apObject->world.Scale = pParent->world.Scale * apObject->local.Scale;
    }

    if (NiNode* pNode = apObject->AsNode())
    {
        for (uint32_t i = 0; i < pNode->children.length; ++i)
        {
            if (NiAVObject* pChild = pNode->children[i])
                UpdateWorld(pChild);
        }
    }
}

NiAVObject* Turn(NiNode* apRoot, const char* apName, const glm::quat& acRotation, const float aWeight) noexcept
{
    BSFixedString name(apName);
    NiAVObject* pBone = apRoot->GetByName(name);
    if (pBone)
        SetRotation(pBone->local, glm::mat3_cast(glm::slerp(glm::quat_cast(GetRotation(pBone->local)), acRotation, aWeight)));
    return pBone;
}

void Pose(Actor* apActor, const uint32_t aMove, const float aTime) noexcept
{
    NiNode* pRoot = apActor->GetNiNode();
    if (!pRoot)
        return;

    const float cWeight = glm::smoothstep(0.f, 1.f, glm::min(aTime, cEnd - aTime) / cBlend);
    const float cOpen = glm::clamp((aTime - cReveal) / cOpenTime, 0.f, 1.f);
    const float cRaise = aTime < cReveal ? cShake * glm::abs(glm::sin(std::numbers::pi_v<float> * aTime / cBeat)) : 0.f;

    // Negative, that is how the game's rows turn into a rotation around X
    const float cElbow = -(cElbowBend + cRaise) / 2.f;
    Turn(pRoot, "NPC R Forearm [RLar]", glm::quat(glm::cos(cElbow), glm::sin(cElbow), 0.f, 0.f), cWeight);

    NiAVObject* pArm = nullptr;
    for (const HandBone& cBone : cHandBones)
    {
        NiAVObject* pBone = Turn(pRoot, cBone.pName, glm::slerp(cBone.Moves[0], cBone.Moves[aMove], cOpen), cWeight);
        if (!pArm)
            pArm = pBone;
    }
    if (pArm)
        UpdateWorld(pArm);
}

void HookUpdateAnimation(Actor* apThis, float aDelta)
{
    (apThis == PlayerCharacter::Get() ? s_realPlayerUpdate : s_realUpdate)(apThis, aDelta);

    if (!s_isAnyPlaying)
        return;

    Playing playing{};
    float time = 0.f;
    {
        std::scoped_lock lock(s_lock);
        const auto it = s_playing.find(apThis->formID);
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
    Pose(apThis, playing.Move, time);
}

bool Hook(Actor* apActor) noexcept
{
    TUpdateAnimation*& real = apActor == PlayerCharacter::Get() ? s_realPlayerUpdate : s_realUpdate;
    if (real)
        return true;

    auto** ppSlot = *reinterpret_cast<TUpdateAnimation***>(apActor) + cUpdateAnimation;
    DWORD protection = 0;
    if (!VirtualProtect(ppSlot, sizeof(*ppSlot), PAGE_READWRITE, &protection))
        return false;

    real = *ppSlot;
    *ppSlot = &HookUpdateAnimation;
    VirtualProtect(ppSlot, sizeof(*ppSlot), protection, &protection);
    return true;
}
} // namespace

void HandMoves::Play(Actor* apActor, const uint32_t aMove) noexcept
{
    if (aMove >= cCount || !Hook(apActor))
        return;

    std::scoped_lock lock(s_lock);
    s_playing[apActor->formID] = {aMove, Clock::now()};
    s_isAnyPlaying = true;
}
