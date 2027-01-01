#ifndef PORT_GAME_AUDIO_H
#define PORT_GAME_AUDIO_H
/**
 * @module Game side audio calls over audio/s_events.h. Cues and music tracks are the numeric ids of data/audio/cues.json.
 * The module keeps the voice handles it hands out, so a gameplay owner can stop its own sounds.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/VECTOR3.H"

/**
 * Reads every cue sound and music bank into memory while a level loads, so no first play reads during the match. A failed
 * read is named in the host log. Without an audio device there is nothing to read.
 */
void G_SoundPreload(void);

/**
 * Plays a cue with no position.
 * @param cue Cue id. -1, the empty sound field of the game data, starts nothing here and in the placed calls.
 * @return The voice handle, 0 when the cue did not start.
 */
uint32_t G_SoundFlat(uint32_t cue);

/**
 * Plays a cue at a world position, owned by a gameplay object.
 * @param cue Cue id.
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @return The voice handle, 0 when the cue did not start.
 */
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner);

/**
 * Plays a cue at a world position with a gain.
 * @param cue Cue id.
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @param gain Linear gain.
 * @return The voice handle, 0 when the cue did not start.
 */
uint32_t G_SoundAtGain(uint32_t cue, CVector3 position, intptr_t owner, float gain);

/**
 * Plays a cue of a player's own weapon or voice. The seat that listens from that player hears it centered with no distance fade,
 * every other listener hears it at its world position.
 * @param cue Cue id.
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @param shooter The player whose sound it is, as the camera of its seat names it. It is never a particle, which
 * Particle_ShotShooter gives the player of. A sound of the world, with null here, and that of a player no seat listens
 * from are heard at their place.
 * @return The voice handle, 0 when the cue did not start.
 */
uint32_t G_SoundShot(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter);

/**
 * Plays a cue of a player's own weapon, as G_SoundShot does, with a gain.
 * @param cue Cue id.
 * @param position World position of the source.
 * @param owner Owner key for G_SoundStopOwner, -1 for none.
 * @param shooter The player whose weapon it is, null for a sound of the world.
 * @param gain Linear gain.
 * @return The voice handle, 0 when the cue did not start.
 */
uint32_t G_SoundShotGain(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter, float gain);

/**
 * Moves one placed voice to where its owner is now. The next placing of the tick pans it.
 * @param voice Handle from G_SoundAt. 0, a flat voice and a voice that ended are ignored.
 * @param position World position of the source.
 */
void G_SoundMove(uint32_t voice, CVector3 position);

/**
 * Stops one voice.
 * @param voice Handle from G_SoundFlat or G_SoundAt, 0 is ignored.
 */
void G_SoundStop(uint32_t voice);

/**
 * Stops every voice an owner started.
 * @param owner Owner key given to G_SoundAt.
 */
void G_SoundStopOwner(intptr_t owner);

/**
 * Stops every voice except those of one owner.
 * @param owner Owner key whose voices keep playing.
 */
void G_SoundStopExcept(intptr_t owner);

/**
 * Stops every voice this module started.
 */
void G_SoundStopAll(void);

/**
 * Tells whether a cue has a voice playing.
 * @param cue Cue id.
 * @return True while one voice of the cue is active.
 */
bool G_SoundPlaying(uint32_t cue);

/**
 * Tells whether one voice still plays the cue it was started with.
 * @param voice Handle from G_SoundFlat or G_SoundAt, 0 never plays.
 * @param cue Cue id.
 * @return True while that voice is active and plays the cue.
 */
bool G_SoundVoicePlays(uint32_t voice, uint32_t cue);

/**
 * Starts a music track once the one in force has faded out, or fades out to silence for track 0. The track in force plays
 * on. A song repeats when its own row says so, which the importer reads from the loop marks of the song, so a short stinger
 * plays once and then there is silence. While the Options of a paused match play, the track waits for them to close.
 * @param track Music track id, 0 for silence.
 */
void G_MusicPlay(uint32_t track);

/**
 * Stops the music at once, with no fade of its own, so the next track follows without it being heard again. Nothing comes
 * back after it: a running retaliation and the Options let go of the music.
 */
void G_MusicCut(void);

/**
 * Starts the arena music of a match, which repeats until the match ends. A track that does not start leaves the music in
 * force. Either way the retaliation of an earlier match gives nothing back.
 * @param track Music track id, never 0.
 * @return MOTECH_OK, also when the track waits for room in the mixer or no audio device opened, or the status S_MusicTrack
 * refused it with.
 */
int G_MusicArena(uint32_t track);

/** Brings the menu music back once the victory song has played to its end. Every tick calls it. Any other song ends in silence. */
void G_MusicStep(void);

/** Plays the menu music over the results of a finished round. A retaliation that still runs gives nothing back. */
void G_MusicRoundEnd(void);

/**
 * Plays the music of a Frag Tag retaliation and keeps the song in force for its end. A second retaliation before that end
 * keeps the song the first one saved. A silent match stays silent.
 */
void G_MusicRetaliation(void);

/** Gives the song back that the running retaliation saved, with its loop. Without one it changes nothing. */
void G_MusicRetaliationEnd(void);

/**
 * Puts the menu music in place of the song in force while the Options of a paused match stand, and that song back when they
 * close. Each change is a cut. A song the match asks for meanwhile is the one that comes back.
 * @param open True while the Options stand.
 */
void G_MusicOptions(bool open);

/**
 * Sets how much of every sound effect echoes, as the depth of the player in a marked surface does. The music keeps its level.
 * @param level 0 for no echo to 1 for the full echo of the cartridge, 40 of 127 steps, clamped.
 */
void G_EffectMix(float level);

#endif
