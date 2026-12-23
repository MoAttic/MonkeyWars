/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Embedded player wheel and item menu records shared by SharedPlayer, TEAMMENU.H and OBJRECAT18V6.H. */
#ifndef COMMON_PLAYER_WHEELS_H
#define COMMON_PLAYER_WHEELS_H
#include "TYPES.H"

typedef struct CBarrelWeapon_t {
    s32 m_Weapon;
    void *m_pInfo;
    s32 m_bEnabled;
    f32 m_Rot;
    f32 m_Spin;
    f32 m_Scale;
} CBarrelWeapon;

typedef struct CBarrel_t {
    s32 m_Mode;
    f32 m_Time;
    f32 m_Alpha;
    f32 m_Rot;
    s32 m_Dir;
    f32 m_Glow;
    s32 CurrentWeaponListSize;
    CBarrelWeapon m_WeaponList[36];
    s32 m_Selected;
    s32 m_QuickSelect;
    s32 m_ButtonAWheel;
    s32 m_DisplaySlot;
    s32 m_UnderwaterWhenSetup;
    s32 m_WheelIndexLastFrame;
} CBarrel;

typedef struct TeamMenuSlotView {
    s32 team;
    s32 unused;
    f32 angle;
    s32 unused2;
    f32 scale;
} TeamMenuSlotView;

typedef struct TeamMenu {
    s32 state;
    s32 unused;
    f32 open;
    s32 reset;
    u8 reserved10[4];
    f32 spin;
    s32 count;
    TeamMenuSlotView slots[4];
    s32 cursor;
    s32 hover;
} TeamMenu;

typedef struct CItem {
    int active;
    int state;
    s32 resource;
    u8 key;
    unsigned char generation;
    char padE[2];
    s32 imageResource;
    s32 imageFrameOrTextureHandle;
    short transitionStep;
    int transitionFrame;
    f32 value;
    s32 extra;
    f32 restoreValue;
    s32 restoreExtra;
    void *selectCallback;
    union {
        void *updateCallback; /* item menu entries */
        s32 textureId; /* impact mark entries */
    };
} CItem;

typedef struct CItemMenu_t {
    unsigned char active;
    unsigned char m_ModePos;
    char pad2[2];
    CItem entries[4];
    short m_LastItemPos;
    short m_ItemAlphaFade;
    int m_FrameCount;
} CItemMenu;

#endif
