#ifndef DATA_GAME_TEXT_H
#define DATA_GAME_TEXT_H
/* A text of the cartridge's data segment, for a table at file scope. The segment was writable and its records name a text
   through a plain pointer, so the text is an array of its own there and no constant that the pointer would have to disown. */
#define GAME_TEXT(words) ((char[]){words})
#endif
