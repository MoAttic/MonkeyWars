#ifndef COMMON_RECORDRECAT1C_H
#define COMMON_RECORDRECAT1C_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Body;
struct Character;
struct Controls;
struct Model;
struct Mount;
struct Record;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;

struct DialogPlayerState;
struct RenderBufferResources;




struct RenderBufferResources;

struct RenderBufferResources;



struct DialogPlayerState;


struct DialogPlayerState;

struct PakRecord;
struct PakRecord {
    u8 present;
    char pad[7];
};


struct PakRecord;
typedef struct PakRecord PakRecord;

extern int Note_AllocateRenderBuffers(struct RenderBufferResources * record);
#if defined(__has_include)
#endif
#endif
