#include "COMMON/SCREEN.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_FINDREADYTRANSFERPLAYER.H"

extern void PAKInterface_RefreshPlayerPanel(s32 player);

/* Dispatch player-slot events using the current shared menu controller and
 * its measured 0xB68-byte player records. */
s32 Frontend_HandlePakProfileInput(s32 a,s32 b,u32 event,s32 key){
    s32 index=event&65535;
    if((event>>16)==3){
#if __SIZEOF_POINTER__ > 4
        switch(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase){
#else
#line 14
        switch(g_pakProfileScreenState->phase){
#endif
            case 6:
            if(key==10){
                s32 state;
#if __SIZEOF_POINTER__ > 4
                state=GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state;
#else
#line 18
                state=g_pakProfileScreenState->players[index].state;
#endif
                if(state==4){
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 21
                    g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 22
                    g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=state;
#else
#line 23
                    g_pakProfileScreenState->players[index].next=state;
#endif
                    PAKInterface_RefreshPlayerPanel(index);
                }
            }
            break;
            case 4:
            switch(key){
                case 11:
                case 13:
#if __SIZEOF_POINTER__ > 4
                if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state==0){
#else
#line 32
                if(g_pakProfileScreenState->players[index].state==0){
#endif
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 34
                    g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 35
                    g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=4;
#else
#line 36
                    g_pakProfileScreenState->players[index].next=4;
#endif
                    PAKInterface_RefreshPlayerPanel(index);
                }
                break;
                case 10:
                {
                    s32 state;
#if __SIZEOF_POINTER__ > 4
                    state=GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state;
#else
#line 43
                    state=g_pakProfileScreenState->players[index].state;
#endif
                    if(state==4){
                        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 46
                        g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 47
                        g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=state;
#else
#line 48
                        g_pakProfileScreenState->players[index].next=state;
#endif
                        PAKInterface_RefreshPlayerPanel(index);
                    }
                    break;
                }
            }
            break;
            case 0:
            if(key==11||key==13){
#if __SIZEOF_POINTER__ > 4
                if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state==0){
#else
#line 57
                if(g_pakProfileScreenState->players[index].state==0){
#endif
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 59
                    g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 60
                    g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=12;
#else
#line 61
                    g_pakProfileScreenState->players[index].next=12;
#endif
                    PAKInterface_RefreshPlayerPanel(index);
                }
            }
            break;
            case 3:
            if(key==11||key==13){
#if __SIZEOF_POINTER__ > 4
                if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state==0){
#else
#line 68
                if(g_pakProfileScreenState->players[index].state==0){
#endif
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 70
                    g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 71
                    g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=13;
#else
#line 72
                    g_pakProfileScreenState->players[index].next=13;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].sub=5;
#else
#line 73
                    g_pakProfileScreenState->players[index].sub=5;
#endif
                    PAKInterface_RefreshPlayerPanel(index);
                }
            }
            break;
            case 1:
            if(key==11||key==13){
#if __SIZEOF_POINTER__ > 4
                if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state==0){
#else
#line 80
                if(g_pakProfileScreenState->players[index].state==0){
#endif
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=14;
#else
#line 82
                    g_pakProfileScreenState->players[index].state=14;
#endif
                    if(PAKInterface_FindReadyTransferPlayer()>=0){
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 84
                        g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 85
                        g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=13;
#else
#line 86
                        g_pakProfileScreenState->players[index].next=13;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].sub=6;
#else
#line 87
                        g_pakProfileScreenState->players[index].sub=6;
#endif
                    }
                    PAKInterface_RefreshPlayerPanel(index);
                }
            }
            break;
            case 2:
            if(key==11||key==13){
#if __SIZEOF_POINTER__ > 4
                if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state==0){
#else
#line 95
                if(g_pakProfileScreenState->players[index].state==0){
#endif
                    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=14;
#else
#line 97
                    g_pakProfileScreenState->players[index].state=14;
#endif
                    if(PAKInterface_FindReadyTransferPlayer()>=0){
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].back=2;
#else
#line 99
                        g_pakProfileScreenState->players[index].back=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].state=2;
#else
#line 100
                        g_pakProfileScreenState->players[index].state=2;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].next=13;
#else
#line 101
                        g_pakProfileScreenState->players[index].next=13;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[index].sub=3;
#else
#line 102
                        g_pakProfileScreenState->players[index].sub=3;
#endif
                    }
                    PAKInterface_RefreshPlayerPanel(index);
                }
            }
            break;
            case 5:
            case 7:
            break;
        }
    }
    return 0;
}
