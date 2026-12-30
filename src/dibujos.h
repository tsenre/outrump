// SPDX-License-Identifier: GPL-3.0-or-later
// Our own drawings: a whole PNG per object, instead of the pieces that the ROM shares between objects.
// The name is the number of the object in the table of the game (0x28038, 16 bytes per object), in hexadecimal: fe.png. It can be narrowed down: fe-izq.png and fe-der.png (left or right side of the road) and,
// for those that blink, fe-izq-b.png (the other palette). If the game draws it mirrored, 3a-esp.png is the drawing as seen on screen (without it, 3a.png is mirrored);
// and fe-izq-recto.png is never mirrored, for signs with text. The PNG has the size of the big picture of the ROM, up to 15 colours and transparent; a half transparent pixel is shadow. The other sizes are worked out,
// or can be added: fe-izq.2.png ... fe-izq.5.png. The number can be followed by the stage: ee-e4.png is only used on stage 4.
// ANIMATED: if the PNG is several times higher, it holds frames one below the other, 20 per second; they begin when the object appears and loop;
// with -vario at the end of the name (72-vario.png), each object is at a different point of the loop: for flags, spectators...
#pragma once
#include <cstdint>
#include <vector>
struct Propio { struct Talla { int banco = 0, dir = 0, p = 0, h = 0; std::vector<uint8_t> px; } t[5]; uint16_t col[16] = {}; int n = 1; bool vario = false; mutable long desde = 0, visto = -999; };   // px: n frames of p * 8 by h pixels, 0 = transparent, 16 = shadow
