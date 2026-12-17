#ifndef PORT_MENU_WIDGET_KINDS_H
#define PORT_MENU_WIDGET_KINDS_H
/* The element kinds of the screen manager that the native pointer addresses. The cartridge registers a handler for each
 * of these numbers (SmSmngr_RegisterElementHandlers), and the pointer in the screen manager and in the menu names them
 * from here. */
enum MenuWidgetKind {
    MENU_KIND_FADE = 2912,
    MENU_KIND_SLIDER = 2915,
    MENU_KIND_LIST = 2916,
    MENU_KIND_NUMERIC = 2917
};
#endif
