"""Minimal CVM1 images for deterministic transport tests."""
import struct


def image(*instructions):
    code = [(1, 0, 0, 0), (0, 4, 0, 0), *instructions]
    return (b"CVM1" + struct.pack("<III", 1, 16, len(code)) + bytes(16)
            + b"".join(struct.pack("<4I", *row) for row in code))


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


sample = image((1, 0, 42, 0), (31, 0, 0, 0))
