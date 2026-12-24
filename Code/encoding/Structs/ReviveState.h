#pragma once

#include <cstdint>

//! How far a player is with helping another one up.
enum class ReviveState : uint8_t
{
    kStopped,
    kHelping,
    kDone,
    kReaching // By the one who is down, that makes it faster
};
