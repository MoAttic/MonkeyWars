/* L2 fixture: a wire record holds a native pointer and asserts no size. */
struct FixtureWirePointer {
    unsigned int count;
    void *table;
};
