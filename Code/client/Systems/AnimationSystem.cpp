#include <TiltedOnlinePCH.h>

#include <Systems/AnimationSystem.h>

#include <Games/Animation/TESActionData.h>
#include <Games/Animation/ActorMediator.h>

#include <Games/References.h>

#include <Forms/BGSAction.h>
#include <AI/AIProcess.h>
#include <Camera/PlayerCamera.h>
#include <Misc/MiddleProcess.h>

#include <Messages/RequestActionEvents.h>
#include <Structs/Movement.h>

#include <Components.h>
#include <World.h>

#include <Forms/TESObjectCELL.h>
#include <Forms/TESWorldSpace.h>

// Players that slide around without moving a limb: tells which of the ways to get there it was
static void ReportStuckActions(Actor* apActor, const RemoteAnimationComponent& acAnimationComponent, const uint64_t aTick) noexcept
{
    constexpr uint64_t cStuckTime = 1000;

    static std::chrono::steady_clock::time_point s_nextReport{};
    const auto& actions = acAnimationComponent.TimePoints;
    const auto cNow = std::chrono::steady_clock::now();
    if (actions.empty() || cNow < s_nextReport || !apActor->GetExtension()->IsRemotePlayer())
        return;

    const uint64_t cFrontTick = actions.front().Tick;
    const bool cIsEarly = cFrontTick > aTick + cStuckTime;
    // Replayed actions have no tick
    const bool cIsLate = cFrontTick != 0 && cFrontTick + cStuckTime < aTick;
    if (!cIsEarly && !cIsLate)
        return;

    s_nextReport = cNow + 5s;
    spdlog::warn("Actions of player {:X} are stuck, waiting: {}, first: '{}' at {}, now: {}, to replay: {}, graph ready: {}", apActor->formID, actions.size(),
        actions.front().EventName.c_str(), cFrontTick, aTick, acAnimationComponent.ReplayCount, apActor->animationGraphHolder.IsReady());
}

void AnimationSystem::Update(World& aWorld, Actor* apActor, RemoteAnimationComponent& aAnimationComponent, const uint64_t aTick) noexcept
{
    auto& actions = aAnimationComponent.TimePoints;

    ReportStuckActions(apActor, aAnimationComponent, aTick);

    // Usually one per frame. More when frames take longer than the owner's, or the body would fall behind for good.
    constexpr size_t cMaxActionsPerFrame = 8;
    for (size_t i = 0; i < cMaxActionsPerFrame; ++i)
    {
        const auto it = std::begin(actions);
        if (it == std::end(actions) || it->Tick > aTick)
            return;

        // Check if animation graph is ready before attempting to play animations
        if (!apActor->animationGraphHolder.IsReady())
        {
            // Animation graph not ready, keep the action in queue and try again later
            return;
        }
        if (aAnimationComponent.ReplayCount > 0 && aAnimationComponent.ResetAnimationGraphForReplay)
        {
            apActor->animationGraphHolder.RevertAnimationGraphManager();
            aAnimationComponent.ResetAnimationGraphForReplay = false;
        }

        const auto& first = *it;

        const auto actionId = first.ActionId;
        const auto targetId = first.TargetId;

        const auto pAction = Cast<BGSAction>(TESForm::GetById(actionId));
        const auto pTarget = Cast<TESObjectREFR>(TESForm::GetById(targetId));

        apActor->actorState.flags1 = first.State1;
        apActor->actorState.flags2 = first.State2;

        apActor->LoadAnimationVariables(first.Variables);

        aAnimationComponent.LastRanAction = first;

        // Play the animation
        TESActionData actionData(first.Type & 0x3, apActor, pAction, pTarget);
        actionData.eventName = BSFixedString(first.EventName.c_str());
        actionData.idleForm = Cast<TESIdleForm>(TESForm::GetById(first.IdleId));
        actionData.someFlag = ((first.Type & 0x4) != 0) ? 1 : 0;

        const auto result = ActorMediator::Get()->ForceAction(&actionData);
        if (!result && !first.EventName.empty() && apActor->GetExtension()->IsRemotePlayer())
            spdlog::info("Player {:X} couldn't play '{}', action: {:X}, idle: {:X}", apActor->formID, first.EventName.c_str(), actionId, first.IdleId);

        const bool cIsReplay = aAnimationComponent.ReplayCount > 0;
        if (cIsReplay)
            aAnimationComponent.ReplayCount--;

        actions.pop_front();

        // Each of these builds on the state the last one left
        if (cIsReplay)
            return;
    }
}

