#pragma once

struct Actor;

// What actors do with their right arm, or all of them. The game has no such animations, so the bones are moved instead.
namespace HandMoves
{
constexpr uint32_t cCount = 3;

// Rock, paper or scissors: three shakes of the fist, as long as the UI counts, and then the move
void Play(Actor* apActor, uint32_t aMove) noexcept;

// Holds out a hand to the other one, until told to let go
void ReachFor(Actor* apActor, const Actor* apOther) noexcept;
void LetGo(Actor* apActor) noexcept;

// One of Dances, from the given second on. Goes on until told to let go
void Dance(Actor* apActor, uint32_t aDance, float aTime) noexcept;
} // namespace HandMoves
