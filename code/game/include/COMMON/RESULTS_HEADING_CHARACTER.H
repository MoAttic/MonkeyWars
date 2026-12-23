#ifndef COMMON_RESULTS_HEADING_CHARACTER_H
#define COMMON_RESULTS_HEADING_CHARACTER_H

/* One character row of the results heading table: the name list, then its layout parameter bytes. */
struct ResultsHeadingCharacter {
    void *name;
    unsigned char parameters[108];
};

#endif
