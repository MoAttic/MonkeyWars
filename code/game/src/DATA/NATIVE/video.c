#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NODERECAT2A8.H"

FrontendVideoDimensions g_frontendRegionVideoModes[2][5] = {
    {
        {284, 222, {97, 62, -127, -89, 1}},
        {480, 360, {29, 18, -41, -32, 0}},
        {480, 240, {27, 14, -45, -30, 0}},
        {380, 200, {60, 30, -85, -50, 1}},
        {0, 0, {0, 0, 0, 0, 0}},
    },
    {
        {284, 222, {97, 62, -127, -89, 1}},
        {480, 360, {25, 55, -47, -60, 0}},
        {480, 240, {26, 30, -45, -50, 0}},
        {0, 0, {0, 0, 0, 0, 0}},
        {0, 0, {0, 0, 0, 0, 0}},
    },
};
RecGobjinstSampleBoneTranslation g_frontendVideoModeRenderConfigs[] = {
    {1, 1, 1, 1, 1},
    {0, 0, 0, 1, 0},
    {0, 0, 0, 1, 0},
};
