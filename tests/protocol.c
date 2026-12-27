#include "thermal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct can_frame out[MAX_FRAMES];

static void check_node(unsigned node)
{
    struct can_frame req = {.can_id = 0x300, .can_dlc = 1, .data = {0x10}};
    const unsigned char expected[] = {0x50, 1, node, 48};
    for (unsigned pass = 0; pass < 2; ++pass) {
        assert(respond(node, &req, out) == 1);
        assert(out[0].can_id == 0x400 + node && out[0].can_dlc == 4);
        assert(!memcmp(out[0].data, expected, sizeof expected));
        req.can_id += node;
    }
    req.can_id = 0x300 + node;
    req.can_dlc = 2;
    req.data[0] = 0x21;
    for (unsigned count = 0; count <= 255; ++count) {
        req.data[1] = count;
        size_t n = respond(node, &req, out);
        if (!count || count > 48) {
            assert(n == 0);
            continue;
        }
        assert(n == (count + 2) / 3);
        unsigned seen = 0;
        for (size_t j = 0; j < n; ++j) {
            const struct can_frame *f = &out[j];
            assert(f->can_id == 0x400 + node && f->data[0] == 0x61);
            assert(f->data[1] == (j | (j + 1 == n ? 0x80 : 0)));
            assert(f->can_dlc == (count - seen >= 3 ? 8 : 2 + 2 * (count - seen)));
            for (unsigned b = 2; b < f->can_dlc; b += 2) {
                unsigned value = 256u * f->data[b] + f->data[b + 1];
                assert(value == 2000 + 25 * seen);
                ++seen;
            }
        }
        assert(seen == count);
    }
}

int main(void)
{
    for (unsigned node = 1; node <= 63; ++node) check_node(node);
    struct can_frame req = {.can_id = 0x307, .can_dlc = 2, .data = {0x21, 4}};
    assert(respond(7, &req, out) == 2);
    assert(!memcmp(out[0].data, "\x61\x00\x07\xd0\x07\xe9\x08\x02", 8));
    assert(!memcmp(out[1].data, "\x61\x81\x08\x1b", 4));
    const canid_t ignored[] = {0x300, 0x308, 0x407, 0x307 | CAN_RTR_FLAG,
                              0x307 | CAN_EFF_FLAG, 0x307 | CAN_ERR_FLAG};
    for (size_t i = 0; i < sizeof ignored / sizeof *ignored; ++i) {
        req.can_id = ignored[i];
        assert(!respond(7, &req, out));
    }
    req.can_id = 0x307;
    for (unsigned cmd = 0; cmd < 256; ++cmd) {
        req.data[0] = cmd;
        for (unsigned dlc = 0; dlc <= 9; ++dlc) {
            req.can_dlc = dlc;
            size_t n = respond(7, &req, out);
            assert(n == (cmd == 0x10 && dlc == 1 ? 1u :
                         cmd == 0x21 && dlc == 2 ? 2u : 0u));
        }
    }
    puts("PASS: 63 nodes, 256 count bytes per node, frame contents, flags and lengths");
}
