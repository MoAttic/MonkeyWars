#include "MATH/N64_ENG.H"
#include "COMMON/CALLBACK.H"
#include "TYPES.H"
#include "COMMON/AUDIO_INITIALIZE.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/INTEGERSTATE530.H"
#include "MATH/SMSMNGR_INITIALIZESCREENMANAGER.H"
#include "RESMGR/STREAM.H"
#include "MATH/SM_SMNGR.H"

typedef struct Shared_MenuDefinition Shared_MenuDefinition;
#if __SIZEOF_POINTER__ > 4
struct Shared_MenuDefinition {
    u32 unknown00[3];
    s16 ownerId;
    u16 reservedWord;
    u16 reservedWord1;
    u16 flags;
    u32 reservedElements[11];
    s32 loadedResource;
    N64cGuestPtr defaultFocus;
};
#else
#line 12
struct Shared_MenuDefinition {
    u32 unknown00[3];
    s16 ownerId;
    u16 reservedWord;
    u16 reservedWord1;
    u16 flags;
    u32 reservedElements[11];
    s32 loadedResource;
    Shared_MenuDefinition *defaultFocus;
};
#endif
void SmSmngr_InitializeCurrentScreen(void);
void Menu_PopScreen(void);
void StreamBufferFree(StreamBuffer *);
void Stream_DrainResourceWork(void);
void Node_AcquireArchiveEntry(s32);
void Node_ReleaseReferencedBuffer(s32);




#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_screenDefaultFocus;
#else
#line 32
extern Shared_MenuDefinition *g_screenDefaultFocus;
#endif
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

#ifdef RAGE_NATIVE_SETTINGS
/* The game's switch. The game's options entries open the port's OPTIONS page in place of the game's own, so the id goes
 * through the gateway first. A switch that means the game's own screen calls SmXlate_SwitchScreenLiteral. */
void SmXlate_SwitchScreen(s32 index) {
    SmXlate_SwitchScreenLiteral(NativeOptions_Gateway(index));
}

