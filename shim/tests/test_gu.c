/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../core/n64c_gu.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"gu:%d: %s\n",__LINE__,#x); exit(1); } } while (0)
static void gameplay_fov_tests(void)
{
    struct GuestProjection {
        u32 before;
        f32 fovy;
        f32 matrix[4][4];
        u16 norm;
        u32 packed[16], after;
    } old, enhanced;
    const f32 zoom[] = {0.0f, 0.35f, 1.0f};
    for (unsigned i = 0; i < sizeof zoom / sizeof zoom[0]; ++i) {
        memset(&old, 0xA5, sizeof old);
        old.fovy = 73.25f - 70.0f * zoom[i];
        memcpy(&enhanced, &old, sizeof enhanced);
        CHECK(!n64c_gu_gameplay_fovy(zoom[i], 3.0f, &enhanced.fovy));
        CHECK(memcmp(&old, &enhanced, sizeof old) == 0);
        guPerspectiveF(old.matrix, &old.norm, old.fovy, 1.333333f, 16.0f, 7168.0f, 1.0f - zoom[i] * 0.95f);
        guPerspectiveF(enhanced.matrix, &enhanced.norm, enhanced.fovy, 1.333333f, 16.0f, 7168.0f, 1.0f - zoom[i] * 0.95f);
        guMtxF2L(old.matrix, old.packed);
        guMtxF2L(enhanced.matrix, enhanced.packed);
        CHECK(memcmp(&old, &enhanced, sizeof old) == 0);
    }

    n64c_gu_set_fov(110);
    f32 fovy = 73.25f;
    CHECK(n64c_gu_gameplay_fovy(0.0f, 3.0f, &fovy) && fovy == 110.0f);
    CHECK(n64c_gu_gameplay_fovy(0.5f, 3.0f, &fovy) && fovy == 56.5f);
    CHECK(n64c_gu_gameplay_fovy(1.0f, 3.0f, &fovy) && fovy == 3.0f);
    /* Per-player FOVs are independent across ports 0..3 with P1 fallback for out-of-range indices. */
    n64c_gu_set_player_fov(0, 90);
    n64c_gu_set_player_fov(1, 0);
    n64c_gu_set_player_fov(2, 105);
    n64c_gu_set_player_fov(3, 75);
    CHECK(n64c_gu_gameplay_fovy_for(0, 0.0f, 3.0f, &fovy) && fovy == 90.0f);
    CHECK(!n64c_gu_gameplay_fovy_for(1, 0.0f, 3.0f, &fovy));
    CHECK(n64c_gu_gameplay_fovy_for(2, 0.0f, 3.0f, &fovy) && fovy == 105.0f);
    CHECK(n64c_gu_gameplay_fovy_for(3, 0.0f, 3.0f, &fovy) && fovy == 75.0f);
    CHECK(n64c_gu_gameplay_fovy_for(-1, 0.0f, 3.0f, &fovy) && fovy == 90.0f);
    CHECK(n64c_gu_gameplay_fovy_for(4, 0.0f, 3.0f, &fovy) && fovy == 90.0f);
    n64c_gu_set_fov(110);
    const f32 neutral = 3.58075f;
    f32 vertical = neutral;
    f32 horizontal = neutral * 1.333333f;
    CHECK(fabsf(n64c_gu_apply_camera_fov(110.0f, neutral, &vertical, &horizontal) - 110.0f) < 0.001f);
    CHECK(vertical >= neutral && horizontal >= neutral * 1.333333f);

    vertical = neutral / 0.9f;
    horizontal = neutral * 1.333333f / 0.8f;
    CHECK(n64c_gu_apply_camera_fov(110.0f, neutral, &vertical, &horizontal) > 110.0f);
    CHECK(fabsf(horizontal / vertical - 1.333333f * 0.9f / 0.8f) < 0.0001f);

    vertical = neutral / 1.8f;
    horizontal = neutral * 1.333333f;
    CHECK(n64c_gu_apply_camera_fov(110.0f, neutral, &vertical, &horizontal) < 110.0f);

    vertical = neutral;
    horizontal = neutral * 1.333333f;
    CHECK(fabsf(n64c_gu_apply_camera_fov(60.0f, neutral, &vertical, &horizontal) - 60.0f) < 0.001f);
    CHECK(vertical == neutral && horizontal == neutral * 1.333333f);
    guPerspectiveF(old.matrix, &old.norm, 47.5f, 1.0f, 16.0f, 7168.0f, 1.0f);
    n64c_gu_set_fov(0);
    guPerspectiveF(enhanced.matrix, &enhanced.norm, 47.5f, 1.0f, 16.0f, 7168.0f, 1.0f);
    CHECK(memcmp(old.matrix, enhanced.matrix, sizeof old.matrix) == 0 && old.norm == enhanced.norm);
}

