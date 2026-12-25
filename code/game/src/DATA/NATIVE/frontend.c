#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RECORDRECAT1C.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"

s32 g_controllerSnapshotProfileValues[4];
struct PakRecord g_controllerPakChannelRecords[4];
int g_controllerPakChannelStates[4];
int g_controllerPakChannelStatuses[4];

float g_matchResult5027TextEu = 0.00350000011f;
float g_matchResult5011TextEu = 12.0f;
_Alignas(8) unsigned char g_menuModelPreviewLighting[24] = {
    150, 150, 150, 0, 150, 150, 150, 0,
    200, 200, 200, 0, 200, 200, 200, 0,
    0, 0, 50, 0, 0, 0, 0, 0,
};
struct TextEntry g_focusUnlockEntries[] = {
    {513, (void *)&(const char *){"ACHIEVEMENT ON PROVING GROUNDS"}},
    {514, (void *)&(const char *){"ACHIEVEMENT ON BASIC TRAINING"}},
    {515, (void *)&(const char *){"ACHIEVEMENT ON CROSSROADS"}},
    {516, (void *)&(const char *){"ACHIEVEMENT ON GRIM RETREAT"}},
    {517, (void *)&(const char *){"ACHIEVEMENT ON CATHEDRAL"}},
    {518, (void *)&(const char *){"ACHIEVEMENT ON FALLOUT"}},
    {519, (void *)&(const char *){"ACHIEVEMENT ON BOXED SET"}},
    {520, (void *)&(const char *){"ACHIEVEMENT ON DIRE STRAIGHT"}},
    {521, (void *)&(const char *){"ACHIEVEMENT ON PREY"}},
    {522, (void *)&(const char *){"ACHIEVEMENT ON WAREHOUSE"}},
    {523, (void *)&(const char *){"ACHIEVEMENT ON WATER TEMPLE"}},
    {524, (void *)&(const char *){"ACHIEVEMENT ON BOMB SHELTER"}},
    {525, (void *)&(const char *){"ACHIEVEMENT ON TEMPERED"}},
    {526, (void *)&(const char *){"ACHIEVEMENT ON EARTH TEMPLE"}},
    {527, (void *)&(const char *){"ACHIEVEMENT ON FIRE TEMPLE"}},
    {528, (void *)&(const char *){"ACHIEVEMENT ON MYSTIC"}},
    {529, (void *)&(const char *){"ACHIEVEMENT ON BOTTLENECK"}},
    {530, (void *)&(const char *){"ACHIEVEMENT ON TIGHTROPE"}},
    {531, (void *)&(const char *){"ACHIEVEMENT ON THE PIT"}},
    {532, (void *)&(const char *){"ACHIEVEMENT ON LEAP OF FAITH"}},
    {533, (void *)&(const char *){"ACHIEVEMENT ON WICKED DANCE"}},
    {534, (void *)&(const char *){"ACHIEVEMENT ON BUNKER"}},
    {535, (void *)&(const char *){"ACHIEVEMENT ON AMPHITHEATER"}},
    {536, (void *)&(const char *){"ACHIEVEMENT ON FIRE WALKER"}},
    {537, (void *)&(const char *){"ACHIEVEMENT ON CRYPTS"}},
    {538, (void *)&(const char *){"ACHIEVEMENT ON BREAKDOWN"}},
    {539, (void *)&(const char *){"ACHIEVEMENT ON RETALIATION"}},
    {540, (void *)&(const char *){"ACHIEVEMENT ON HOPELESS"}},
    {541, (void *)&(const char *){"ACHIEVEMENT ON MATRIX"}},
    {542, (void *)&(const char *){"ACHIEVEMENT ON FATHOM"}},
    {543, (void *)&(const char *){"ACHIEVEMENT ON THE PEDESTAL"}},
    {544, (void *)&(const char *){"ACHIEVEMENT ON DEFCON 5"}},
    {545, (void *)&(const char *){"ACHIEVEMENT ON SPIRIT TEMPLE"}},
    {546, (void *)&(const char *){"ACHIEVEMENT ON STRONGHOLD"}},
    {547, (void *)&(const char *){"ACHIEVEMENT ON COURTYARD"}},
    {548, (void *)&(const char *){"ACHIEVEMENT ON STARLIGHT"}},
    {549, (void *)&(const char *){"ATTAINED 15 FRAGS IN 5 MINUTES"}},
    {550, (void *)&(const char *){"ATTAINED 25 FRAGS IN 10 MINUTES"}},
    {551, (void *)&(const char *){"NOT GETTING ANY FRAGS"}},
    {552, (void *)&(const char *){"KILLING YOURSELF 5 TIMES"}},
    {553, (void *)&(const char *){"COMING IN LAST"}},
    {554, (void *)&(const char *){"TOTAL FRAG AWARD"}},
    {555, (void *)&(const char *){"TOTAL BEING KILLED AWARD"}},
    {556, (void *)&(const char *){"SNIPING 10 PEOPLE IN A ROUND"}},
    {557, (void *)&(const char *){"NOT BEING KILLED IN A ROUND"}},
    {558, (void *)&(const char *){"DEFEATED BASTILLE"}},
    {559, (void *)&(const char *){"DEFEATED SYRA"}},
    {560, (void *)&(const char *){"DEFEATED SYMBIONT"}},
    {561, (void *)&(const char *){"DEFEATED TAL SET"}},
    {562, (void *)&(const char *){"BEATING THE COOPERATIVE SCENARIO"}},
};
RequestDrawPair g_joinRequestDrawPairs[] = {
    {99, 46},
    {98, 47},
    {97, 41},
    {95, 42},
    {96, 48},
};
void * g_resultsRankTexts[] = {
    (void *)&(const char *){"EASY"},
    (void *)&(const char *){"MEDIUM"},
    (void *)&(const char *){"HARD"},
};
struct CharacterScreenCell g_characterSelectionMenuOptionCells[4][9] = {
    {{196, 0}, {195, 0}, {194, 0}, {134, 0}, {126, 0}, {169, 0}, {148, 0}, {150, 0}, {152, 0}},
    {{168, 0}, {167, 0}, {166, 0}, {141, 0}, {124, 0}, {199, 0}, {179, 0}, {181, 0}, {183, 0}},
    {{185, 0}, {186, 0}, {187, 0}, {140, 0}, {125, 0}, {170, 0}, {156, 0}, {155, 0}, {154, 0}},
    {{158, 0}, {159, 0}, {157, 0}, {3591, 0}, {7, 66}, {3008, 0}, {3592, 0}, {7, 65}, {63288, 0}},
};
struct StateFlags g_equipmentPanelWidgetIds[4][19] = {
    {{209, 0}, {306, 0}, {234, 0}, {235, 0}, {236, 0}, {237, 0}, {238, 0}, {239, 0}, {290, 0}, {289, 0}, {288, 0}, {287, 0}, {286, 0}, {222, 0}, {224, 0}, {226, 0}, {228, 0}, {230, 0}, {232, 0}},
    {{247, 0}, {307, 0}, {273, 0}, {274, 0}, {275, 0}, {276, 0}, {277, 0}, {278, 0}, {296, 0}, {297, 0}, {298, 0}, {299, 0}, {300, 0}, {251, 0}, {253, 0}, {255, 0}, {257, 0}, {259, 0}, {261, 0}},
    {{207, 0}, {308, 0}, {240, 0}, {241, 0}, {242, 0}, {243, 0}, {244, 0}, {245, 0}, {305, 0}, {304, 0}, {303, 0}, {302, 0}, {301, 0}, {211, 0}, {213, 0}, {215, 0}, {217, 0}, {219, 0}, {221, 0}},
    {{249, 0}, {309, 0}, {279, 0}, {280, 0}, {281, 0}, {282, 0}, {283, 0}, {284, 0}, {291, 0}, {292, 0}, {293, 0}, {294, 0}, {295, 0}, {262, 0}, {264, 0}, {266, 0}, {268, 0}, {270, 0}, {272, 0}},
};
struct StateFlags g_equipmentOptionWidgetIds[4][19] = {
    {{234, 0}, {235, 0}, {236, 0}, {237, 0}, {238, 0}, {239, 0}, {290, 0}, {289, 0}, {288, 0}, {287, 0}, {286, 0}, {222, 0}, {224, 0}, {226, 0}, {228, 0}, {230, 0}, {232, 0}, {247, 0}, {307, 0}},
    {{273, 0}, {274, 0}, {275, 0}, {276, 0}, {277, 0}, {278, 0}, {296, 0}, {297, 0}, {298, 0}, {299, 0}, {300, 0}, {251, 0}, {253, 0}, {255, 0}, {257, 0}, {259, 0}, {261, 0}, {207, 0}, {308, 0}},
    {{240, 0}, {241, 0}, {242, 0}, {243, 0}, {244, 0}, {245, 0}, {305, 0}, {304, 0}, {303, 0}, {302, 0}, {301, 0}, {211, 0}, {213, 0}, {215, 0}, {217, 0}, {219, 0}, {221, 0}, {249, 0}, {309, 0}},
    {{279, 0}, {280, 0}, {281, 0}, {282, 0}, {283, 0}, {284, 0}, {291, 0}, {292, 0}, {293, 0}, {294, 0}, {295, 0}, {262, 0}, {264, 0}, {266, 0}, {268, 0}, {270, 0}, {272, 0}, {152, 0}, {5015, 0}},
};
struct ResourceBank g_scenarioResultRowWidgetIds[] = {
    {{574, 0, 610, 0, 577, 0, 582, 0, 586, 0, 590, 0, 594, 0, 598, 0, 602, 0, 603, 0}},
    {{575, 0, 611, 0, 579, 0, 583, 0, 587, 0, 591, 0, 595, 0, 599, 0, 604, 0, 605, 0}},
    {{576, 0, 612, 0, 580, 0, 584, 0, 588, 0, 592, 0, 596, 0, 600, 0, 606, 0, 607, 0}},
    {{578, 0, 613, 0, 581, 0, 585, 0, 589, 0, 593, 0, 597, 0, 601, 0, 608, 0, 609, 0}},
};
#include "COMMON/RESULTSOPTIONSSCREEN.H"
struct ResultsOptionEntry g_trialCatalogueStages[36] = {
    {422, 2, 0, {1, -1, 2, -1}},
    {344, 2, 1, {-1, 2, -1, 0}},
    {343, 2, 2, {1, 3, 4, 0}},
    {345, 2, 3, {-1, -1, 4, 2}},
    {412, 3, 4, {5, 29, 13, 2}},
    {347, 2, 5, {-1, 13, 6, 4}},
    {354, 1, 6, {-1, 14, 7, 5}},
    {351, 0, 7, {-1, 9, 8, 6}},
    {352, 3, 8, {-1, 9, -1, 7}},
    {419, 3, 9, {15, 27, -1, 14}},
    {353, 3, 10, {9, 28, 27, 11}},
    {355, 2, 11, {14, 28, 10, 12}},
    {356, 2, 12, {13, 28, 11, 4}},
    {349, 3, 13, {6, 11, 14, 4}},
    {350, 2, 14, {7, 10, 9, 13}},
    {424, 1, 15, {-1, 9, 16, -1}},
    {361, 0, 16, {-1, 17, 19, 15}},
    {365, 2, 17, {16, -1, 18, 15}},
    {364, 2, 18, {19, -1, 20, 17}},
    {362, 2, 19, {-1, 18, 20, 16}},
    {363, 3, 20, {-1, 22, 21, 19}},
    {379, 1, 21, {20, 22, -1, -1}},
    {431, 3, 22, {20, 23, -1, -1}},
    {397, 0, 23, {24, -1, 22, 26}},
    {434, 2, 24, {22, 23, -1, 25}},
    {377, 3, 25, {-1, 23, 24, 27}},
    {396, 1, 26, {25, -1, 23, 27}},
    {394, 2, 27, {9, 31, 25, 10}},
    {359, 3, 28, {11, 31, 27, -1}},
    {423, 1, 29, {4, 30, 31, -1}},
    {358, 3, 30, {29, -1, 31, -1}},
    {357, 3, 31, {28, -1, 32, 30}},
    {401, 3, 32, {-1, -1, 33, 31}},
    {402, 0, 33, {-1, -1, 34, 32}},
    {403, 1, 34, {-1, -1, 35, 33}},
    {414, 3, 35, {-1, -1, -1, 34}},
};
