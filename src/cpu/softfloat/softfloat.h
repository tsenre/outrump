/* SPDX-License-Identifier: GPL-3.0-or-later
   Just the types that Musashi mentions. The 68000 has no FPU, so the SoftFloat library is not needed or included. */
#pragma once
#include <stdint.h>
typedef int flag; typedef int8_t int8; typedef int16_t int16; typedef int32_t int32; typedef int64_t int64; typedef uint8_t uint8; typedef uint16_t uint16; typedef uint32_t uint32; typedef uint64_t uint64;
typedef struct { uint16_t high; uint64_t low; } floatx80;
