#include <math.h>
#include "include_asm.h"
#include "TYPES.H"
#include "ANIM/MEASUREDRECAT8V3.H"
#include "COMMON/MEASURED_STORAGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OUTPUT.H"
#include "ANIM/RAY180.H"
#include "stddef.h"


/* Returns the distance from point p to the segment from a to b: the offset of p from a is reduced by
 * its projection onto the segment direction, clamped to the segment ends, before taking the length. */





f32 CCollision_DistanceToSegment(CVector3 *a, CVector3 *b, CVector3 *p) {
    /* Double: the products of two finite floats overflow a float. */
    const double dirX = (double)b->x - a->x, dirY = (double)b->y - a->y, dirZ = (double)b->z - a->z;
    double x = (double)p->x - a->x, y = (double)p->y - a->y, z = (double)p->z - a->z;
    const double along = dirX * x + dirY * y + dirZ * z;

    if (!(along < 0.0)) {
        const double len = dirX * dirX + dirY * dirY + dirZ * dirZ;
        const double share = len <= along ? 1.0 : along / len;
        x -= dirX * share;
        y -= dirY * share;
        z -= dirZ * share;
    }
    return (f32)sqrt(x * x + y * y + z * z);
}

#if defined(VERSION_US)
unsigned int k_CcollisionDistancetosegmentEncodedWords[1] = {
    0x49546172,
};
#endif
