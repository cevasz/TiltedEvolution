#pragma once

namespace HostService
{
// Starts the server that ships with the mod, unless this game already did. It closes along with the game.
bool LaunchServer() noexcept;

// The address friends should use to join, the Tailscale one if there is any. Empty when unknown.
std::string GetAddress() noexcept;
} // namespace HostService
