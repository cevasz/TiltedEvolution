#pragma once

// Worked out from the game's own skeleton.nif, for the right arm: its joints all bend around their X axis.
// Local rotations as w, x, y, z.
struct HandBone
{
    const char* pName;
    glm::quat Moves[3]; // rock, paper, scissors
};

constexpr float cElbowBend = 1.5849f;

inline const HandBone cHandBones[]{
    {"NPC R UpperArm [RUar]", {{0.7012f, -0.6844f, 0.1867f, -0.0709f}, {0.7012f, -0.6844f, 0.1867f, -0.0709f}, {0.7012f, -0.6844f, 0.1867f, -0.0709f}}},
    {"NPC R Hand [RHnd]", {{0.4226f, 0.0000f, 0.0000f, 0.9063f}, {0.3746f, 0.0000f, 0.0000f, 0.9272f}, {0.3746f, 0.0000f, 0.0000f, 0.9272f}}},
    {"NPC R Finger00 [RF00]", {{0.7553f, 0.0407f, 0.3790f, -0.5331f}, {0.7494f, 0.0605f, 0.3904f, -0.5314f}, {0.5089f, 0.3337f, 0.3701f, -0.7020f}}},
    {"NPC R Finger01 [RF01]", {{0.9135f, 0.3992f, -0.0719f, 0.0314f}, {0.9923f, 0.0960f, -0.0781f, 0.0076f}, {0.8989f, 0.4310f, -0.0707f, 0.0339f}}},
    {"NPC R Finger02 [RF02]", {{0.8745f, 0.4843f, -0.0214f, 0.0118f}, {0.9997f, 0.0088f, -0.0244f, 0.0002f}, {0.9958f, 0.0879f, -0.0243f, 0.0021f}}},
    {"NPC R Finger10 [RF10]", {{0.7750f, 0.6294f, 0.0332f, 0.0460f}, {0.9954f, 0.0401f, 0.0684f, 0.0540f}, {0.9904f, 0.0429f, 0.1204f, 0.0518f}}},
    {"NPC R Finger11 [RF11]", {{0.6756f, 0.7373f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}}},
    {"NPC R Finger12 [RF12]", {{0.8870f, 0.4617f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}}},
    {"NPC R Finger20 [RF20]", {{0.7732f, 0.6272f, 0.0245f, 0.0905f}, {0.9954f, 0.0371f, -0.0175f, 0.0864f}, {0.9859f, 0.0263f, -0.1387f, 0.0902f}}},
    {"NPC R Finger21 [RF21]", {{0.6756f, 0.7373f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}}},
    {"NPC R Finger22 [RF22]", {{0.8870f, 0.4617f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}}},
    {"NPC R Finger30 [RF30]", {{0.7652f, 0.6182f, 0.0148f, 0.1791f}, {0.9792f, 0.0278f, -0.1302f, 0.1530f}, {0.7652f, 0.6182f, 0.0148f, 0.1791f}}},
    {"NPC R Finger31 [RF31]", {{0.6756f, 0.7373f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}, {0.6756f, 0.7373f, 0.0000f, 0.0000f}}},
    {"NPC R Finger32 [RF32]", {{0.8870f, 0.4617f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}, {0.8870f, 0.4617f, 0.0000f, 0.0000f}}},
    {"NPC R Finger40 [RF40]", {{0.7605f, 0.6067f, 0.0094f, 0.2312f}, {0.9573f, 0.0101f, -0.2159f, 0.1919f}, {0.7605f, 0.6067f, 0.0094f, 0.2312f}}},
    {"NPC R Finger41 [RF41]", {{0.6756f, 0.7373f, 0.0000f, 0.0000f}, {0.9986f, 0.0523f, 0.0000f, 0.0000f}, {0.6756f, 0.7373f, 0.0000f, 0.0000f}}},
    {"NPC R Finger42 [RF42]", {{0.8870f, 0.4617f, 0.0000f, 0.0000f}, {0.9994f, 0.0349f, 0.0000f, 0.0000f}, {0.8870f, 0.4617f, 0.0000f, 0.0000f}}},
};

// An arm held out to somebody straight ahead, thumb up. The upper arm is relative to the actor instead of its chest.
constexpr float cReachBend = 0.3491f;
inline const glm::quat cReachArm{0.3792f, -0.4242f, 0.6785f, 0.4647f};
inline const glm::quat cReachHand{0.1045f, 0.0000f, 0.0000f, 0.9945f};
