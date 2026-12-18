/* Frozen output of the removed RSP command-list interpreter for the synthetic bank in test_mixer_adpcm.c.
 * expected: frames 0 and 1 from silence. wrap: frame 1 decoded from the loop state 100..115. */
static const int16_t vector_expected[32] = {
    4, -4, 28, -29, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    4095, -3585, 28671, -29185, -513, -513, -513, -513, -97, -97, -97, -97, -97, -97, -97, -97,
};
static const int16_t vector_wrap[16] = {
    4117, -3563, 28693, -29163, -491, -491, -491, -491, -93, -93, -93, -93, -93, -93, -93, -93,
};
