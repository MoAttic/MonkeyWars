/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gib_cast.c
 * @brief The gib sheets of the base characters, as declared data. fighter_unit_gib_cast_rom holds each against the mesh of the
 * cartridge: every part has skin, one closed cut and room in its bounds.
 */
#include "fighter/gib_cast.h"

#include <string.h>

#include "assets/builtin_art.h"

/* For each part its bounds, a point of its cut and the way of the cut, which has unit length once it is read. The torso has
 * bounds alone. The bodies of the cast come first. */
enum { ROW_RAPTOR = GIB_CAST_BODIES, ROW_ADON_MACHINE, ROW_SYRA_MACHINE, ROWS };
static const GibRegion BODIES[ROWS][GIB_PARTS] = {
    /* OBLIVION SPAWN */
    {{{-55.0f, -34.0f, -75.0f}, {107.0f, 159.0f, 41.0f}, {0}, {0}},
     {{-48.0f, 76.0f, -4.0f}, {49.0f, 159.0f, 63.0f}, {-5.0f, 119.0f, 21.0f}, {0.0f, 0.5f, 0.87f}},
     {{-142.0f, -67.0f, -65.0f}, {-32.0f, 159.0f, 31.0f}, {-52.0f, 90.0f, -21.0f}, {-0.98f, -0.17f, 0.0f}},
     {{31.0f, -139.0f, -59.0f}, {145.0f, 146.0f, 29.0f}, {70.0f, 85.0f, -14.0f}, {0.77f, -0.64f, 0.0f}},
     {{-111.0f, -245.0f, -63.0f}, {4.0f, -24.0f, 71.0f}, {-24.0f, -38.0f, 2.0f}, {-0.34f, -0.94f, 0.0f}},
     {{-5.0f, -245.0f, -63.0f}, {112.0f, -16.0f, 71.0f}, {20.0f, -31.0f, -5.0f}, {0.34f, -0.94f, 0.0f}}},
    /* TUROK */
    {{{-59.0f, -42.0f, -32.0f}, {47.0f, 117.0f, 48.0f}, {0}, {0}},
     {{-40.0f, 96.0f, -60.0f}, {40.0f, 190.0f, 60.0f}, {0.0f, 114.0f, 1.0f}, {0.0f, 0.98f, 0.17f}},
     {{-78.0f, -72.0f, -27.0f}, {-31.0f, 88.0f, 30.0f}, {-47.0f, 75.0f, -9.0f}, {-0.64f, -0.77f, 0.0f}},
     {{31.0f, -67.0f, -25.0f}, {81.0f, 99.0f, 53.0f}, {50.0f, 76.0f, 2.0f}, {0.77f, -0.64f, 0.0f}},
     {{-52.0f, -243.0f, -32.0f}, {5.0f, -34.0f, 47.0f}, {-17.0f, -44.0f, 12.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-5.0f, -244.0f, -34.0f}, {54.0f, -29.0f, 45.0f}, {15.0f, -40.0f, 6.0f}, {0.17f, -0.98f, 0.0f}}},
    /* ADON */
    {{{-48.0f, -36.0f, -35.0f}, {49.0f, 104.0f, 38.0f}, {0}, {0}},
     {{-26.0f, 89.0f, -36.0f}, {26.0f, 154.0f, 29.0f}, {0.0f, 98.0f, -12.0f}, {0.0f, 0.98f, 0.17f}},
     {{-73.0f, -72.0f, -33.0f}, {-25.0f, 86.0f, 19.0f}, {-39.0f, 70.0f, -13.0f}, {-0.64f, -0.77f, 0.0f}},
     {{27.0f, -67.0f, -33.0f}, {74.0f, 85.0f, 45.0f}, {42.0f, 70.0f, -13.0f}, {0.64f, -0.77f, 0.0f}},
     {{-42.0f, -243.0f, -30.0f}, {6.0f, -27.0f, 50.0f}, {-15.0f, -37.0f, -2.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-6.0f, -244.0f, -31.0f}, {43.0f, -26.0f, 50.0f}, {15.0f, -36.0f, -2.0f}, {0.17f, -0.98f, 0.0f}}},
    /* MANTID DRONE */
    {{{-66.0f, -40.0f, -55.0f}, {64.0f, 112.0f, 45.0f}, {0}, {0}},
     {{-37.0f, 80.0f, -27.0f}, {36.0f, 137.0f, 53.0f}, {0.0f, 99.0f, 1.0f}, {0.0f, 0.87f, 0.5f}},
     {{-84.0f, -68.0f, -41.0f}, {-29.0f, 72.0f, 22.0f}, {-54.0f, 52.0f, -12.0f}, {-0.77f, -0.64f, 0.0f}},
     {{17.0f, -63.0f, -41.0f}, {79.0f, 76.0f, 49.0f}, {47.0f, 56.0f, -7.0f}, {0.64f, -0.77f, 0.0f}},
     {{-61.0f, -245.0f, -43.0f}, {2.0f, -22.0f, 70.0f}, {-20.0f, -35.0f, -1.0f}, {-0.34f, -0.94f, 0.0f}},
     {{-2.0f, -245.0f, -43.0f}, {71.0f, -26.0f, 70.0f}, {19.0f, -36.0f, 0.0f}, {0.17f, -0.98f, 0.0f}}},
    /* CAMPAIGNER */
    {{{-53.0f, -52.0f, -36.0f}, {53.0f, 111.0f, 37.0f}, {0}, {0}},
     {{-36.0f, 99.0f, -30.0f}, {34.0f, 166.0f, 30.0f}, {0.0f, 110.0f, -5.0f}, {0.0f, 0.94f, 0.34f}},
     {{-82.0f, -72.0f, -35.0f}, {-32.0f, 105.0f, 22.0f}, {-46.0f, 81.0f, -4.0f}, {-0.87f, -0.5f, 0.0f}},
     {{29.0f, -67.0f, -34.0f}, {83.0f, 103.0f, 45.0f}, {50.0f, 80.0f, -11.0f}, {0.77f, -0.64f, 0.0f}},
     {{-48.0f, -243.0f, -33.0f}, {7.0f, -34.0f, 51.0f}, {-14.0f, -45.0f, 4.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-5.0f, -244.0f, -33.0f}, {50.0f, -30.0f, 51.0f}, {16.0f, -45.0f, 3.0f}, {0.34f, -0.94f, 0.0f}}},
    /* FIREBORN */
    {{{-85.0f, -231.0f, -228.0f}, {85.0f, 127.0f, 37.0f}, {0}, {0}},
     {{-32.0f, 60.0f, -17.0f}, {32.0f, 145.0f, 50.0f}, {0.0f, 100.0f, 9.0f}, {0.0f, 0.5f, 0.87f}},
     {{-95.0f, -77.0f, -49.0f}, {-27.0f, 86.0f, 5.0f}, {-58.0f, 58.0f, -22.0f}, {-0.64f, -0.77f, 0.0f}},
     {{26.0f, -82.0f, -48.0f}, {92.0f, 92.0f, 37.0f}, {56.0f, 54.0f, -18.0f}, {0.77f, -0.64f, 0.0f}},
     {{-72.0f, -247.0f, -80.0f}, {2.0f, -36.0f, 95.0f}, {-31.0f, -53.0f, -8.0f}, {-0.5f, -0.87f, 0.0f}},
     {{-2.0f, -247.0f, -80.0f}, {72.0f, -36.0f, 95.0f}, {31.0f, -53.0f, -8.0f}, {0.5f, -0.87f, 0.0f}}},
    /* MANTID SOLDIER */
    {{{-89.0f, -40.0f, -66.0f}, {89.0f, 156.0f, 45.0f}, {0}, {0}},
     {{-34.0f, 54.0f, 10.0f}, {33.0f, 119.0f, 73.0f}, {0.0f, 89.0f, 25.0f}, {0.0f, 0.5f, 0.87f}},
     {{-90.0f, -68.0f, -41.0f}, {-29.0f, 83.0f, 22.0f}, {-59.0f, 63.0f, -7.0f}, {-0.5f, -0.87f, 0.0f}},
     {{17.0f, -63.0f, -41.0f}, {89.0f, 75.0f, 49.0f}, {62.0f, 61.0f, -7.0f}, {0.34f, -0.94f, 0.0f}},
     {{-63.0f, -245.0f, -33.0f}, {3.0f, -26.0f, 61.0f}, {-19.0f, -36.0f, -2.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-2.0f, -245.0f, -33.0f}, {67.0f, -25.0f, 61.0f}, {20.0f, -36.0f, -2.0f}, {0.17f, -0.98f, 0.0f}}},
    /* LORD OF THE DEAD */
    {{{-53.0f, -64.0f, -131.0f}, {72.0f, 155.0f, 24.0f}, {0}, {0}},
     {{-40.0f, 74.0f, -40.0f}, {40.0f, 170.0f, 60.0f}, {0.0f, 110.0f, 4.0f}, {0.0f, 0.5f, 0.87f}},
     {{-83.0f, -91.0f, -50.0f}, {-29.0f, 84.0f, 4.0f}, {-51.0f, 57.0f, -28.0f}, {-0.64f, -0.77f, 0.0f}},
     {{29.0f, -115.0f, -50.0f}, {76.0f, 80.0f, 18.0f}, {54.0f, 59.0f, -26.0f}, {0.77f, -0.64f, 0.0f}},
     {{-60.0f, -261.0f, -60.0f}, {7.0f, -27.0f, 49.0f}, {-12.0f, -47.0f, -18.0f}, {-0.77f, -0.64f, 0.0f}},
     {{-5.0f, -261.0f, -60.0f}, {61.0f, -27.0f, 49.0f}, {13.0f, -46.0f, -16.0f}, {0.77f, -0.64f, 0.0f}}},
    /* ELITE GUARD */
    {{{-176.0f, -56.0f, -120.0f}, {176.0f, 178.0f, 44.0f}, {0}, {0}},
     {{-43.0f, 47.0f, -18.0f}, {45.0f, 172.0f, 76.0f}, {9.0f, 111.0f, 19.0f}, {0.0f, 0.5f, 0.87f}},
     {{-89.0f, -98.0f, -53.0f}, {-22.0f, 94.0f, 31.0f}, {-55.0f, 81.0f, -14.0f}, {-0.34f, -0.94f, 0.0f}},
     {{34.0f, -75.0f, -56.0f}, {99.0f, 99.0f, 55.0f}, {48.0f, 74.0f, -26.0f}, {0.87f, -0.5f, 0.0f}},
     {{-90.0f, -247.0f, -68.0f}, {9.0f, -46.0f, 88.0f}, {-23.0f, -52.0f, -20.0f}, {0.0f, -1.0f, 0.0f}},
     {{-8.0f, -248.0f, -73.0f}, {98.0f, -28.0f, 89.0f}, {21.0f, -46.0f, -19.0f}, {0.5f, -0.87f, 0.0f}}},
    /* GUARDIAN */
    {{{-78.0f, -29.0f, -82.0f}, {72.0f, 143.0f, 55.0f}, {0}, {0}},
     {{-56.0f, 80.0f, -27.0f}, {56.0f, 160.0f, 64.0f}, {1.0f, 117.0f, 9.0f}, {0.0f, 0.77f, 0.64f}},
     {{-93.0f, -137.0f, -65.0f}, {-23.0f, 94.0f, 32.0f}, {-51.0f, 75.0f, -22.0f}, {-0.5f, -0.87f, 0.0f}},
     {{36.0f, -113.0f, -57.0f}, {112.0f, 88.0f, 58.0f}, {61.0f, 74.0f, -18.0f}, {0.5f, -0.87f, 0.0f}},
     {{-78.0f, -245.0f, -66.0f}, {12.0f, -21.0f, 111.0f}, {-19.0f, -32.0f, -14.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-12.0f, -246.0f, -66.0f}, {79.0f, -21.0f, 111.0f}, {20.0f, -32.0f, -14.0f}, {0.17f, -0.98f, 0.0f}}},
    /* JUGGERNAUT */
    {{{-142.0f, -34.0f, -75.0f}, {153.0f, 193.0f, 47.0f}, {0}, {0}},
     {{-42.0f, 65.0f, 3.0f}, {44.0f, 146.0f, 74.0f}, {-2.0f, 113.0f, 25.0f}, {0.0f, 0.5f, 0.87f}},
     {{-174.0f, -67.0f, -62.0f}, {-32.0f, 155.0f, 29.0f}, {-64.0f, 83.0f, -16.0f}, {-0.87f, -0.5f, 0.0f}},
     {{39.0f, -147.0f, -59.0f}, {178.0f, 146.0f, 30.0f}, {70.0f, 85.0f, -14.0f}, {0.77f, -0.64f, 0.0f}},
     {{-112.0f, -244.0f, -78.0f}, {4.0f, -24.0f, 70.0f}, {-24.0f, -38.0f, 2.0f}, {-0.34f, -0.94f, 0.0f}},
     {{-5.0f, -244.0f, -78.0f}, {112.0f, -16.0f, 70.0f}, {20.0f, -31.0f, -5.0f}, {0.34f, -0.94f, 0.0f}}},
    /* BASTILLE */
    {{{-99.0f, -36.0f, -48.0f}, {116.0f, 149.0f, 44.0f}, {0}, {0}},
     {{-30.0f, 110.0f, -40.0f}, {30.0f, 170.0f, 50.0f}, {0.0f, 118.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
     {{-87.0f, -39.0f, -28.0f}, {-37.0f, 78.0f, 16.0f}, {-53.0f, 64.0f, -10.0f}, {-0.5f, -0.87f, 0.0f}},
     {{37.0f, -99.0f, -47.0f}, {126.0f, 93.0f, 56.0f}, {60.0f, 79.0f, -12.0f}, {0.5f, -0.87f, 0.0f}},
     {{-72.0f, -243.0f, -46.0f}, {6.0f, -22.0f, 67.0f}, {-17.0f, -32.0f, 8.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-5.0f, -244.0f, -47.0f}, {75.0f, -23.0f, 69.0f}, {19.0f, -32.0f, 5.0f}, {0.17f, -0.98f, 0.0f}}},
    /* SYRA */
    {{{-52.0f, -32.0f, -37.0f}, {54.0f, 107.0f, 37.0f}, {0}, {0}},
     {{-22.0f, 96.0f, -54.0f}, {22.0f, 166.0f, 28.0f}, {0.0f, 102.0f, -9.0f}, {0.0f, 1.0f, 0.0f}},
     {{-71.0f, -58.0f, -36.0f}, {-28.0f, 79.0f, 14.0f}, {-44.0f, 64.0f, -9.0f}, {-0.64f, -0.77f, 0.0f}},
     {{28.0f, -40.0f, -35.0f}, {71.0f, 81.0f, 38.0f}, {42.0f, 68.0f, -9.0f}, {0.5f, -0.87f, 0.0f}},
     {{-48.0f, -243.0f, -30.0f}, {6.0f, -14.0f, 56.0f}, {-15.0f, -25.0f, 0.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-7.0f, -243.0f, -29.0f}, {48.0f, -17.0f, 56.0f}, {16.0f, -28.0f, 4.0f}, {0.17f, -0.98f, 0.0f}}},
    /* SYMBIONT */
    {{{-149.0f, -117.0f, -107.0f}, {149.0f, 176.0f, 36.0f}, {0}, {0}},
     {{-35.0f, 111.0f, -39.0f}, {35.0f, 169.0f, 33.0f}, {0.0f, 127.0f, -13.0f}, {0.0f, 0.87f, 0.5f}},
     {{-88.0f, -55.0f, -40.0f}, {-37.0f, 93.0f, 31.0f}, {-55.0f, 76.0f, -12.0f}, {-0.5f, -0.87f, 0.0f}},
     {{22.0f, -62.0f, -40.0f}, {87.0f, 99.0f, 44.0f}, {54.0f, 78.0f, -12.0f}, {0.64f, -0.77f, 0.0f}},
     {{-65.0f, -243.0f, -42.0f}, {5.0f, -22.0f, 44.0f}, {-21.0f, -32.0f, 1.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-3.0f, -244.0f, -42.0f}, {70.0f, -21.0f, 44.0f}, {23.0f, -31.0f, 1.0f}, {0.17f, -0.98f, 0.0f}}},
    /* TAL SET */
    {{{-90.0f, -39.0f, -45.0f}, {89.0f, 134.0f, 60.0f}, {0}, {0}},
     {{-49.0f, 90.0f, -38.0f}, {49.0f, 178.0f, 53.0f}, {0.0f, 114.0f, 3.0f}, {0.0f, 0.87f, 0.5f}},
     {{-104.0f, -74.0f, -27.0f}, {-37.0f, 93.0f, 33.0f}, {-63.0f, 67.0f, 3.0f}, {-0.77f, -0.64f, 0.0f}},
     {{26.0f, -67.0f, -29.0f}, {98.0f, 91.0f, 56.0f}, {57.0f, 59.0f, 0.0f}, {0.77f, -0.64f, 0.0f}},
     {{-69.0f, -243.0f, -36.0f}, {7.0f, -25.0f, 59.0f}, {-19.0f, -36.0f, 21.0f}, {-0.17f, -0.98f, 0.0f}},
     {{-6.0f, -244.0f, -36.0f}, {68.0f, -21.0f, 59.0f}, {16.0f, -32.0f, 18.0f}, {0.17f, -0.98f, 0.0f}}},
    /* character 15, which no menu lists */
    {{{-118.0f, -97.0f, -130.0f}, {136.0f, 191.0f, 66.0f}, {0}, {0}},
     {{-120.0f, 60.0f, 0.0f}, {120.0f, 200.0f, 120.0f}, {0.0f, 115.0f, 50.6f}, {0.0f, 0.5f, 0.87f}},
     {{-231.0f, -196.0f, -97.0f}, {-59.0f, 117.0f, 46.0f}, {-97.0f, 90.0f, -42.0f}, {-0.5f, -0.87f, 0.0f}},
     {{120.0f, -220.0f, -120.0f}, {260.0f, 200.0f, 120.0f}, {134.0f, 100.0f, -20.0f}, {1.0f, 0.0f, 0.0f}},
     {{-101.0f, -250.0f, -99.0f}, {6.0f, -7.0f, 82.0f}, {-35.0f, -52.0f, -37.0f}, {-0.77f, -0.64f, 0.0f}},
     {{-5.0f, -252.0f, -87.0f}, {99.0f, -32.0f, 83.0f}, {36.0f, -65.0f, -23.0f}, {0.64f, -0.77f, 0.0f}}},
    /* RAPTOR */
    {{{-26.0f, -45.0f, -161.0f}, {26.0f, 51.0f, 86.0f}, {0}, {0}},
     {{-40.0f, 0.0f, 60.0f}, {40.0f, 90.0f, 160.0f}, {0.0f, 28.0f, 85.0f}, {0.0f, 0.4f, 0.92f}},
     {{-47.0f, -100.0f, 39.0f}, {-4.0f, -5.0f, 85.0f}, {-14.0f, -14.0f, 53.0f}, {-0.5f, -0.87f, 0.0f}},
     {{5.0f, -100.0f, 40.0f}, {46.0f, -5.0f, 84.0f}, {15.0f, -14.0f, 53.0f}, {0.5f, -0.87f, 0.0f}},
     {{-79.0f, -129.0f, -29.0f}, {-3.0f, -7.0f, 32.0f}, {-18.0f, -22.0f, 11.0f}, {-0.77f, -0.64f, 0.0f}},
     {{3.0f, -130.0f, -26.0f}, {78.0f, -7.0f, 33.0f}, {18.0f, -22.0f, 12.0f}, {0.77f, -0.64f, 0.0f}}},
    /* ADON of the German cartridge, a machine */
    {{{-49.0f, -24.0f, -25.0f}, {49.0f, 99.0f, 49.0f}, {0}, {0}},
     {{-31.0f, 87.0f, -28.0f}, {32.0f, 154.0f, 33.0f}, {1.1f, 93.5f, 14.2f}, {0.0f, 0.98f, 0.17f}},
     {{-121.0f, -85.0f, -43.0f}, {-30.0f, 104.0f, 51.0f}, {-41.8f, 85.9f, 8.5f}, {-0.98f, -0.17f, 0.0f}},
     {{30.0f, -85.0f, -39.0f}, {128.0f, 104.0f, 57.0f}, {41.7f, 85.7f, 8.1f}, {0.98f, -0.17f, 0.0f}},
     {{-89.0f, -251.0f, -44.0f}, {10.0f, -15.0f, 74.0f}, {-21.3f, -23.4f, 4.9f}, {-0.17f, -0.98f, 0.0f}},
     {{-10.0f, -252.0f, -44.0f}, {90.0f, -14.0f, 76.0f}, {21.6f, -24.0f, 4.2f}, {0.0f, -1.0f, 0.0f}}},
    /* SYRA of the German cartridge, a machine */
    {{{-55.0f, -16.0f, -40.0f}, {55.0f, 91.0f, 41.0f}, {0}, {0}},
     {{-64.0f, 54.0f, -82.0f}, {66.0f, 165.0f, 67.0f}, {-0.6f, 72.7f, -19.0f}, {0.0f, 0.98f, -0.17f}},
     {{-76.0f, -67.0f, -54.0f}, {-19.0f, 53.0f, 10.0f}, {-42.8f, 66.1f, -17.8f}, {-0.87f, -0.5f, 0.0f}},
     {{19.0f, -67.0f, -54.0f}, {76.0f, 53.0f, 17.0f}, {43.6f, 67.5f, -18.1f}, {0.87f, -0.5f, 0.0f}},
     {{-75.0f, -250.0f, -49.0f}, {7.0f, -85.0f, 61.0f}, {-25.5f, -29.3f, 7.2f}, {-0.34f, -0.94f, 0.0f}},
     {{-7.0f, -256.0f, -55.0f}, {72.0f, -85.0f, 60.0f}, {28.3f, -28.3f, 6.9f}, {0.34f, -0.94f, 0.0f}}},
};

static const MoTechVec3 CAST_PLACES[GIB_CAST_JOINTS] = {
    {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {15.5f, -13.3f, -0.8f}, {16.9f, -103.6f, 5.8f},
    {16.8f, -213.8f, -10.7f}, {-16.6f, -13.2f, -0.8f}, {-16.6f, -103.8f, 5.6f}, {-17.0f, -214.0f, -10.7f},
    {0.0f, 11.8f, 3.5f}, {0.0f, 44.7f, 6.3f}, {0.0f, 92.8f, -10.3f}, {0.0f, 114.9f, -7.1f},
    {0.0f, 139.9f, 2.3f}, {33.5f, 89.3f, -7.7f}, {54.0f, 83.7f, -7.7f}, {48.9f, 23.7f, -11.4f},
    {33.2f, -125.5f, 27.0f}, {-34.5f, 87.6f, -7.7f}, {-54.2f, 82.9f, -7.7f}, {-49.2f, 23.7f, -11.4f},
    {-53.6f, -36.7f, 0.5f}, {-45.3f, -47.3f, 0.5f}};
static const MoTechVec3 RAPTOR_PLACES[GIB_RAPTOR_JOINTS] = {
    {0.0f, 0.0f, 0.0f}, {0.0f, 3.7f, -27.9f}, {0.0f, 23.2f, -59.8f}, {0.0f, 42.2f, -153.8f},
    {13.7f, -11.3f, 0.0f}, {31.9f, -50.6f, 23.1f}, {40.3f, -75.6f, -5.8f}, {54.8f, -118.6f, 3.9f},
    {-16.1f, -12.2f, 0.0f}, {-33.9f, -49.3f, 22.8f}, {-41.1f, -75.2f, -5.8f}, {-55.6f, -118.2f, 3.9f},
    {0.0f, 7.4f, 35.2f}, {0.0f, 16.6f, 70.9f}, {0.0f, 35.5f, 126.6f}, {0.0f, 16.7f, 126.5f},
    {15.9f, -13.1f, 56.6f}, {22.9f, -42.0f, 56.9f}, {29.7f, -66.3f, 74.1f}, {32.4f, -78.1f, 76.7f},
    {34.0f, -89.4f, 68.9f}, {-15.4f, -12.1f, 57.0f}, {-24.2f, -42.5f, 56.3f}, {-28.4f, -67.3f, 75.4f},
    {-32.1f, -78.1f, 77.3f}, {-33.9f, -90.8f, 70.0f}};

/* The part each joint belongs to. The arm that holds the weapon is the right one. */
static const uint8_t CAST_OWNERS[GIB_CAST_JOINTS] = {
    [2] = GIB_RIGHT_LEG,  [3] = GIB_RIGHT_LEG,  [4] = GIB_RIGHT_LEG,  [5] = GIB_LEFT_LEG,   [6] = GIB_LEFT_LEG,
    [7] = GIB_LEFT_LEG,   [11] = GIB_HEAD,      [12] = GIB_HEAD,      [14] = GIB_RIGHT_ARM, [15] = GIB_RIGHT_ARM,
    [16] = GIB_RIGHT_ARM, [18] = GIB_LEFT_ARM,  [19] = GIB_LEFT_ARM,  [20] = GIB_LEFT_ARM,  [21] = GIB_LEFT_ARM};
static const uint8_t RAPTOR_OWNERS[GIB_RAPTOR_JOINTS] = {
    [4] = GIB_RIGHT_LEG,  [5] = GIB_RIGHT_LEG,  [6] = GIB_RIGHT_LEG,  [7] = GIB_RIGHT_LEG,  [8] = GIB_LEFT_LEG,
    [9] = GIB_LEFT_LEG,   [10] = GIB_LEFT_LEG,  [11] = GIB_LEFT_LEG,  [14] = GIB_HEAD,      [15] = GIB_HEAD,
    [16] = GIB_RIGHT_ARM, [17] = GIB_RIGHT_ARM, [18] = GIB_RIGHT_ARM, [19] = GIB_RIGHT_ARM, [20] = GIB_RIGHT_ARM,
    [21] = GIB_LEFT_ARM,  [22] = GIB_LEFT_ARM,  [23] = GIB_LEFT_ARM,  [24] = GIB_LEFT_ARM,  [25] = GIB_LEFT_ARM};

/* A skeleton as it stands with no joint turned. The clips move some joints, such as the neck of the raptor and the hand that
 * holds the weapon, so where these stand is declared and never read from a pose. A model has z up. The cast faces -y and the
 * raptor +y, and the game draws both in their mirror. */
typedef struct Stand {
    const MoTechVec3 *places; /* of each joint from the hips */
    const uint8_t *owners;
    uint32_t joints;
    float axes[3][3]; /* where x, y and z of the model go */
} Stand;
static const Stand CAST = {CAST_PLACES, CAST_OWNERS, GIB_CAST_JOINTS, {{-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}}};
static const Stand RAPTOR = {
    RAPTOR_PLACES, RAPTOR_OWNERS, GIB_RAPTOR_JOINTS, {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}}};

/* The German cartridge shows a machine in place of each woman, under the number of her body. Its mesh tells it. */
typedef struct Machine {
    int32_t body, row;
    uint32_t triangles;
} Machine;
static const Machine MACHINES[] = {{2, ROW_ADON_MACHINE, 410}, {12, ROW_SYRA_MACHINE, 410}};

/* The rows of BODIES that are no flesh, in some of their costumes. Every other one shows flesh in the BLOOD COLOR of the match. */
typedef struct CostumeSkin {
    int32_t row;
    uint32_t costumes; /* a bit for each */
    GibSkin skin;
} CostumeSkin;
static const CostumeSkin SKINS[] = {
    {5, 1u << 0u, {BUILTIN_EMBER_PICTURE, {0.8f, 0.2f, 0.02f}, true, false}},     /* FIREBORN */
    {5, 1u << 1u, {BUILTIN_EMBER_PICTURE, {0.08f, 0.3f, 0.7f}, true, false}},     /* ICELORD */
    {8, 6u, {BUILTIN_METAL_PICTURE, {0.05f, 0.05f, 0.06f}, true, true}},          /* BIOBOT and KILLBOT */
    {11, 7u, {BUILTIN_METAL_PICTURE, {0.05f, 0.05f, 0.06f}, true, true}},         /* BASTILLE */
    {ROW_ADON_MACHINE, 7u, {BUILTIN_METAL_PICTURE, {0.05f, 0.05f, 0.06f}, true, true}},
    {ROW_SYRA_MACHINE, 7u, {BUILTIN_METAL_PICTURE, {0.05f, 0.05f, 0.06f}, true, true}},
};

/**
 * Finds the skin of the cuts of a costume.
 * @param row The row of the body in BODIES.
 * @param costume The costume.
 * @return The skin.
 */
static GibSkin skin_of(int32_t row, uint32_t costume) {
    for (size_t i = 0; i < sizeof SKINS / sizeof SKINS[0]; ++i) {
        if (SKINS[i].row == row && (SKINS[i].costumes >> costume & 1u) != 0) {
            return SKINS[i].skin;
        }
    }
    return (GibSkin){.texture = BUILTIN_FLESH_PICTURE};
}

/**
 * Finds the row of a body in BODIES.
 * @param who The body.
 * @return The row, -1 for a body that has no sheet.
 */
static int32_t row_of(const GibWho *who) {
    if (who->joints == GIB_RAPTOR_JOINTS && who->body == 0) {
        return ROW_RAPTOR;
    }
    for (size_t i = 0; i < sizeof MACHINES / sizeof MACHINES[0]; ++i) {
        const Machine *machine = &MACHINES[i];
        if (who->joints == GIB_CAST_JOINTS && who->body == machine->body && who->triangles == machine->triangles) {
            return machine->row;
        }
    }
    const bool cast = who->joints == GIB_CAST_JOINTS && who->body >= 0 && who->body < GIB_CAST_BODIES;
    return cast ? who->body : -1;
}

bool GibCast_Sheet(const GibWho *who, GibSheet *sheet, float (*standing)[16]) {
    const int32_t row = row_of(who);
    if (row < 0 || who->costume >= GIB_COSTUMES) {
        return false;
    }
    const Stand *stand = row == ROW_RAPTOR ? &RAPTOR : &CAST;
    *sheet = (GibSheet){.skin = skin_of(row, who->costume)};
    memcpy(sheet->owners, stand->owners, stand->joints * sizeof *stand->owners);
    memcpy(sheet->regions, BODIES[row], sizeof sheet->regions);
    for (size_t part = GIB_HEAD; part < GIB_PARTS; ++part) {
        sheet->regions[part].normal = motech_vec3_normalize(sheet->regions[part].normal);
    }
    for (uint32_t j = 0; j < stand->joints; ++j) {
        for (size_t axis = 0; axis < 3; ++axis) {
            memcpy(&standing[j][axis * 4], stand->axes[axis], sizeof stand->axes[axis]);
            standing[j][axis * 4 + 3] = 0.0f;
        }
        memcpy(&standing[j][12], &stand->places[j], sizeof stand->places[j]);
        standing[j][15] = 1.0f;
    }
    return true;
}

bool GibCast_Skin(const GibWho *who, GibSkin *skin) {
    const int32_t row = row_of(who);
    if (row < 0 || who->costume >= GIB_COSTUMES) {
        return false;
    }
    *skin = skin_of(row, who->costume);
    return true;
}
