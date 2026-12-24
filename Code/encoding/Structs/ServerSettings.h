#pragma once

using TiltedPhoques::Buffer;

struct ServerSettings
{
    bool operator==(const ServerSettings& acRhs) const noexcept;
    bool operator!=(const ServerSettings& acRhs) const noexcept;

    void Serialize(TiltedPhoques::Buffer::Writer& aWriter) const noexcept;
    void Deserialize(TiltedPhoques::Buffer::Reader& aReader) noexcept;

    uint32_t Difficulty{};
    bool GreetingsEnabled{};
    bool PvpEnabled{};
    bool SyncPlayerHomes{};
    bool DeathSystemEnabled{};
    bool SyncPlayerCalendar{};
    bool AutoPartyJoin{};
    bool ConsoleCommandsAllowed{true};
    // Every player gets their own loot from containers, corpses and the ground
    bool PersonalLoot{};
    // How much tougher enemies get for each player nearby after the first, in percent
    uint32_t EnemyToughness{};
    uint32_t EnemyDamage{};
    // How long a downed player can be revived for
    uint32_t ReviveSeconds{};
};
