# SocketCAN temperature sensor simulator

[![SocketCAN protocol](https://github.com/markandjoshi726/socketcan-sensor-simulator/actions/workflows/verification.yml/badge.svg?branch=main)](https://github.com/markandjoshi726/socketcan-sensor-simulator/actions/workflows/verification.yml)

A C11 program for testing a Linux CAN client without a physical sensor. Discover a virtual node, request a batch of temperature readings and check how the client handles a response split across multiple Classical CAN frames.

The simulator generates the same temperature ramp for every request. That makes a lost frame, a swapped byte or an incorrect sample count easy to spot.

## A four-sample exchange

Node 7 receives a request on ID `307` and replies on `407`. All CAN IDs and payload bytes below are hexadecimal.

| Direction | ID | Data | Meaning |
|---|---|---|---|
| Client to all nodes | 300 | `10` | Discover available sensors |
| Node 7 to client | 407 | `50 01 07 30` | Protocol version 1, node 7, maximum 48 samples |
| Client to node 7 | 307 | `21 04` | Request four readings |
| Node 7 to client | 407 | `61 00 07 D0 07 E9 08 02` | Frame 0 carries 20.00, 20.25 and 20.50 °C |
| Node 7 to client | 407 | `61 81 08 1B` | Frame 1 carries 20.75 °C and ends the batch |

The final frame uses only four bytes. Its sequence byte is `81` because bit 7 marks the last frame and the remaining bits encode index 1.

## Build and test offline

Use Linux with a C11 compiler, Make and Linux CAN headers. These checks require no CAN interface.

```sh
make test
make sanitize
```

[Protocol tests](tests/protocol.c) exercise every node and count byte, compare sample values and frame boundaries, and check all command bytes at data lengths 0 through 9. The sanitizer target uses GCC-compatible AddressSanitizer and UndefinedBehaviorSanitizer flags.

## Run on a virtual CAN bus

Use an isolated test interface. On Debian or Ubuntu, install the build tools and CAN utilities if needed.

```sh
sudo apt install build-essential linux-libc-dev iproute2 can-utils python3
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set dev vcan0 up
make integration
```

Skip interface creation if vcan0 already exists. The [integration test](tests/vcan.py) launches its own node and checks the exchange above plus requests that should receive no reply. Run it before starting other nodes on this bus.

For a manual session, run each column in a separate terminal.

| Simulator | Monitor | Client |
|---|---|---|
| `./sensor vcan0 7` | `candump vcan0` | `cansend vcan0 300#10` |
| | | `cansend vcan0 307#2104` |

Stop the simulator and monitor with Ctrl+C. If you created the interface for this session, remove it with `sudo ip link del vcan0`.

## Protocol reference

- Run `./sensor [interface [node]]`. Defaults are `vcan0` and decimal node 7. Assign each sensor a unique decimal node number from 1 to 63.
- Standard 11-bit request IDs are `0x300 + node`. Response IDs are `0x400 + node`. Discovery works on either the node address or broadcast ID `0x300`.
- A targeted `21 NN` request accepts 1 to 48 samples. Each response starts with `61` and a zero-based sequence byte, followed by up to three unsigned big-endian 16-bit temperatures in hundredths of a degree Celsius. Sample i equals 2000 + 25 × i, starting at i = 0.
- The client should verify contiguous sequence numbers, the final flag and the requested sample count. Allow one outstanding request per node. The protocol has no transaction ID or retransmission mechanism.
- The node ignores unknown commands, malformed lengths, out-of-range counts, broadcast sample requests, remote frames, extended frames and error frames.

## Implementation

[SocketCAN transport](src/main.c) installs receive filters, binds the selected interface and requests a 1 ms pause between frames in a batch. Linux scheduling and bus arbitration can change the observed timing. The single-threaded loop finishes one batch before reading the next request.

[Protocol logic](src/thermal.c) converts a request into at most 16 reply frames in caller-provided storage. It performs no socket calls or heap allocations. The example uses its own framing rules and synthetic values. It makes no claims about physical sensor accuracy or real-time performance.
