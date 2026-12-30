// SPDX-License-Identifier: GPL-3.0-or-later
// Musashi settings for this board: two 68000, encrypted code apart from the data.
#pragma once
#define M68K_COMPILE_FOR_MAME 0
#define M68K_EMULATE_010 0
#define M68K_EMULATE_EC020 0
#define M68K_EMULATE_020 0
#define M68K_EMULATE_030 0
#define M68K_EMULATE_040 0
#define M68K_EMULATE_PMMU 0
#define M68K_SEPARATE_READS 1
#define M68K_EMULATE_INT_ACK 2
#define M68K_INT_ACK_CALLBACK(A) placa_int_ack(A)
#define M68K_EMULATE_RESET 2
#define M68K_RESET_CALLBACK() placa_reset_sub()
#define M68K_CMPILD_HAS_CALLBACK 2
#define M68K_CMPILD_CALLBACK(v,r) placa_cmpild(v,r)
#define M68K_RTE_HAS_CALLBACK 2
#define M68K_RTE_CALLBACK() placa_rte()
#ifdef __cplusplus
extern "C" {
#endif
int placa_int_ack(int); void placa_reset_sub(void); void placa_cmpild(unsigned, int); void placa_rte(void);
#ifdef __cplusplus
}
#endif
#include "m68kconf.h"
