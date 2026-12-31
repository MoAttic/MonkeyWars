/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_nav_file.h"

#include <stdio.h>

#include "PORT/RUNNER_MATCH.H"
#include "assets/pack_additive.h"
#include "level/level_build.h"
#include "qcommon/com_format.h"

MoTechNavMesh *Sv_NavFileLoad(MoTechVfs *vfs) {
    const int level = Runner_LevelInPlay();
    const Pack_Arena *arena = level < 0 ? nullptr : Pack_ArenaByLevel((uint32_t)level);
    if (!arena)
        return nullptr;
    char path[PACK_DIR_BYTES + 32];
    void *nav = nullptr, *collision = nullptr;
    size_t nav_size = 0, collision_size = 0;
    Com_Text(path, sizeof path, "%s/navmesh.bin", arena->directory);
    int status = motech_vfs_read(vfs, path, &nav, &nav_size);
    Com_Text(path, sizeof path, "%s/collision.bin", arena->directory);
    if (status == MOTECH_OK)
        status = motech_vfs_read(vfs, path, &collision, &collision_size);
    const MoTechNavSource source = {nav, nav_size, collision, collision_size};
    MoTechNavMesh *mesh = nullptr;
    if (status == MOTECH_OK)
        status = motech_nav_load(&source, &mesh);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "server: the navmesh of %s was refused: %s\n", arena->name,
                      motech_status_name(status));
    motech_vfs_free(nav);
    motech_vfs_free(collision);
    return mesh;
}

MoTechVec3 Sv_NavMetres(CVector3 at) {
    float metres[3];
    Level_ToMetres((const float[3]){at.x, at.y, at.z}, metres);
    return motech_vec3(metres[0], metres[1], metres[2]);
}

int Sv_NavPolygon(const MoTechNavMesh *mesh, MoTechVec3 at) {
    const MoTechNavSnap query = {at, {0.3F, 3.0F, 1.0F}, MOTECH_NAV_ANY_AREA};
    MoTechNavPoint on;
    return mesh && motech_nav_snap(mesh, &query, &on) == MOTECH_OK ? on.poly : -1;
}
