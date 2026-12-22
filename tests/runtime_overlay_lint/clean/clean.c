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

int fixture_health(const FixtureOwner *owner)
{
    return owner->health + (fixture_text((const uint8_t *)"name") != NULL);
}
