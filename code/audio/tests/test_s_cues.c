/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the cue table parser for data/audio/cues.json.
 */
#include <string.h>

#include "audio/s_cues.h"
#include "check.h"
#include "motech/status.h"

/**
 * Parses a literal and returns the status.
 *
 * @param text The document.
 * @param table Receives the table.
 * @param why Receives the problem text.
 * @return The parse status.
 */
static int parse(const char *text, S_CueTable *table, char *why)
{
    return S_CuesParse(text, strlen(text), table, why, 160);
}

/**
 * Runs the cue table checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    char why[160];
    S_CueTable table;

    /* rows come back sorted and findable */
    CHECK(parse("{\"cues\":[{\"id\":9,\"path\":\"audio/sfx/b.wav\",\"gain\":0.5,\"loop\":true},"
                "{\"id\":3,\"path\":\"audio/sfx/a.wav\",\"gain\":1,\"loop\":false}],"
                "\"tracks\":[{\"id\":2,\"path\":\"audio/music/t.mid\",\"gain\":0.75,\"loop\":true}]}",
                &table, why) == MOTECH_OK);
    CHECK(table.cue_count == 2 && table.track_count == 1);
    CHECK(table.cues[0].id == 3 && table.cues[1].id == 9);
    const S_Cue *nine = S_CuesCue(&table, 9);
    CHECK(nine && strcmp(nine->path, "audio/sfx/b.wav") == 0 && nine->loop && nine->gain == 0.5f);
    CHECK(S_CuesCue(&table, 4) == nullptr);
    CHECK(S_CuesCue(&table, 2) == nullptr);
    const S_Cue *track = S_CuesTrack(&table, 2);
    CHECK(track && strcmp(track->path, "audio/music/t.mid") == 0 && track->gain == 0.75f);
    CHECK(S_CuesTrack(&table, 3) == nullptr);
    S_CuesFree(&table);
    CHECK(table.cues == nullptr && table.tracks == nullptr);

    /* empty arrays are a valid pack */
    CHECK(parse("{\"cues\":[],\"tracks\":[]}", &table, why) == MOTECH_OK);
    CHECK(table.cue_count == 0 && S_CuesCue(&table, 0) == nullptr);
    S_CuesFree(&table);

    /* every fault is fatal and named */
    CHECK(parse("not json", &table, why) == MOTECH_ERR_FORMAT);
    CHECK(parse("[]", &table, why) == MOTECH_ERR_FORMAT);
    CHECK(parse("{\"cues\":[]}", &table, why) == MOTECH_ERR_FORMAT && strstr(why, "tracks"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "path"));
    CHECK(parse("{\"cues\":[{\"id\":-1,\"path\":\"a\",\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
              MOTECH_ERR_FORMAT &&
          strstr(why, "id"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"a\",\"gain\":-1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
              MOTECH_ERR_FORMAT &&
          strstr(why, "gain"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"a\",\"gain\":1}],\"tracks\":[]}", &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "loop"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"\",\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
          MOTECH_ERR_FORMAT);
    CHECK(parse("{\"cues\":[],\"tracks\":[{\"id\":5,\"path\":\"a\",\"gain\":1,\"loop\":false},"
                "{\"id\":5,\"path\":\"b\",\"gain\":1,\"loop\":false}]}",
                &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "twice"));
    CHECK(table.cues == nullptr && table.tracks == nullptr);

    CHECK(S_CuesParse(nullptr, 0, &table, why, sizeof why) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse("{}", 2, nullptr, why, sizeof why) == MOTECH_ERR_INVALID);
    return 0;
}
