/* SPDX-License-Identifier: GPL-3.0-or-later
   Stands in for Musashi's MMU: the 68000 has none. */
uint pmmu_translate_addr(uint a) { return a; }
void m68881_mmu_ops(void) {}