void AnimationSystem::Setup(World& aWorld, const entt::entity aEntity) noexcept
{
    aWorld.emplace_or_replace<RemoteAnimationComponent>(aEntity);
}

void AnimationSystem::Clean(World& aWorld, const entt::entity aEntity) noexcept
{
    if (aWorld.all_of<RemoteAnimationComponent>(aEntity))
        aWorld.remove<RemoteAnimationComponent>(aEntity);
}

void AnimationSystem::AddActionsForReplay(RemoteAnimationComponent& aAnimationComponent,
                                          const ActionReplayChain& acReplay) noexcept
{
    // A replay rebuilds past state, so it is due right away rather than when playback reaches the original ticks
    for (auto action : acReplay.Actions)
    {
        action.Tick = 0;
        aAnimationComponent.TimePoints.push_back(std::move(action));
    }

    aAnimationComponent.ReplayCount = acReplay.Actions.size();
    aAnimationComponent.ResetAnimationGraphForReplay = acReplay.ResetAnimationGraph;
}

void AnimationSystem::AddAction(RemoteAnimationComponent& aAnimationComponent, const std::string& acActionDiff) noexcept
{
    auto itor = std::begin(aAnimationComponent.TimePoints);
    const auto end = std::cend(aAnimationComponent.TimePoints);

    auto& lastProcessedAction = aAnimationComponent.LastProcessedAction;

    TiltedPhoques::ViewBuffer buffer((uint8_t*)acActionDiff.data(), acActionDiff.size());
    Buffer::Reader reader(&buffer);

    lastProcessedAction.ApplyDifferential(reader);

    aAnimationComponent.TimePoints.push_back(lastProcessedAction);
}

void AnimationSystem::SerializeMovement(World& aWorld, Actor* apActor, Movement& aMovement) noexcept
{
    if (const auto pCell = apActor->parentCell)
        aWorld.GetModSystem().GetServerModId(pCell->formID, aMovement.CellId.ModId, aMovement.CellId.BaseId);

    if (const auto pWorldSpace = apActor->GetWorldSpace())
        aWorld.GetModSystem().GetServerModId(pWorldSpace->formID, aMovement.WorldSpaceId.ModId, aMovement.WorldSpaceId.BaseId);

    aMovement.Position = apActor->position;

    aMovement.Rotation.x = apActor->rotation.x;
    aMovement.Rotation.y = apActor->rotation.z;

    apActor->SaveAnimationVariables(aMovement.Variables);

    if (apActor->currentProcess && apActor->currentProcess->middleProcess)
    {
        aMovement.Direction = apActor->currentProcess->middleProcess->direction;

        static BSFixedString s_targetLocation("TargetLocation");
        NiPoint3 target{};

        if (apActor == PlayerCharacter::Get() && apActor->currentProcess->middleProcess->lookAt && PlayerCamera::Get()->IsThirdPerson() &&
            apActor->animationGraphHolder.GetVariableNiPoint3(&s_targetLocation, &target))
        {
            aMovement.HasLookAt = true;
            aMovement.LookOffset = target - apActor->GetLookingAtLocation();
        }
    }
}

void AnimationSystem::SerializeActions(RequestActionEvents& aMessage, LocalComponent& localComponent, LocalAnimationComponent& animationComponent) noexcept
{
    if (animationComponent.Actions.empty())
        return;

    localComponent.CurrentAction = animationComponent.Actions.back();

    aMessage.Actions[localComponent.Id] = std::move(animationComponent.Actions);
    animationComponent.Actions.clear();
}

bool AnimationSystem::Serialize(World& aWorld, const ActionEvent& aActionEvent, const ActionEvent& aLastProcessedAction, std::string* apData)
{
    uint32_t actionBaseId = 0;
    uint32_t actionModId = 0;
    if (!aWorld.GetModSystem().GetServerModId(aActionEvent.ActionId, actionModId, actionBaseId))
        return false;

    uint32_t targetBaseId = 0;
    uint32_t targetModId = 0;
    if (!aWorld.GetModSystem().GetServerModId(aActionEvent.TargetId, targetModId, targetBaseId))
        return false;

    uint8_t scratch[1 << 14];
    TiltedPhoques::ViewBuffer buffer(scratch, std::size(scratch));
    Buffer::Writer writer(&buffer);
    aActionEvent.GenerateDifferential(aLastProcessedAction, writer);

    apData->assign(buffer.GetData(), buffer.GetData() + writer.Size());

    return true;
}
