/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Enhanced Menus colour grade: one small table of values and the colour maths that reads it. The display-list
 * boundary (n64c_dl) applies it to the colours of menu draws only, when the options ask for it. A mod can ship another
 * table of the same shape. Nothing here touches guest memory. */
#ifndef MENU_GRADE_H
#define MENU_GRADE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* All values are in thousandths so the table holds no floats. Saturation and contrast 1000 keep the colour. The grade
 * reads only a colour's own saturation and value: it never decides what a colour is from its hue. */
typedef struct {
    int saturation;       /* multiplies HSV saturation */
    int contrast;         /* multiplies the distance of HSV value from 500 */
    int lift;             /* added to HSV value after contrast */
} MenuGrade;
/* The grade On uses. */
const MenuGrade *menu_grade_default(void);
/* Grade one colour. rgb holds 8-bit red, green, blue and is rewritten. */
void menu_grade_rgb(const MenuGrade *grade, uint8_t rgb[3]);
/* 0xRRGGBBAA, alpha kept. */
uint32_t menu_grade_rgba(const MenuGrade *grade, uint32_t rgba);
/* RGBA5551 as a host halfword (red in bits 11-15, alpha in bit 0), alpha kept. */
uint16_t menu_grade_5551(const MenuGrade *grade, uint16_t texel);
#ifdef __cplusplus
}
#endif
#endif
