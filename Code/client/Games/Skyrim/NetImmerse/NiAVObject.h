#pragma once

#include <NetImmerse/NiObjectNET.h>

struct BSFixedString;

struct NiAVObject : NiObjectNET
{
    virtual ~NiAVObject();

    virtual void sub_26();
    virtual void sub_27();
    virtual void sub_28();
    virtual void sub_29();
    virtual NiAVObject* GetByName(BSFixedString& aName);

    uint8_t pad30[0x7C - 0x30];
    float worldRotation[3][3]; // 7C, the world transform
    NiPoint3 worldPosition;    // A0
    uint8_t padAC[0x110 - 0xAC];
};

static_assert(offsetof(NiAVObject, worldRotation) == 0x7C);
static_assert(offsetof(NiAVObject, worldPosition) == 0xA0);
static_assert(sizeof(NiAVObject) == 0x110);
