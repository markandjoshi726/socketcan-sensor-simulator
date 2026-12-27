"""Run on an isolated, active vcan0 with no other traffic."""
import select
import socket
import struct
import subprocess

FRAME = struct.Struct("=IB3x8s")


def exchange(bus, address, payload, expected):
    bus.send(FRAME.pack(address, len(payload), payload))
    for reply in expected:
        identifier, length, data = FRAME.unpack(bus.recv(FRAME.size))
        assert (identifier, data[:length]) == (0x407, bytes.fromhex(reply))
    assert not select.select([bus], [], [], 0.1)[0], "Unexpected CAN frame"


with socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW) as can:
    can.bind(("vcan0",))
    can.settimeout(1)
    proc = subprocess.Popen(["./sensor", "vcan0", "7"], stdout=subprocess.PIPE)
    try:
        assert select.select([proc.stdout], [], [], 3)[0], "Startup timeout"
        assert proc.stdout.readline().startswith(b"Ready")
        exchange(can, 0x300, b"\x10", ["50 01 07 30"])
        exchange(can, 0x307, b"\x21\x04", ["61 00 07 D0 07 E9 08 02", "61 81 08 1B"])
        exchange(can, 0x308, b"\x10", [])
        exchange(can, 0x300, b"\x21\x04", [])
        exchange(can, 0x307, b"\x21\x00", [])
        assert proc.poll() is None
        print("PASS: virtual bus exchanges")
    finally:
        proc.terminate()
        proc.wait(timeout=3)
