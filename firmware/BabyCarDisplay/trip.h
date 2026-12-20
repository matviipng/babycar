#pragma once
#include <stdint.h>
// Запись поездки (хранится в NVS «trips»)
struct Trip { uint32_t t0; uint16_t dur, mv, dist, vmax, v0, v1, vmin; int8_t p0, p1; uint8_t hills, stops; };
