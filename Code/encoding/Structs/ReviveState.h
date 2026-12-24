#pragma once

#include <cstdint>

//! How far a player is with helping another one up.
enum class ReviveState : uint8_t
{
    kStopped,
    kHelping,
    kDone
};