static void viewmodel_fov_tests(void)
{
    const int settings[] = {0, 75, 90, 100, 110};
    const f32 aspects[] = {1.333333f, 0.6666667f, 2.666666f};
    const f32 zoom_steps[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    const f32 scope_fov = 3.0f;

    for (unsigned a = 0; a < sizeof aspects / sizeof aspects[0]; ++a) {
        f32 previous_weapon_fov = 180.0f;
        f32 previous_world_fov = 180.0f;
        for (unsigned z = 0; z < sizeof zoom_steps / sizeof zoom_steps[0]; ++z) {
            const f32 blend = zoom_steps[z];
            const f32 zoomed_angle = 75.0f + blend * (scope_fov - 75.0f);
            const f32 neutral = tanf(zoomed_angle * 0x1.1df46ap-6f) * 1.2792794f / aspects[a];
            const f32 vertical = neutral / 1.2f; /* recoil */
            const f32 horizontal = neutral * aspects[a] / 0.85f; /* horizontal bob */
            const f32 aspect = horizontal / vertical;
            const f32 weapon_fovy = atanf(vertical) / 0x1.1df46ap-6f;
            const f32 scale = 1.0f - blend * 0.95f;
            CHECK(weapon_fovy < previous_weapon_fov);
            previous_weapon_fov = weapon_fovy;

            f32 original[4][4];
            u16 original_norm;
            guPerspectiveF(original, &original_norm, weapon_fovy, aspect, 16.0f, 7168.0f, scale);
            for (unsigned s = 0; s < sizeof settings / sizeof settings[0]; ++s) {
                n64c_gu_set_fov(settings[s]);
                f32 requested = weapon_fovy;
                f32 view_y = vertical, view_x = horizontal;
                f32 world_fovy = weapon_fovy;
                if (n64c_gu_gameplay_fovy(blend, scope_fov, &requested)) {
                    CHECK(settings[s] != 0);
                    world_fovy = n64c_gu_apply_camera_fov(requested, neutral, &view_y, &view_x);
                    if (blend == 1.0f) CHECK(requested == scope_fov);
                } else {
                    CHECK(settings[s] == 0 && requested == weapon_fovy);
                }
                if (settings[s] == 110) {
                    CHECK(world_fovy < previous_world_fov);
                    previous_world_fov = world_fovy;
                }

                f32 world[4][4], weapon[4][4];
                u16 world_norm, weapon_norm;
                guPerspectiveF(world, &world_norm, world_fovy, aspect, 16.0f, 7168.0f, scale);
                guPerspectiveF(weapon, &weapon_norm, weapon_fovy, aspect, 16.0f, 7168.0f, scale);
                CHECK(weapon_norm == original_norm && weapon_norm == world_norm);
                CHECK(memcmp(weapon, original, sizeof weapon) == 0);
                CHECK(memcmp(weapon[2], world[2], 2 * sizeof weapon[2]) == 0);

                /* The same lower-right weapon vertex projects closer to the
                 * centre under the wide world lens. Its depth stays equal. */
                const f32 vertex_x = 12.0f, vertex_y = -11.0f, vertex_z = -25.0f;
                const f32 clip_w = vertex_z * weapon[2][3];
                const f32 weapon_x = vertex_x * weapon[0][0] / clip_w;
                const f32 weapon_y = vertex_y * weapon[1][1] / clip_w;
                if (settings[s] == 0) CHECK(memcmp(weapon, world, sizeof weapon) == 0);
                if (blend == 0.0f && settings[s] >= 90) {
                    CHECK(weapon_x > vertex_x * world[0][0] / clip_w);
                    CHECK(weapon_y < vertex_y * world[1][1] / clip_w);
                }
            }
        }
    }
    n64c_gu_set_fov(0);
}

static void cull_widening_tests(void)
{
    CHECK(n64c_gu_cull_widening() == 1.0f);
    CHECK(n64c_gu_cull_heightening() == 1.0f);
    n64c_gu_set_cull_widening(16.0f / 9.0f / (4.0f / 3.0f));
    CHECK(fabsf(n64c_gu_cull_widening() - 4.0f / 3.0f) < 0.001f);
    n64c_gu_set_cull_widening(0.5f);
    CHECK(n64c_gu_cull_widening() == 1.0f);
    n64c_gu_set_cull_widening(100.0f);
    CHECK(n64c_gu_cull_widening() == 100.0f);
    for (unsigned width = 1080; width <= 5760; width += 17) {
        const float k = (float)width / 1440.f;
        n64c_gu_set_cull_widening(k);
        CHECK(n64c_gu_cull_widening() == fmaxf(1.f, k));
    }

    /* The window sets both from its own size: 4:3 is the cartridge's picture, wide windows widen (to the 5.33 of 64:9 and
     * 8K), tall and square ones heighten, and a zero size restores the cartridge's picture. */
    const struct { unsigned w, h; float kx, ky; } windows[] = {
        {1024, 768, 1.0f, 1.0f}, {1920, 1080, 4.0f / 3.0f, 1.0f}, {2560, 1080, 2560.0f / 1080.0f * 0.75f, 1.0f},
        {3840, 540, 64.0f / 9.0f * 0.75f, 1.0f}, {7680, 4320, 4.0f / 3.0f, 1.0f}, {1080, 1080, 1.0f, 4.0f / 3.0f},
        {720, 1280, 1.0f, (4.0f / 3.0f) / (720.0f / 1280.0f)},
    };
    for (unsigned i = 0; i < sizeof windows / sizeof windows[0]; ++i) {
        n64c_gu_set_cull_window(windows[i].w, windows[i].h);
        CHECK(fabsf(n64c_gu_cull_widening() - windows[i].kx) < 1e-4f);
        CHECK(fabsf(n64c_gu_cull_heightening() - windows[i].ky) < 1e-4f);
    }
    n64c_gu_set_cull_window(3840, 540);
    n64c_gu_set_cull_window(0, 540);
    CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() == 1.0f);
    n64c_gu_set_cull_window(3840, 540);
    n64c_gu_set_cull_window(3840, 0);
    CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() == 1.0f);
    n64c_gu_set_cull_window(0, 0);
    CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() == 1.0f);

    /* Portrait and square aspects expand vertical frustum culling (Vert+) while keeping widening at 1.0. */
    const unsigned aspects[][2] = {
        {720, 1280}, {540, 960}, {1080, 2400}, {1000, 1000},
        {1440, 1080}, {1920, 1080}, {2560, 1080}, {3840, 1080},
    };
    for (unsigned i = 0; i < sizeof aspects / sizeof aspects[0]; ++i) {
        const float aspect = (float)aspects[i][0] / (float)aspects[i][1];
        const float kx = fmaxf(1.0f, aspect / (4.0f / 3.0f));
        const float ky = fmaxf(1.0f, (4.0f / 3.0f) / aspect);
        n64c_gu_set_cull_widening(kx);
        n64c_gu_set_cull_heightening(ky);
        CHECK(fabsf(n64c_gu_cull_widening() - kx) < 1e-6f);
        CHECK(fabsf(n64c_gu_cull_heightening() - ky) < 1e-6f);
        if (aspects[i][0] * 3 < aspects[i][1] * 4)
            CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() > 1.0f);
        else if (aspects[i][0] * 3 > aspects[i][1] * 4)
            CHECK(n64c_gu_cull_widening() > 1.0f && n64c_gu_cull_heightening() == 1.0f);
        else
            CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() == 1.0f);
    }
    n64c_gu_set_cull_heightening(0.25f);
    CHECK(n64c_gu_cull_heightening() == 1.0f);
    n64c_gu_set_cull_widening(1.0f);
    n64c_gu_set_cull_heightening(1.0f);
    CHECK(n64c_gu_cull_widening() == 1.0f && n64c_gu_cull_heightening() == 1.0f);
}

