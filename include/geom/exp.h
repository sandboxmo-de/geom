/* geom/exp.h: an exponential that gives the same bits on every platform.
 *
 * Like the trig in geom/trig.h, it's built only from + - * / and integer arithmetic, works in
 * double inside, and rounds to float once at the end, so it doesn't inherit the last-bit
 * differences between platforms' exp2f. README.md has the accuracy figures.
 *
 * Over the whole float range: 2^x overflows to +infinity from x = 128 up, underflows through
 * the denormals to +0 at x = -150 and below (2^-150 is halfway to the smallest denormal and
 * rounds to even), exp2f(0) and exp2f(-0) are exactly 1, and every integer x gives the exact
 * power of two. +infinity gives +infinity, -infinity gives +0, and NaN gives a NaN. */
#ifndef GEOM_EXP_H
#define GEOM_EXP_H

#ifdef __cplusplus
extern "C" {
#endif

/* 2 to the power x. */
float geom_exp2f(float x);

#ifdef __cplusplus
}
#endif

#endif
