#ifndef THERMAL_H
#define THERMAL_H
#include <linux/can.h>
#include <stddef.h>

enum { DISCOVERY = 0x300, RESPONSE = 0x400, MAX_NODE = 63,
       MAX_SAMPLES = 48, PER_FRAME = 3, MAX_FRAMES = MAX_SAMPLES / PER_FRAME };

/* Return the number of frames produced. Zero means ignore this request. */
size_t respond(unsigned node, const struct can_frame *request,
               struct can_frame output[static MAX_FRAMES]);
#endif
