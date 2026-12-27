#include "thermal.h"

size_t respond(unsigned node, const struct can_frame *request,
               struct can_frame output[static MAX_FRAMES])
{
    if (!node || node > MAX_NODE)
        return 0;

    /* Full identifier equality also rejects extended, error and remote flags. */
    const canid_t target = DISCOVERY + node;
    if (request->can_id != target && request->can_id != DISCOVERY)
        return 0;

    if (request->can_dlc == 1 && request->data[0] == 0x10) {
        output[0] = (struct can_frame){
            .can_id = RESPONSE + node, .can_dlc = 4,
            .data = {0x50, 1, node, MAX_SAMPLES}
        };
        return 1;
    }

    /* Only discovery is permitted on the shared broadcast address. */
    if (request->can_id != target || request->can_dlc != 2 ||
        request->data[0] != 0x21)
        return 0;
    const unsigned count = request->data[1];
    if (!count || count > MAX_SAMPLES)
        return 0;

    size_t used = 0;
    for (unsigned first = 0; first < count; first += PER_FRAME) {
        struct can_frame *part = &output[used];
        *part = (struct can_frame){
            .can_id = RESPONSE + node, .can_dlc = 2,
            .data = {0x61, used}
        };
        ++used;
        for (unsigned i = first; i < first + PER_FRAME && i < count; ++i) {
            /* Deterministic temperature ramp in hundredths of a degree C. */
            unsigned sample = 2000 + 25 * i;
            part->data[part->can_dlc++] = sample >> 8;
            part->data[part->can_dlc++] = sample & 0xff;
        }
    }
    output[used - 1].data[1] |= 0x80;
    return used;
}
