#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/SOURCE.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "COMMON/SHAREDCALLBACK5.H"

extern CNavData g_navigationGraph; /* the navigation graph header (NAVIGATION_GRAPH.H) */


extern void *Portal_GetGraphPoint(void *, s32);








void Nav_SelectFlaggedRoamingGoal(void *controller)
{
    s32 choices[32];
    s32 count;
    s32 result;
    s32 fill;

    result = 0;
    count = result;
    fill = -1;
    {
        s32 index = 31;
        do {
            choices[index] = fill;
            index--;
        } while (index >= 0);

        {
            s32 *table = (void *)&g_navigationGraph;
        index = 0;
        if (g_navigationGraph.m_nNavNodes > 0) {
            do {
                /* The pick is over the first 32 flagged nodes a level holds. */
                if (count < 32 &&
                    ((u32)navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(table, index)) & 0x800U) != 0U) {
                    choices[count] = index;
                    count++;
                }
                index++;
            } while (index < g_navigationGraph.m_nNavNodes);
        }
        }
    }

    if (count == 0) {
        s32 global_count = g_navigationGraph.m_nNavNodes;
        s32 *table = (void *)&g_navigationGraph;
        s32 tries = 0;
        s32 candidate;
        if (global_count >= 2) {
            candidate = ((AiController *)controller)->goal;
loop:
            if (tries < 10) {
                candidate = Graphu64_NextRandom() % g_navigationGraph.m_nNavNodes;
                if (((u32)navigation_point_flags((NavigationPoint *)Portal_GetGraphPoint(table, candidate)) & 0x400U) != 0U) {
                    candidate = ((AiController *)controller)->goal;
                }
                tries++;
                if (candidate != ((AiController *)controller)->goal) {
                    goto store_both;
                }
                goto loop;
            } else {
                ((AiController *)controller)->goal = candidate;
                goto store_c;
            }
        } else {
            candidate = 0; /* a level of one node has no node 1 */
        }
store_both:
        ((AiController *)controller)->goal = candidate;
store_c:
        ((AiController *)controller)->mode = candidate;
    } else {
        result = choices[Graphu64_NextRandom() % count];
    }

    ((AiController *)controller)->goal = result;
    ((AiController *)controller)->mode = result;
}
