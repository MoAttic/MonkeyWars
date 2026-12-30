#include "COMMON/STATERECAT10.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "include_asm.h"
#include "AI/WEAPONSHAKE/WEAPONSHAKE.H"

/* 80231F5C_15.CPP */
u32 Weapon_UpdateShakeAxis(CShakeAxis *state) {
    f32 scale;
    f32 step;

    if (state->value > state->m_LastShake) {
        state->m_LastShake = state->value;
    }
    if (state->m_Amp == 0.0f) {
        state->m_Angle = g_weaponShakeInitialAngle;
    }
    if (state->m_Amp < state->m_LastShake + state->m_LastShake) {
        state->m_Amp = state->m_LastShake + state->m_LastShake;
    }

    step = g_frameElapsedTime;
    scale = g_weaponShakeAngleRate;
    state->value = Graphu64_DecayToZero(state->value, step * scale, g_frameElapsedTime);
    state->m_LastShake = Graphu64_DecayToZero(state->m_LastShake, g_frameElapsedTime * scale, g_frameElapsedTime);

    switch (state->mode) {
    case 1:
        if (state->m_Amp > 0.0f) {
            state->m_Angle += (state->m_Amp + state->m_Amp) * (g_frameElapsedTime * scale);
            state->m_Amp = Graphu64_DecayToZero(state->m_Amp, g_weaponShakeActiveDecay, g_frameElapsedTime);
        }
        break;
    case 0:
        if (state->m_Amp > 0.0f) {
            state->m_Amp = Graphu64_DecayToZero(state->m_Amp, g_weaponShakeIdleDecay, g_frameElapsedTime);
        }
        break;
    default:
        break;
    }

    return state->m_Amp == 0.0f;
}

const float k_WeaponshakeEncodedWords[4] = {
    9e+01f, 3.0f, 6.0f, 6.0f,
};

/* 800C8180.CPP */
const float k_WeaponshakeEncodedWordsBlock1[4] = {
    1.0f, 0.017453294f, 0.017453294f, 0.017453294f,
};
