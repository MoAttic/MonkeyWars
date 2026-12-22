/* L4 fixture: a member read through an offset view of a union. */
struct FixtureOwnerUnion {
    union {
        struct {
            int health;
        } view5E4_0;
    } views5E4;
};

int fixture_health(struct FixtureOwnerUnion *owner)
{
    return owner->views5E4.view5E4_0.health;
}
