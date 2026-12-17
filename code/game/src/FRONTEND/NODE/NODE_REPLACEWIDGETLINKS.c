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
#if __SIZEOF_POINTER__ > 4
        if (found == 0 && GUEST_GET_WORD(node->child)!= 0) {
#else
#line 16
        if (found == 0 && node->child != 0) {
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
            found = Node_FindWidgetByResourceId(GUEST_GET(node->child, void *), id);
#else
#line 17
            found = Node_FindWidgetByResourceId(node->child, id);
#endif
#line 18
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->sibling, MenuWidget *);
#else
#line 19
        node = node->sibling;
#endif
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
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->next)!= 0 && GUEST_GET(node->next, struct WidgetPointHitView *)->id == (u16)id) {
#else
#line 34
        if (node->next != 0 && node->next->id == (u16)id) {
#endif
#line 35
            found = node;
        }
#if __SIZEOF_POINTER__ > 4
        if (found == 0 && GUEST_GET_WORD(node->child)!= 0) {
#else
#line 37
        if (found == 0 && node->child != 0) {
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
            found = Node_FindWidgetPredecessor(GUEST_GET(node->child, struct Tree *), (u16)childId);
#else
#line 38
            found = Node_FindWidgetPredecessor(node->child, (u16)childId);
#endif
#line 39
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, struct Tree *);
#else
#line 40
        node = node->next;
#endif
#line 41
    }
    return found;
}

/* Recursively replaces a node reference throughout a linked hierarchy and copies the old node links into its replacement. */
void Node_ReplaceWidgetLinks(NodeFrontendReplaceWidgetLinks *node, NodeFrontendReplaceWidgetLinks *parent, NodeFrontendReplaceWidgetLinks *oldWidget, NodeFrontendReplaceWidgetLinks *newWidget) {
    NodeFrontendReplaceWidgetLinks *nextSibling;
    NodeFrontendReplaceWidgetLinks *firstChild;
    if (node != NULL) {
#if __SIZEOF_POINTER__ > 4
        nextSibling = GUEST_GET(node->nextSibling, NodeFrontendReplaceWidgetLinks *);
#else
#line 50
        nextSibling = node->nextSibling;
#endif
#line 51
        if (nextSibling != NULL) {
            Node_ReplaceWidgetLinks(nextSibling,parent,oldWidget,newWidget);
        }
#if __SIZEOF_POINTER__ > 4
        firstChild = GUEST_GET(node->firstChild, NodeFrontendReplaceWidgetLinks *);
#else
#line 54
        firstChild = node->firstChild;
#endif
#line 55
        if (firstChild != NULL) {
            Node_ReplaceWidgetLinks(firstChild, node, oldWidget, newWidget);
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(node->parent, NodeFrontendReplaceWidgetLinks *)== oldWidget) {
#else
#line 58
        if (node->parent == oldWidget) {
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->parent, newWidget);
#else
#line 59
            node->parent = newWidget;
#endif
#line 60
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(node->nextSibling, NodeFrontendReplaceWidgetLinks *)== oldWidget) {
#else
#line 61
        if (node->nextSibling == oldWidget) {
#endif
#line 62
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->nextSibling, newWidget);
#else
#line 62
            node->nextSibling = newWidget;
#endif
#line 63
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(node->firstChild, NodeFrontendReplaceWidgetLinks *)== oldWidget) {
#else
#line 64
        if (node->firstChild == oldWidget) {
#endif
#line 65
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->firstChild, newWidget);
#else
#line 65
            node->firstChild = newWidget;
#endif
#line 66
        }
        if (node == oldWidget) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(newWidget->parent, GUEST_GET(node->parent, NodeFrontendReplaceWidgetLinks *));
#else
#line 68
            newWidget->parent = (NodeFrontendReplaceWidgetLinks *) node->parent;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(newWidget->nextSibling, GUEST_GET(node->nextSibling, NodeFrontendReplaceWidgetLinks *));
#else
#line 69
            newWidget->nextSibling = (NodeFrontendReplaceWidgetLinks *) node->nextSibling;
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(newWidget->firstChild, GUEST_GET(node->firstChild, NodeFrontendReplaceWidgetLinks *));
#else
#line 70
            newWidget->firstChild = (NodeFrontendReplaceWidgetLinks *) node->firstChild;
#endif
#line 71
        }
    }
}
