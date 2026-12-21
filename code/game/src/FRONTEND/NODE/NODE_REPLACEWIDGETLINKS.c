#include "COMMON/NODERECAT2A8.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "stddef.h"
#include "TYPES.H"

MenuWidget *Node_FindWidgetByResourceId(void *root, s32 identifier) {
    MenuWidget *node = root;
    u16 id = identifier;
    MenuWidget *found = 0;

    while (node != 0 && found == 0) {
        if (node->resource == id) {
            found = node;
        }
        if (found == 0 && ((uintptr_t)(node->child))!= 0) {
#line 17
            found = Node_FindWidgetByResourceId(((void *)(node->child)), id);
#line 18
        }
        node = ((MenuWidget *)(node->sibling));
#line 20
    }
    return found;
}

/* Searches the sibling list starting at node, descending depth first into each node's child list, for the first node whose next sibling carries the given id, and returns that predecessor or null. Adapted from Node_FindWidgetByResourceId with the id test moved from the node to its next sibling and the id taken as an int narrowed to unsigned short at each use, the recursive call reading a copy of it taken after the result is cleared. */



struct Tree *Node_FindWidgetPredecessor(struct Tree *node, s32 id) {
    s32 childId;
    struct Tree *found = 0;

    childId = id;
    while (node != 0 && found == 0) {
        if (((uintptr_t)(node->next))!= 0 && ((struct WidgetPointHitView *)(node->next))->id == (u16)id) {
#line 35
            found = node;
        }
        if (found == 0 && ((uintptr_t)(node->child))!= 0) {
#line 38
            found = Node_FindWidgetPredecessor(((struct Tree *)(node->child)), (u16)childId);
#line 39
        }
        node = ((struct Tree *)(node->next));
#line 41
    }
    return found;
}

/* Recursively replaces a node reference throughout a linked hierarchy and copies the old node links into its replacement. */
void Node_ReplaceWidgetLinks(NodeFrontendReplaceWidgetLinks *node, NodeFrontendReplaceWidgetLinks *parent, NodeFrontendReplaceWidgetLinks *oldWidget, NodeFrontendReplaceWidgetLinks *newWidget) {
    NodeFrontendReplaceWidgetLinks *nextSibling;
    NodeFrontendReplaceWidgetLinks *firstChild;
    if (node != NULL) {
        nextSibling = ((NodeFrontendReplaceWidgetLinks *)(node->nextSibling));
#line 51
        if (nextSibling != NULL) {
            Node_ReplaceWidgetLinks(nextSibling,parent,oldWidget,newWidget);
        }
        firstChild = ((NodeFrontendReplaceWidgetLinks *)(node->firstChild));
#line 55
        if (firstChild != NULL) {
            Node_ReplaceWidgetLinks(firstChild, node, oldWidget, newWidget);
        }
        if (((NodeFrontendReplaceWidgetLinks *)(node->parent))== oldWidget) {
#line 59
            ((node->parent) = (newWidget));
#line 60
        }
        if (((NodeFrontendReplaceWidgetLinks *)(node->nextSibling))== oldWidget) {
#line 62
            ((node->nextSibling) = (newWidget));
#line 63
        }
        if (((NodeFrontendReplaceWidgetLinks *)(node->firstChild))== oldWidget) {
#line 65
            ((node->firstChild) = (newWidget));
#line 66
        }
        if (node == oldWidget) {
            ((newWidget->parent) = (((NodeFrontendReplaceWidgetLinks *)(node->parent))));
#line 69
            ((newWidget->nextSibling) = (((NodeFrontendReplaceWidgetLinks *)(node->nextSibling))));
#line 70
            ((newWidget->firstChild) = (((NodeFrontendReplaceWidgetLinks *)(node->firstChild))));
#line 71
        }
    }
}
