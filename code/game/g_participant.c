/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/g_participant.h"

#include "COMMON/VECTOR4F.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PLAYER_COMMAND.H"

#include <motech/participant.h>
#include <motech/status.h>
#include <stdint.h>

static_assert(G_PARTICIPANTS_MAX <= MOTECH_PARTICIPANT_MAX, "every seat of a match is a participant");

static MoTechParticipants *s_set; /* nullptr outside a match */
static SharedPlayer *s_players[G_PARTICIPANTS_MAX];
static MoTechMoveCmd s_commands[MOTECH_PARTICIPANT_MAX];

static void need(int status, const char *what, unsigned id) {
    if (status != MOTECH_OK)
        G_Fatal("participant %u: %s: %s", id, what, motech_status_name(status));
}

static MoTechParticipant record_of(MoTechParticipantId id, uint8_t localSeat, const MoTechController *controller) {
    return (MoTechParticipant){
        .id = id,
        .controller = (uint8_t)controller->kind,
        .peer = controller->kind == MOTECH_CONTROLLER_REPLAY_DEMO ? MOTECH_PEER_SLOT_NONE : 0,
        .seat = localSeat,
    };
}

void G_ParticipantsClose(void) {
    motech_participants_destroy(s_set);
    s_set = nullptr;
    for (unsigned id = 0; id < G_PARTICIPANTS_MAX; ++id)
        s_players[id] = nullptr;
    __builtin_memset(s_commands, 0, sizeof s_commands);
}

void G_ParticipantsOpen(void) {
    G_ParticipantsClose();
    s_set = motech_participants_create();
    if (s_set == nullptr)
        G_Fatal("no memory is left for the participants of a match");
}

void G_ParticipantSeat(SharedPlayer *player, const GParticipantSeat *seat, const MoTechController *controller) {
    if (seat->id >= G_PARTICIPANTS_MAX)
        G_Fatal("participant %u: a match has %d seats", seat->id, (int)G_PARTICIPANTS_MAX);
    if (seat->side != G_SIDE_CHALLENGER && seat->side != G_SIDE_OPPONENT)
        G_Fatal("participant %u: %u is no side", seat->id, seat->side);
    if (seat->skill > G_SKILL_MAX || seat->respawnFrames < 0)
        G_Fatal("participant %u: skill %u or respawn time %d is out of range", seat->id, seat->skill, seat->respawnFrames);
    for (unsigned id = 0; id < G_PARTICIPANTS_MAX; ++id) {
        if (s_players[id] == player)
            G_Fatal("participant %u: its player is participant %u already", seat->id, id);
    }

    const MoTechParticipant record = record_of(seat->id, seat->localSeat, controller);
    need(motech_participants_add(s_set, &record, controller), "the seat is refused", seat->id);
    s_players[seat->id] = player;
    player->participant = seat->id;
    player->side = seat->side;
    player->skill = seat->skill;
    player->respawnFrames = seat->respawnFrames;
    player->profile = seat->profile;
}

void G_ParticipantSwap(MoTechParticipantId id, uint8_t localSeat, const MoTechController *controller, uint64_t tick) {
    const MoTechParticipant record = record_of(id, localSeat, controller);
    need(motech_participants_swap(s_set, &record, controller, tick), "the new controller is refused", id);
}

void G_ParticipantsFill(uint64_t tick) {
    uint64_t repeated = 0;
    const int status = motech_participants_fill(s_set, tick, s_commands, &repeated);
    if (status != MOTECH_OK)
        G_Fatal("tick %llu has no commands: %s", (unsigned long long)tick, motech_status_name(status));
}

void G_ParticipantApply(SharedPlayer *player) {
    if (G_ParticipantPlayer(player->participant) != player)
        G_Fatal("a player without a seat has no command");
    Player_CommandApply(player, &s_commands[player->participant]);
}

SharedPlayer *G_ParticipantPlayer(MoTechParticipantId id) {
    return id < G_PARTICIPANTS_MAX ? s_players[id] : nullptr;
}
