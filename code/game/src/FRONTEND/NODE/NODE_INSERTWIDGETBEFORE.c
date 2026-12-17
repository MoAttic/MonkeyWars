#include "COMMON/WIDGETRECAT1A.H"
#include "TYPES.H"

/* Links a new node into a tree just before a given node, making it the parent's first child when the given node was, and otherwise attaching it after the predecessor that Node_FindWidgetPredecessor's search finds from the parent by the given node's id. Adapted from Node_FindWidgetPredecessor with the search body kept as a static inline helper and called after the new node's parent, next and child links are set. */



extern struct Tree *Node_FindWidgetPredecessor(struct Tree *node, s32 id);

static inline struct Tree *findPredecessor(struct Tree *node, s32 id) {
    s32 childId;
    struct Tree *found = 0;

    childId = id;
    while (node != 0 && found == 0) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->next)!= 0 && GUEST_GET(node->next, struct WidgetPointHitView *)->id == (u16)id) {
#else
#line 16
        if (node->next != 0 && node->next->id == (u16)id) {
#endif
#line 17
            found = node;
        }
#if __SIZEOF_POINTER__ > 4
        if (found == 0 && GUEST_GET_WORD(node->child)!= 0) {
#else
#line 19
        if (found == 0 && node->child != 0) {
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
            found = Node_FindWidgetPredecessor(GUEST_GET(node->child, struct Tree *), (u16)childId);
#else
#line 20
            found = Node_FindWidgetPredecessor(node->child, (u16)childId);
#endif
#line 21
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, struct Tree *);
#else
#line 22
        node = node->next;
#endif
#line 23
    }
    return found;
}

void Node_InsertWidgetBefore(struct Tree *node, struct Tree *added) {
    struct Tree *parent;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(added->next, node);
#else
#line 30
    added->next = node;
#endif
#line 31
    added->parent = node->parent;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(added->child, 0);
#else
#line 32
    added->child = 0;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    parent = GUEST_GET(node->parent, struct Tree *);
#else
#line 33
    parent = node->parent;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(parent->child, struct Tree *)== node) {
#else
#line 34
    if (parent->child == node) {
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(parent->child, added);
#else
#line 35
        parent->child = added;
#endif
#line 36
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(findPredecessor(parent, (u16)node->id)->next, added);
#else
#line 37
        findPredecessor(parent, (u16)node->id)->next = added;
#endif
#line 38
    }
}
