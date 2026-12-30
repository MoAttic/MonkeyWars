#include "COMMON/GROUP.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TRACK_REQUESTTRACKBYKEY.H"
#include "COMMON/OBJRECAT4V6.H"
#include "PORT/CINEMA_MESSAGE_FIT.H"
#include "PORT/SHOWCASE.H"
#include "ENGINE/UNICOL/UNICOL/CCINEMA_DRAWMESSAGES.H"

void CCinema_DrawMessages(void)
{
  f32 messageScaleY;
  f32 screenScaleX;
  f32 messageLineAdvance;
  f32 followingMessageScale;
  f32 messageDrawScale;
  f32 resolutionScale;
  f32 messageScaleX;
  s32 messageIndex;
  s32 messageY;
  s32 firstMessageIndex;
  void *sequenceContext;
  const s32 alpha = G_ShowcaseTitleAlpha();
  if (alpha > 0 && (((Shared_MenuContext *)(g_cinemaSequenceState))->messageCount) > 0)
  {
    s32 messageLineHeight;
    s32 messageCenterX;
    messageLineHeight = 26;
    messageCenterX = g_hudReferenceViewportWidth / 2;
    OnScreen_SetupTextRendering();
    const CinemaMessageFit fit = Cinema_MessageFit(g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
    screenScaleX = fit.scale_x;
    messageScaleY = fit.scale_y;
    messageY = (s32) fit.first_y;
    if (fit.large)
    {
      resolutionScale = g_cinemaHighResolutionMessageScale;
      messageScaleX = screenScaleX * resolutionScale;
      messageScaleY *= resolutionScale;
    }
    else
    {
      resolutionScale = g_cinemaLowResolutionMessageScale;
      messageScaleX = screenScaleX * resolutionScale;
      messageScaleY *= resolutionScale;
    }
    firstMessageIndex = 0;
    OnScreen_SetTextScale(messageScaleX, messageScaleY);
    sequenceContext = ((Shared_MenuContext *)(g_cinemaSequenceState));
    messageIndex = firstMessageIndex;
    if ((((Shared_MenuContext *)(sequenceContext))->messageCount) > firstMessageIndex)
    {
      /* The count is never trusted past the slots the record holds. */
      const s32 slots = (s32)(sizeof(((Shared_MenuContext *)0)->messages) / sizeof(((Shared_MenuContext *)0)->messages[0]));
      messageDrawScale = g_cinemaFirstMessageScale;
      followingMessageScale = g_cinemaFollowingMessageScale;
      do
      {
        Onscrn_DrawText(((Shared_MenuContext *)sequenceContext)->messages[messageIndex], messageCenterX, messageY, alpha, 1, 1, messageDrawScale, messageDrawScale);
        messageLineAdvance = ((f32) messageLineHeight) * messageScaleY;
        screenScaleX = fit.scale_x;
        messageScaleY = fit.scale_y * followingMessageScale;
        messageY = (s32) (((f32) messageY) + messageLineAdvance);
        OnScreen_SetTextScale(screenScaleX * followingMessageScale, messageScaleY);
        messageIndex += 1;
      }
      while (messageIndex < slots && messageIndex < ((Shared_MenuContext *)(sequenceContext = ((Shared_MenuContext *)(g_cinemaSequenceState))))->messageCount);
    }
  }
}

s32 CCinema_RequestTrackWithCallbacks(s32 requestId, ContextCallback requestContextCallback, VoidCallback completionCallback) {
    s32 result;

    result = Track_RequestTrackByKey(requestId);
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->requestE0 == requestId) {
        ((((Shared_MenuContext *)(g_cinemaSequenceState))->callbackE4) = (void *)requestContextCallback);
#line 79
        ((((Shared_MenuContext *)(g_cinemaSequenceState))->callbackE8) = (void *)completionCallback);
#line 80
    } else {
        if (requestContextCallback != 0) {
            requestContextCallback(((Shared_MenuContext *)(g_cinemaSequenceState)));
        }
        if (completionCallback != 0) {
            completionCallback();
        }
    }
    return result;
}
