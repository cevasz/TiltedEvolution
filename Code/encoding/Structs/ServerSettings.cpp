#include "ServerSettings.h"
#include <TiltedCore/Serialization.hpp>

using TiltedPhoques::Serialization;

bool ServerSettings::operator==(const ServerSettings& acRhs) const noexcept
{
    return Difficulty == acRhs.Difficulty && GreetingsEnabled == acRhs.GreetingsEnabled && PvpEnabled == acRhs.PvpEnabled && SyncPlayerHomes == acRhs.SyncPlayerHomes && DeathSystemEnabled == acRhs.DeathSystemEnabled && AutoPartyJoin == acRhs.AutoPartyJoin && ConsoleCommandsAllowed == acRhs.ConsoleCommandsAllowed && PersonalLoot == acRhs.PersonalLoot && EnemyToughness == acRhs.EnemyToughness && EnemyDamage == acRhs.EnemyDamage && ReviveSeconds == acRhs.ReviveSeconds;
}

bool ServerSettings::operator!=(const ServerSettings& acRhs) const noexcept
{
    return !this->operator==(acRhs);
}

void ServerSettings::Serialize(TiltedPhoques::Buffer::Writer& aWriter) const noexcept
{
    Serialization::WriteVarInt(aWriter, Difficulty);
    Serialization::WriteBool(aWriter, GreetingsEnabled);
    Serialization::WriteBool(aWriter, PvpEnabled);
    Serialization::WriteBool(aWriter, SyncPlayerHomes);
    Serialization::WriteBool(aWriter, DeathSystemEnabled);
    Serialization::WriteBool(aWriter, SyncPlayerCalendar);
    Serialization::WriteBool(aWriter, AutoPartyJoin);
    Serialization::WriteBool(aWriter, ConsoleCommandsAllowed);
    Serialization::WriteBool(aWriter, PersonalLoot);
    Serialization::WriteVarInt(aWriter, EnemyToughness);
    Serialization::WriteVarInt(aWriter, EnemyDamage);
    Serialization::WriteVarInt(aWriter, ReviveSeconds);
}

void ServerSettings::Deserialize(TiltedPhoques::Buffer::Reader& aReader) noexcept
{
    Difficulty = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    GreetingsEnabled = Serialization::ReadBool(aReader);
    PvpEnabled = Serialization::ReadBool(aReader);
    SyncPlayerHomes = Serialization::ReadBool(aReader);
    DeathSystemEnabled = Serialization::ReadBool(aReader);
    SyncPlayerCalendar = Serialization::ReadBool(aReader);
    AutoPartyJoin = Serialization::ReadBool(aReader);
    ConsoleCommandsAllowed = Serialization::ReadBool(aReader);
    PersonalLoot = Serialization::ReadBool(aReader);
    EnemyToughness = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    EnemyDamage = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
    ReviveSeconds = Serialization::ReadVarInt(aReader) & 0xFFFFFFFF;
}