int main(void)
{
    gameplay_fov_tests();
    viewmodel_fov_tests();
    cull_widening_tests();
    struct { u32 before; u32 matrix[16]; u32 after; } out;
    memset(&out,0xA5,sizeof out);
    guMtxIdent(out.matrix);
    CHECK(out.before==0xA5A5A5A5u && out.after==0xA5A5A5A5u);
    double matrix[4][4];
    for (unsigned row=0;row<4;row++)
        for (unsigned column=0;column<4;column++) {
            unsigned index=row*4+column, shift=index%2 ? 0 : 16;
            s16 integral=(s16)(out.matrix[index/2]>>shift);
            u16 fraction=(u16)(out.matrix[index/2+8]>>shift);
            matrix[row][column]=(double)integral+(double)fraction/65536.0;
            CHECK(matrix[row][column]==(row==column ? 1.0 : 0.0));
        }
    const double point[4]={-2.25,3.5,8.0,1.0};
    for (unsigned row=0;row<4;row++) {
        double transformed=0;
        for (unsigned column=0;column<4;column++) transformed+=matrix[row][column]*point[column];
        CHECK(transformed==point[row]);
    }

    /* Float identity and the 16.16 packing: 1.5 -> 0x0001.8000, -0.5 -> 0xFFFF.8000, truncation toward zero. */
    f32 mf[4][4];
    guMtxIdentF(mf);
    for (unsigned row=0;row<4;row++) for (unsigned column=0;column<4;column++) CHECK(mf[row][column]==(row==column ? 1.0f : 0.0f));
    mf[0][0]=1.5f; mf[0][1]=-0.5f; mf[3][3]=-0.00001f; mf[1][2]=2.99999f;
    u32 packed[16];
    guMtxF2L(mf,packed);
    CHECK(packed[0]==0x0001FFFFu && packed[8]==0x80008000u);
    CHECK(packed[7]==0x00000000u && packed[15]==0x00000000u); /* -0.00001 truncates to zero */
    CHECK(packed[3]==0x00020000u && packed[11]==0xFFFF0000u); /* mf[1][2]=2.99999 -> 2.99998; mf[1][3]=0 */
    f32 back[4][4];
    guMtxL2F(back,packed);
    CHECK(back[0][0]==1.5f && back[0][1]==-0.5f && back[1][1]==1.0f && back[3][3]==0.0f);
    CHECK(fabsf(back[1][2]-2.99998f)<0.00002f);
    guMtxIdentF(mf); mf[0][0]=3.0e9f; mf[0][1]=-3.0e9f;
    guMtxF2L(mf,packed);
    CHECK(packed[0]==0x7FFF8000u);
    /* Look-at from (0,0,5) at the origin, y up: identity rotation, translation -5 along z, look axis +z. */
    guLookAtF(mf,0,0,5,0,0,0,0,1,0);
    for (unsigned row=0;row<3;row++) for (unsigned column=0;column<3;column++) CHECK(fabsf(mf[row][column]-(row==column ? 1.0f : 0.0f))<1e-6f);
    CHECK(fabsf(mf[3][2]+5.0f)<1e-6f && mf[3][0]==0.0f && mf[3][1]==0.0f && mf[3][3]==1.0f && mf[0][3]==0.0f);
    /* Eye on +x looking back at the origin: look axis +x, right = -z. */
    guLookAtF(mf,4,0,0,0,0,0,0,1,0);
    CHECK(fabsf(mf[2][0]+1.0f)<1e-6f && fabsf(mf[0][2]-1.0f)<1e-6f && fabsf(mf[3][2]+4.0f)<1e-6f);
    u32 look[16],ref[16];
    guLookAt(look,0,0,5,0,0,0,0,1,0);
    guLookAtF(mf,0,0,5,0,0,0,0,1,0); guMtxF2L(mf,ref);
    CHECK(memcmp(look,ref,sizeof look)==0);
    /* Perspective, 90 degrees, square, near 1 far 3: cot 1, z terms -2 and -3, norm 65536*2/4. */
    u16 norm=0;
    guPerspectiveF(mf,&norm,90.0f,1.0f,1.0f,3.0f,1.0f);
    CHECK(fabsf(mf[0][0]-1.0f)<1e-5f && fabsf(mf[1][1]-1.0f)<1e-5f && mf[2][2]==-2.0f && mf[2][3]==-1.0f && mf[3][2]==-3.0f && mf[3][3]==0.0f);
    CHECK(norm==32768);
    guPerspectiveF(mf,&norm,60.0f,2.0f,0.5f,1.0f,2.0f);
    CHECK(fabsf(mf[0][0]-2.0f*1.7320508f/2.0f)<1e-5f && mf[2][3]==-2.0f && norm==0xFFFF);
    guPerspective(look,NULL,90.0f,1.0f,1.0f,3.0f,1.0f);
    guPerspectiveF(mf,NULL,90.0f,1.0f,1.0f,3.0f,1.0f); guMtxF2L(mf,ref);
    CHECK(memcmp(look,ref,sizeof look)==0);
    /* Boot camera input and output words from the cartridge's guPerspectiveF. */
    guPerspectiveF(mf,&norm,0x1.299604p+6f,0x1.555550p+0f,1.0f,3.0f,1.0f);
    CHECK(mf[0][0]==0x1.f9eefcp-1f && mf[1][1]==0x1.5149f8p+0f);
    /* libm wrappers: zero beyond 2^28 and for NaN, exact at the axes. */
    CHECK(n64c_sqrtf(9.0f)==3.0f && n64c_sinf(0.0f)==0.0f && n64c_cosf(0.0f)==1.0f);
    CHECK(fabsf(n64c_sinf(1.5707964f)-1.0f)<1e-6f && fabsf(n64c_cosf(3.1415927f)+1.0f)<1e-6f);
    CHECK(n64c_sinf(3.0e8f)==0.0f && n64c_cosf(-3.0e8f)==0.0f && n64c_sinf(NAN)==0.0f && n64c_cosf(INFINITY)==0.0f);
    /* Regression slice: AI player yaw words of pp-1p-match (player 0x8069C5F8, polls 2200..9850) and the cartridge's
     * sin and cos of them (us-rev1 0x802BC200 / 0x802BB630). The host libm is one bit off on most of these (sin of
     * 0x400F5B5A gives 0x3F48CAEF), and that bit steered the AI differently from poll 9738. */
    static const u32 slice[][3] = {
        {0x400F5B5Au,0x3F48CAF0u,0xBF1ECD7Bu}, {0x40186390u,0x3F3075A8u,0xBF39778Eu}, {0x40216BC6u,0x3F149E29u,0xBF507191u},
        {0x4025EFE1u,0x3F058D40u,0xBF5A6734u}, {0x403C846Au,0x3E476EA5u,0xBF7B1913u}, {0x4042635Bu,0x3DD52CECu,0xBF7E9C01u},
        {0x40458CA2u,0x3D60B146u,0xBF7F9D52u}, {0x4048EFB7u,0x3B008E84u,0xBF7FFFE0u},
    };
    for (unsigned i=0;i<sizeof slice/sizeof slice[0];i++) {
        f32 x,s,c; u32 sb,cb;
        memcpy(&x,&slice[i][0],4); s=n64c_sinf(x); c=n64c_cosf(x); memcpy(&sb,&s,4); memcpy(&cb,&c,4);
        CHECK(sb==slice[i][1] && cb==slice[i][2]);
        f32 nx=-x; s=n64c_sinf(nx); c=n64c_cosf(nx); memcpy(&sb,&s,4); memcpy(&cb,&c,4);
        CHECK(sb==(slice[i][1]^0x80000000u) && cb==slice[i][2]); /* odd and even */
    }
    /* Unit: the small-angle arm returns the argument below 2^-12 and the reduced arm starts at 1.5. */
    CHECK(n64c_sinf(1.0e-4f)==1.0e-4f && n64c_cosf(0.0f)==1.0f);
    /* Signed-preserving float-to-u32 conversion used by bone matrix packing and lighting on arm64 (avoids fcvtzu clamping). */
    CHECK(n64c_f32_to_u32(0.0f)==0u && n64c_f32_to_u32(-0.0f)==0u && n64c_f32_to_u32(-0.5f)==0u);
    CHECK(n64c_f32_to_u32(-1.0f)==0xFFFFFFFFu && n64c_f32_to_u32(-120.0f)==0xFFFFFF88u);
    CHECK(n64c_f32_to_u32(-65536.0f)==0xFFFF0000u && n64c_f32_to_u32(-98304.0f)==0xFFFE8000u);
    CHECK(n64c_f32_to_u32(-32768.0f)==0xFFFF8000u && n64c_f32_to_u32(65536.0f)==0x00010000u);
    CHECK(n64c_f32_to_u32(-2147483648.0f)==0x80000000u && n64c_f32_to_u32(-1e20f)==0x80000000u);
    CHECK(n64c_f32_to_u32(2147483648.0f)==0x80000000u && n64c_f32_to_u32(4294967296.0f)==0xFFFFFFFFu);
    CHECK(n64c_f32_to_u32(NAN)==0x7FFFFFFFu && n64c_f32_to_u32(-INFINITY)==0x80000000u && n64c_f32_to_u32(INFINITY)==0xFFFFFFFFu);
    puts("gu: packed identity preserves all basis axes and a homogeneous point");
    return 0;
}
