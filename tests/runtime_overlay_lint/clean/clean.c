/* Clean fixture: a runtime owner read by name and a wire record with pads and asserts. */
#include <stddef.h>
#include <stdint.h>

typedef struct FixtureOwner {
    void *model;
    int health;
    float position[3];
} FixtureOwner;

struct FixtureWire {
    uint32_t modelOffset;
    uint8_t pad4[4];
    uint16_t count;
    uint8_t reserved[2];
};
_Static_assert(sizeof(struct FixtureWire) == 12, "FixtureWire size");
_Static_assert(offsetof(struct FixtureWire, count) == 8, "FixtureWire count");

static const char *fixture_text(const uint8_t *bytes)
{
    return (const char *)(bytes + 8);
}

typedef uint32_t u32;
extern uint32_t g_fixtureCounter;
extern uint32_t g_fixtureStamp;

/* A wrap around stamp age and a counter compare are value casts, not addresses. */
int fixture_stamp_old(uint32_t now)
{
    return (u32)(now - g_fixtureStamp) > 5U || (u32)g_fixtureCounter >= 5U;
}

int fixture_health(const FixtureOwner *owner)
{
    return owner->health + (fixture_text((const uint8_t *)"name") != NULL);
}
