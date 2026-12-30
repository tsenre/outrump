/* SPDX-License-Identifier: GPL-3.0-or-later
   Stands in for Musashi's FPU: the 68000 never runs these instructions. */
#include "m68kcpu.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
static void fatalerror(const char* f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); exit(1); }
void m68040_fpu_op0(void) {}
void m68040_fpu_op1(void) {}