/* A switch to the screen the id names, never to a port page in its place. */
void SmXlate_SwitchScreenLiteral(s32 index) {
#else
void SmXlate_SwitchScreen(s32 index) {
#endif
    s32 (*pushBeginCallback)(s32, s32, s32, s32);
    s32 (*pushOwnerCallback)(s32, s32, s32, s32);
    s32 (*replaceLoadCallback)(s32, s32, s32, s32);
    s32 (*replaceReadyCallback)(s32, s32, s32, s32);
    s32 (*focusEnterCallback)(s32, s32, s32, s32);
    s32 (*switchCompleteCallback)(s32, s32, s32, s32);
    s32 (*callback)(s32, s32, s32, s32);
    s32 (*focusLeaveCallback)(s32, s32, s32, s32);
    s32 (*pushLoadCallback)(s32, s32, s32, s32);
    s32 (*pushReadyCallback)(s32, s32, s32, s32);
    s32 oldFocusOwner;
    s32 newFocusOwner;
    s32 (*replaceLoader)(s32);
    s32 (*pushLoader)(s32);
    s32 currentOrInvalidIndex;
    Shared_MenuDefinition *updatedFocus;
    s32 argument;
    s32 e03_arg_copy;
    s32 focus_index_final;
    s32 focus_index;
    s32 callback_status;
    s32 callback_status_5;
    s32 savedReplaceReadyHandled;
    s32 savedFocusEnterHandled;
    s32 savedSwitchCompleteHandled;
    s32 owner;
    s32 handled;
    s32 savedFocusLeaveHandled;
    s32 savedPushLoadHandled;
    s32 savedPushReadyHandled;
    s32 savedPushBeginHandled;
    s32 savedPushOwnerHandled;
    s32 savedReplaceLoadHandled;
    s32 current;
    s32 load_flag;
    s32 *transition_state;
    s32 menuScreenOwnerResult;
    s32 currentScreenIndex;
    Shared_MenuDefinition *priorDefaultFocus;
    s32 previousScreenIndex;
    s32 search_bound;
    s32 screenSearchIndex;
    s32 activeSearchIndex;
    s32 releaseIndex;
    s32 releaseCursor;
    s32 alreadyActive;
    ScreenEntry *search_entries;
    s32 refreshFocus;
    s32 screenFound;
    s32 remainingHandlerCount;
    ScreenManager *manager;
    ScreenEntry *newScreenEntry;
    ScreenEntry *parentScreenEntry;
    Shared_MenuDefinition *focus;
    ScreenEntry *pushedScreenEntry;
    ScreenEntry *replacedScreenEntry;
    Shared_MenuDefinition *finalFocus;
    void *screens;
    Shared_MenuDefinition *newDefinition;
    Shared_MenuDefinition *replacementDefinition;
    Shared_MenuDefinition *parentDefinition;
    Shared_MenuDefinition *pushedDefinition;
    ScreenManager *releaseManager;
    Shared_MenuDefinition *currentDefinition;
    struct MenuHandlerEntry *handlerCursor;
    ScreenEntry *screenCursor;
    ScreenEntry *activeScreenCursor;

    Stream_DrainResourceWork();
    alreadyActive = 0;
    refreshFocus = 1;
    if (g_screenManager->current >= 0) {
        GetMenuScreenOwner();
    }
    previousScreenIndex = g_screenManager->current;
#if __SIZEOF_POINTER__ > 4
    screens = GUEST_GET(g_screenManager->screens, void *);
#else
#line 116
    screens = g_screenManager->screens;
#endif
#line 117
    screenSearchIndex = 0;
    if (previousScreenIndex >= 0) {
        search_bound = previousScreenIndex;
        screenCursor = (void *)screens;
loop_4:
        screenSearchIndex += 1;
        if (screenCursor->owner == index) {
            goto block_found_trampoline;
        }
        screenCursor++;
        if (search_bound >= screenSearchIndex) {
            goto loop_4;
        }
    }
    screenFound = 0;
block_search_check:
    if (screenFound == 0) {
        goto block_not_found;
    }
    {
        menuScreenOwnerResult = GetMenuScreenOwner();
        activeSearchIndex = g_screenManager->lowIndex;
        currentOrInvalidIndex = g_screenManager->current;
        if (currentOrInvalidIndex >= activeSearchIndex) {
#if __SIZEOF_POINTER__ > 4
            search_entries = GUEST_GET(g_screenManager->screens, ScreenEntry *);
#else
#line 141
            search_entries = g_screenManager->screens;
#endif
#line 142
            do {
                if (search_entries[activeSearchIndex].owner == index) {
                    alreadyActive = 1;
                }
                activeSearchIndex += 1;
            } while (currentOrInvalidIndex >= activeSearchIndex);
        }
        manager = g_screenManager;
        if (((ScreenEntry *)screens)[manager->current].owner != index) {
            do {
                manager->screenChangePending = 1;
                Menu_PopScreen();

                manager = g_screenManager;
            } while (((ScreenEntry *)screens)[g_screenManager->current].owner != index);
        }
        g_screenManager->cacheCount = 0;
        g_screenManager->focus = menuScreenOwnerResult;
        if (alreadyActive == 0) {
            Node_AcquireArchiveEntry(index);
            newDefinition = Node_GetScreenData(index);
#if __SIZEOF_POINTER__ > 4
            newScreenEntry = ((void *)&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current]);
#else
#line 163
            newScreenEntry = ((void *)&g_screenManager->screens[g_screenManager->current]);
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(newScreenEntry->primary, newDefinition);
#else
#line 164
            newScreenEntry->primary = newDefinition;
#endif
#line 165
            newScreenEntry->owner = index;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(newScreenEntry->focus, GUEST_GET(newDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 166
            newScreenEntry->focus = newDefinition->defaultFocus;
#endif
#line 167
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_screenDefaultFocus, GUEST_GET(newDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 167
            g_screenDefaultFocus = newDefinition->defaultFocus;
#endif
            currentDefinition = newDefinition;
            SmSmngr_InitializeCurrentScreen();
            if (((u16) currentDefinition->flags >> 12) & 1) {

                load_flag = 1;
                current = g_screenManager->current;
loop_18:
                if ((((u16) currentDefinition->flags >> 12) & 1) == load_flag) {
                    currentScreenIndex = --g_screenManager->current;
                    g_screenManager->lowIndex = currentScreenIndex;

                    screenSearchIndex = g_screenManager->current;
#if __SIZEOF_POINTER__ > 4
                    Node_AcquireArchiveEntry(GUEST_GET(g_screenManager->screens, ScreenEntry *)[screenSearchIndex].owner);
#else
#line 180
                    Node_AcquireArchiveEntry(g_screenManager->screens[screenSearchIndex].owner);
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
                    owner = GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner;
#else
#line 181
                    owner = g_screenManager->screens[g_screenManager->current].owner;
#endif
#line 182
                    parentDefinition = Node_GetScreenData(owner);
#if __SIZEOF_POINTER__ > 4
                    parentScreenEntry = ((void *)&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current]);
#else
#line 183
                    parentScreenEntry = ((void *)&g_screenManager->screens[g_screenManager->current]);
#endif
#line 184
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(parentScreenEntry->primary, parentDefinition);
#else
#line 184
                    parentScreenEntry->primary = parentDefinition;
#endif
#line 185
                    parentScreenEntry->owner = owner;
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(parentScreenEntry->focus, GUEST_GET(parentDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 186
                    parentScreenEntry->focus = parentDefinition->defaultFocus;
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(g_screenDefaultFocus, GUEST_GET(parentDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 187
                    g_screenDefaultFocus = parentDefinition->defaultFocus;
#endif
                    g_screenManager->cacheCount = 0;
                    currentDefinition = parentDefinition;
                    SmSmngr_InitializeCurrentScreen();
                    goto loop_18;
                }
                g_screenManager->current = current;
            }
            goto block_78;
block_found_trampoline:
            screenFound = 1;
            goto block_search_check;
        } else {
#if __SIZEOF_POINTER__ > 4
            currentDefinition = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary, Shared_MenuDefinition *);
#else
#line 200
            currentDefinition = g_screenManager->screens[g_screenManager->current].primary;
#endif
#line 201
#if __SIZEOF_POINTER__ > 4
            g_screenManager->cacheCount = 0;
#else
#line 201
            g_screenManager->cacheCount = 0;
#endif
#line 202
            if (((ScreenManager *)g_screenManager)->current != -1) {
#if __SIZEOF_POINTER__ > 4
                callback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 203
                callback = g_screenManager->callback;
#endif
#line 204
                if (callback != 0) {
                    handled = g_screenManager->handled;
                    g_screenManager->handled = 0;
                    callback(3591, 0, 0, 0);
                    callback_status = g_screenManager->handled;
                    if (callback_status == 1) {
                        refreshFocus = 0;
                        g_screenManager->handled = handled;
                        goto after_found_callback;
                    }
                    g_screenManager->handled = handled;
                }
                DispatchCurrentScreenEvent(1, 3591, 0, 0, 0);
                goto block_27;
            } else {
block_27:
                refreshFocus = 0;
            }
        }
after_found_callback:
        goto block_78;
    }
block_not_found:
    Node_AcquireArchiveEntry(index);
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_ConfigureAcquiredScreen(index, Node_GetScreenData(index));
#endif
    if (((u16) (((Shared_MenuDefinition *)(Node_GetScreenData(index)))->flags) >> 12) & 1) {
#if __SIZEOF_POINTER__ > 4
        focus = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, Shared_MenuDefinition *);
#else
#line 229
        focus = g_screenManager->screens[g_screenManager->current].focus;
#endif
#line 230
#if __SIZEOF_POINTER__ > 4
        if ((focus != 0) && ((oldFocusOwner = focus->ownerId, (Node_IsValidScreenIndex((s32) oldFocusOwner) == 0)) || (oldFocusOwner == GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner)) && ((focus_index = g_screenManager->current), (oldFocusOwner != g_screenManager->focus)) && ((currentOrInvalidIndex = -1), (focus_index != currentOrInvalidIndex))) {
#else
#line 230
        if ((focus != 0) && ((oldFocusOwner = focus->ownerId, (Node_IsValidScreenIndex((s32) oldFocusOwner) == 0)) || (oldFocusOwner == g_screenManager->screens[g_screenManager->current].owner)) && ((focus_index = g_screenManager->current), (oldFocusOwner != g_screenManager->focus)) && ((currentOrInvalidIndex = -1), (focus_index != currentOrInvalidIndex))) {
#endif
#line 231
#if __SIZEOF_POINTER__ > 4
            focusLeaveCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 231
            focusLeaveCallback = g_screenManager->callback;
#endif
#line 232
            if (focusLeaveCallback != 0) {
                savedFocusLeaveHandled = g_screenManager->handled;
                g_screenManager->handled = 0;
                focusLeaveCallback(16, 0, 0, 0);
                callback_status = g_screenManager->handled;
                if (callback_status == 1) {
                    g_screenManager->handled = savedFocusLeaveHandled;
                    goto after_focus10;
                }
                g_screenManager->handled = savedFocusLeaveHandled;
            }
#if __SIZEOF_POINTER__ > 4
            if (oldFocusOwner == ((GUEST_GET((GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary), Shared_MenuDefinition *))->ownerId)) {
#else
#line 243
            if (oldFocusOwner == (((Shared_MenuDefinition *)(g_screenManager->screens[g_screenManager->current].primary))->ownerId)) {
#endif
#line 244
                SmSmngr_DispatchPrimaryScreenEvent(16, 0, 0, 0);
            } else {
                DispatchElementEvent(oldFocusOwner, 16, 0, 0, 0);
            }
        }
after_focus10:
        g_screenManager->focus = GetMenuScreenOwner();
        g_screenManager->current = (s32) (g_screenManager->current + 1);
        pushedDefinition = Node_GetScreenData(index);
#if __SIZEOF_POINTER__ > 4
        pushedScreenEntry = ((void *)&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current]);
#else
#line 253
        pushedScreenEntry = ((void *)&g_screenManager->screens[g_screenManager->current]);
#endif
#line 254
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(pushedScreenEntry->primary, pushedDefinition);
#else
#line 254
        pushedScreenEntry->primary = pushedDefinition;
#endif
#line 255
        pushedScreenEntry->owner = index;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(pushedScreenEntry->focus, GUEST_GET(pushedDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 256
        pushedScreenEntry->focus = pushedDefinition->defaultFocus;
#endif
#line 257
        currentDefinition = pushedDefinition;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_screenDefaultFocus, GUEST_GET(currentDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 258
        g_screenDefaultFocus = currentDefinition->defaultFocus;
#endif
#if __SIZEOF_POINTER__ > 4
        StreamBufferFree(&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].data);
#else
#line 259
        StreamBufferFree(&g_screenManager->screens[g_screenManager->current].data);
#endif
#line 260
#if __SIZEOF_POINTER__ > 4
        {
            void *(*pushLoader64)(s32) = GUEST_GET_CB(g_screenManager->callback2, void *(*)(s32));
            if (pushLoader64 != 0) {
                void *handler = pushLoader64(index);
                ((GUEST_GET((GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary), Shared_MenuDefinition *))->loadedResource) =
                    (s32)n64c_callback_register((void (*)(void))handler);
            }
        }
#else
#line 260
        pushLoader = g_screenManager->callback2;
#line 261
        if (pushLoader != 0) {
#line 262
            (((Shared_MenuDefinition *)(g_screenManager->screens[g_screenManager->current].primary))->loadedResource) = pushLoader(index);
#line 263
        }
#endif
        g_screenManager->cacheCount = 0;
        if (g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
            pushLoadCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 266
            pushLoadCallback = g_screenManager->callback;
#endif
#line 267
            if (pushLoadCallback != 0) {
                savedPushLoadHandled = g_screenManager->handled;
                g_screenManager->handled = 0;
                pushLoadCallback(3590, 0, 0, 0);
                callback_status_5 = g_screenManager->handled;
                if (callback_status_5 == 1) {
                    g_screenManager->handled = savedPushLoadHandled;
                    goto after_e06;
                }
                g_screenManager->handled = savedPushLoadHandled;
            }
            DispatchCurrentScreenEvent(1, 3590, 0, 0, 0);
        }
after_e06:
        if (((ScreenManager *)g_screenManager)->current != -1) {
#if __SIZEOF_POINTER__ > 4
            pushReadyCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 282
            pushReadyCallback = g_screenManager->callback;
#endif
#line 283
            if (pushReadyCallback != 0) {
                savedPushReadyHandled = g_screenManager->handled;
                g_screenManager->handled = 0;
                pushReadyCallback(3591, 0, 0, 0);
                callback_status = g_screenManager->handled;
                if (callback_status == 1) {
                    g_screenManager->handled = savedPushReadyHandled;
                    goto block_78;
                }
                g_screenManager->handled = savedPushReadyHandled;
            }
            DispatchCurrentScreenEvent(1, 3591, 0, 0, 0);
        }
        goto block_78;
    }
    if (g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
        pushBeginCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 299
        pushBeginCallback = g_screenManager->callback;
#endif
#line 300
        if (pushBeginCallback != 0) {
            savedPushBeginHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            pushBeginCallback(3585, 0, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedPushBeginHandled;
                goto after_e01;
            }
            g_screenManager->handled = savedPushBeginHandled;
        }
        SmSmngr_DispatchPrimaryScreenEvent(3585, 0, 0, 0);
    }
after_e01:
    Stream_DrainResourceWork();
    e03_arg_copy = index;
    if (g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
        pushOwnerCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 317
        pushOwnerCallback = g_screenManager->callback;
#endif
#line 318
        if (pushOwnerCallback != 0) {
            savedPushOwnerHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            pushOwnerCallback(3587, index, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedPushOwnerHandled;
                goto after_e03;
            }
            g_screenManager->handled = savedPushOwnerHandled;
        }
        SmSmngr_DispatchPrimaryScreenEvent(3587, e03_arg_copy, 0, 0);
    }
after_e03:
    releaseManager = g_screenManager;
    currentScreenIndex = releaseManager->current;
    releaseCursor = releaseManager->lowIndex;
    if (currentScreenIndex >= 0) {
        if (currentScreenIndex >= releaseCursor) {
            releaseIndex = releaseCursor;
            do {
                releaseCursor += 1;
#if __SIZEOF_POINTER__ > 4
                Node_ReleaseReferencedBuffer(GUEST_GET(releaseManager->screens, ScreenEntry *)[releaseIndex].owner);
#else
#line 340
                Node_ReleaseReferencedBuffer(releaseManager->screens[releaseIndex].owner);
#endif
#line 341
                releaseManager = g_screenManager;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_screenManager->screens, ScreenEntry *)[releaseIndex].primary, 0);
#else
#line 342
                g_screenManager->screens[releaseIndex].primary = 0;
#endif
#line 343
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_screenManager->screens, ScreenEntry *)[releaseIndex].focus, 0);
#else
#line 343
                g_screenManager->screens[releaseIndex].focus = 0;
#endif
#line 344
                releaseIndex += 1;
            } while (g_screenManager->current >= releaseCursor);
        }
        remainingHandlerCount = 63;
        handlerCursor = g_screenManager->handlers;
        do {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(handlerCursor->override_handler, 0);
#else
#line 350
            handlerCursor->override_handler = 0;
#endif
#line 351
            remainingHandlerCount -= 1;
            handlerCursor++;
        } while (remainingHandlerCount >= 0);

        releaseManager = g_screenManager;
    }
    releaseManager->lowIndex = releaseManager->current;
    g_screenManager->focus = GetMenuScreenOwner();
    g_screenManager->current = (s32) (g_screenManager->current + 1);
    replacementDefinition = Node_GetScreenData(index);
#if __SIZEOF_POINTER__ > 4
    replacedScreenEntry = ((void *)&GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current]);
#else
#line 361
    replacedScreenEntry = ((void *)&g_screenManager->screens[g_screenManager->current]);
#endif
#line 362
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(replacedScreenEntry->primary, replacementDefinition);
#else
#line 362
    replacedScreenEntry->primary = replacementDefinition;
#endif
#line 363
    replacedScreenEntry->owner = index;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(replacedScreenEntry->focus, GUEST_GET(replacementDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 364
    replacedScreenEntry->focus = replacementDefinition->defaultFocus;
#endif
#line 365
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_screenDefaultFocus, GUEST_GET(replacementDefinition->defaultFocus, Shared_MenuDefinition *));
#else
#line 365
    g_screenDefaultFocus = replacementDefinition->defaultFocus;
#endif
    g_screenManager->lowIndex = (s32) g_screenManager->current;
#if __SIZEOF_POINTER__ > 4
    currentDefinition = replacementDefinition;
    {
        void *(*replaceLoader64)(s32) = GUEST_GET_CB(g_screenManager->callback2, void *(*)(s32));
        if (replaceLoader64 != 0) {
            void *handler = replaceLoader64(index);
            ((GUEST_GET((GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary), Shared_MenuDefinition *))->loadedResource) =
                (s32)n64c_callback_register((void (*)(void))handler);
        }
    }
#else
#line 367
    replaceLoader = g_screenManager->callback2;
#line 368
    currentDefinition = replacementDefinition;
    if (replaceLoader != 0) {
#line 370
        (((Shared_MenuDefinition *)(g_screenManager->screens[g_screenManager->current].primary))->loadedResource) = replaceLoader(index);
#line 371
    }
#endif
    g_screenManager->cacheCount = 0;
    if (g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
        replaceLoadCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 374
        replaceLoadCallback = g_screenManager->callback;
#endif
#line 375
        if (replaceLoadCallback != 0) {
            savedReplaceLoadHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            replaceLoadCallback(3590, 0, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedReplaceLoadHandled;
                goto after_e06_second;
            }
            g_screenManager->handled = savedReplaceLoadHandled;
        }
        DispatchCurrentScreenEvent(1, 3590, 0, 0, 0);
    }
after_e06_second:
    if (((ScreenManager *)g_screenManager)->current != -1) {
#if __SIZEOF_POINTER__ > 4
        replaceReadyCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 390
        replaceReadyCallback = g_screenManager->callback;
#endif
#line 391
        if (replaceReadyCallback != 0) {
            savedReplaceReadyHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            replaceReadyCallback(3591, 0, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedReplaceReadyHandled;
                goto after_e07_second;
            }
            g_screenManager->handled = savedReplaceReadyHandled;
        }
        DispatchCurrentScreenEvent(1, 3591, 0, 0, 0);
    }
after_e07_second:
    if (GetMenuScreenOwner() != index) {
        g_screenManager->cacheCount = 0;
        return;
    }
block_78:
    transition_state = &g_screenManager->screenChangePending;
    *transition_state = 1;
    while (refreshFocus != 0) {
        refreshFocus = 0;
#if __SIZEOF_POINTER__ > 4
        priorDefaultFocus = GUEST_GET(g_screenDefaultFocus, Shared_MenuDefinition *);
#else
#line 414
        priorDefaultFocus = g_screenDefaultFocus;
#endif
#if __SIZEOF_POINTER__ > 4
        updatedFocus = GUEST_GET(currentDefinition->defaultFocus, Shared_MenuDefinition *);
#else
#line 415
        updatedFocus = currentDefinition->defaultFocus;
#endif
        if (priorDefaultFocus != updatedFocus) {

            manager = g_screenManager;
            previousScreenIndex = manager->current;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(manager->screens, ScreenEntry *)[previousScreenIndex].focus, updatedFocus);
#else
#line 420
            manager->screens[previousScreenIndex].focus = updatedFocus;
#endif
#line 421
        }
    }
#if __SIZEOF_POINTER__ > 4
    finalFocus = GUEST_GET(GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].focus, Shared_MenuDefinition *);
#else
#line 423
    finalFocus = g_screenManager->screens[g_screenManager->current].focus;
#endif
#line 424
#if __SIZEOF_POINTER__ > 4
    if ((finalFocus != 0) && ((newFocusOwner = finalFocus->ownerId, (Node_IsValidScreenIndex((s32) newFocusOwner) == 0)) || (newFocusOwner == GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].owner)) && ((focus_index_final = g_screenManager->current), (newFocusOwner != g_screenManager->focus)) && ((currentOrInvalidIndex = -1), (focus_index_final != currentOrInvalidIndex))) {
#else
#line 424
    if ((finalFocus != 0) && ((newFocusOwner = finalFocus->ownerId, (Node_IsValidScreenIndex((s32) newFocusOwner) == 0)) || (newFocusOwner == g_screenManager->screens[g_screenManager->current].owner)) && ((focus_index_final = g_screenManager->current), (newFocusOwner != g_screenManager->focus)) && ((currentOrInvalidIndex = -1), (focus_index_final != currentOrInvalidIndex))) {
#endif
#line 425
#if __SIZEOF_POINTER__ > 4
        focusEnterCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 425
        focusEnterCallback = g_screenManager->callback;
#endif
#line 426
        if (focusEnterCallback != 0) {
            savedFocusEnterHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            focusEnterCallback(15, 0, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedFocusEnterHandled;
                goto after_focus;
            }
            g_screenManager->handled = savedFocusEnterHandled;
        }
#if __SIZEOF_POINTER__ > 4
        if (newFocusOwner == ((GUEST_GET((GUEST_GET(g_screenManager->screens, ScreenEntry *)[g_screenManager->current].primary), Shared_MenuDefinition *))->ownerId)) {
#else
#line 437
        if (newFocusOwner == (((Shared_MenuDefinition *)(g_screenManager->screens[g_screenManager->current].primary))->ownerId)) {
#endif
#line 438
            SmSmngr_DispatchPrimaryScreenEvent(15, 0, 0, 0);
        } else {
            DispatchElementEvent(newFocusOwner, 15, 0, 0, 0);
        }
    }
after_focus:
    if (g_screenManager->current != -1) {
#if __SIZEOF_POINTER__ > 4
        switchCompleteCallback = GUEST_GET_CB(g_screenManager->callback, s32 (*)(s32,  s32,  s32,  s32));
#else
#line 445
        switchCompleteCallback = g_screenManager->callback;
#endif
#line 446
        if (switchCompleteCallback != 0) {
            savedSwitchCompleteHandled = g_screenManager->handled;
            g_screenManager->handled = 0;
            switchCompleteCallback(3592, 0, 0, 0);
            callback_status = g_screenManager->handled;
            if (callback_status == 1) {
                g_screenManager->handled = savedSwitchCompleteHandled;
                goto after_e08;
            }
            g_screenManager->handled = savedSwitchCompleteHandled;
        }
        argument = (s32)(N64Eng_GetTimeSeconds() * 1000.0);
        DispatchCurrentScreenEvent(1, 3592, argument - g_screenManager->frames, argument, 0);
    }
after_e08:
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_UI_SMOS_SM_XLATE_SM_XLATE_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_UI_SMOS_SM_XLATE_SM_XLATE_C.H"
#endif
#endif
/* end of guest layout checks */
