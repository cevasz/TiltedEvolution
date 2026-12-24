#pragma once

#include <NetImmerse/NiObjectNET.h>

struct BSFixedString;
struct NiNode;

struct NiTransform
{
    float Rotation[3][3]{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}; // by rows
    glm::vec3 Translation{};
    float Scale = 1.f;
};

static_assert(sizeof(NiTransform) == 0x34);

struct NiAVObject : NiObjectNET
{
    virtual ~NiAVObject();

    virtual void sub_26();
    virtual void sub_27();
    virtual void sub_28();
    virtual void sub_29();
    virtual NiAVObject* GetByName(BSFixedString& aName);

    NiAVObject* parent; // 30, always a node
    uint8_t pad38[0x48 - 0x38];
    NiTransform local; // 48
    NiTransform world; // 7C
    uint8_t padB0[0x110 - 0xB0];
};

static_assert(offsetof(NiAVObject, local) == 0x48);
static_assert(offsetof(NiAVObject, world) == 0x7C);
static_assert(sizeof(NiAVObject) == 0x110);
