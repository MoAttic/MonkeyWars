#ifndef TRIAL_MAP_OPACITY_H
#define TRIAL_MAP_OPACITY_H

/* The widget renderer multiplies these resting opacities by the page opacity. */
#if RAGE_NATIVE_SETTINGS
enum { TRIAL_MAP_INACTIVE = 55, TRIAL_MAP_PENDING = 105, TRIAL_MAP_OWNED = 185 };
#else
enum { TRIAL_MAP_INACTIVE = 20, TRIAL_MAP_PENDING = 70, TRIAL_MAP_OWNED = 170 };
#endif

#endif
