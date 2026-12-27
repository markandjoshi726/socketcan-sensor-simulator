#define _POSIX_C_SOURCE 200809L
#include "thermal.h"
#include <errno.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int serve(int fd, unsigned node, const char *device)
{
    unsigned index = if_nametoindex(device);
    if (!index) {
        perror("Interface lookup");
        return 1;
    }
    const canid_t mask = CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG;
    const struct can_filter routes[] = {
        {DISCOVERY, mask}, {DISCOVERY + node, mask}
    };
    if (setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, routes, sizeof routes) < 0) {
        perror("CAN filters");
        return 1;
    }
    struct sockaddr_can address = {.can_family = AF_CAN, .can_ifindex = (int)index};
    if (bind(fd, (struct sockaddr *)&address, sizeof address) < 0) {
        perror("CAN bind");
        return 1;
    }
    printf("Ready on %s, request %03X, response %03X\n",
           device, DISCOVERY + node, RESPONSE + node);
    fflush(stdout);
    for (;;) {
        struct can_frame input, frames[MAX_FRAMES];
        ssize_t bytes = read(fd, &input, sizeof input);
        if (bytes < 0 && errno == EINTR) continue;
        if (bytes != (ssize_t)sizeof input) {
            if (bytes < 0) perror("CAN receive");
            else fputs("Incomplete CAN frame\n", stderr);
            return 1;
        }
        size_t n = respond(node, &input, frames);
        for (size_t i = 0; i < n; ++i) {
            if (i) {
                struct timespec gap = {.tv_nsec = 1000000};
                while (nanosleep(&gap, &gap) < 0) {
                    if (errno == EINTR) continue;
                    perror("Frame pacing");
                    return 1;
                }
            }
            do {
                bytes = write(fd, &frames[i], sizeof frames[i]);
            } while (bytes < 0 && errno == EINTR);
            if (bytes != (ssize_t)sizeof frames[i]) {
                if (bytes < 0) perror("CAN transmit");
                else fputs("Short CAN write\n", stderr);
                return 1;
            }
        }
    }
}

int main(int argc, char **argv)
{
    const char *device = argc > 1 ? argv[1] : "vcan0";
    const char *id = argc > 2 ? argv[2] : "7";
    unsigned long node = strtoul(id, NULL, 10);
    if (argc > 3 || !node || node > MAX_NODE || id[strspn(id, "0123456789")] ||
        !*device || strlen(device) >= IF_NAMESIZE || device[0] == '-') {
        fprintf(stderr, "Usage: %s [interface [node 1..63]]\n", argv[0]);
        return 2;
    }
    int fd = socket(AF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        perror("Opening SocketCAN");
        return 1;
    }
    int status = serve(fd, (unsigned)node, device);
    close(fd);
    return status;
}
