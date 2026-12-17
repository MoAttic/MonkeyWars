#include "LIBAUDIO/libaudio.h"

/* cspsetbank.CPP */
void alCSPSetBank(ALCSPlayer *player, ALBank *bank) {
    ALEvent bankEvent;

    __builtin_memset(&bankEvent, 0, sizeof(bankEvent));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(bankEvent.msg.spbank.bank, bank);
#else
#line 8
    bankEvent.msg.spbank.bank = bank;
#endif
#line 9
    bankEvent.type = 0xE;
    alEvtqPostEvent(&player->evtq, &bankEvent, 0);
}

void alCSPSetChlFXMix(ALCSPlayer *player, u8 channel, u8 effectMix) {
    Buf16c controlEvent;

    __builtin_memset(&controlEvent, 0, sizeof(controlEvent));
    controlEvent.count = 2;
    controlEvent.f8 = (s8)(channel | 0xB0);
    controlEvent.fA = effectMix;
    controlEvent.zero = 0;
    controlEvent.f9 = 0x5B;
    alEvtqPostEvent(&player->evtq, &controlEvent, 0);
}
