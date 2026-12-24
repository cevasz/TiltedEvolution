#pragma once

struct Actor;

// Rock, paper, scissors played with the actor's own arm. The game has no such animation, so its bones are moved instead.
namespace HandMoves
{
constexpr uint32_t cCount = 3;

// Three shakes of the fist, as long as the UI counts, and then the move
void Play(Actor* apActor, uint32_t aMove) noexcept;
} // namespace HandMoves
