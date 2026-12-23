"""Locate, validate and export the Pico 2 monitor without requiring a board."""
from pathlib import Path
import struct

NAME = 'cvmmon-pico2-arm.uf2'


def monitor_image(folder, version):
    """Check the RP2350 Arm Secure blocks and the monitor's version string."""
    path = Path(folder)/NAME
    data = path.read_bytes()
    if not data or len(data) % 512:
        raise ValueError('Incomplete Pico 2 monitor UF2')
    payload = bytearray()
    blocks = len(data)//512
    for offset in range(0, len(data), 512):
        block = data[offset:offset + 512]
        magic, magic2, flags, address, size, number, count, family = struct.unpack_from('<8I', block)
        if (magic != 0x0a324655 or magic2 != 0x9e5d5157 or
                struct.unpack_from('<I', block, 508)[0] != 0x0ab16f30):
            raise ValueError('Invalid UF2 block')
        # picotool prepends an RP2350 workaround block to the actual image.
        if offset == 0 and family == 0xe48bff57 and address == 0x10ffff00:
            blocks -= 1
            continue
        if (family != 0xe48bff59 or flags != 0x2000 or size != 256 or
                address != 0x10000000 + len(payload) or count != blocks or
                number != len(payload)//256 or address + size > 0x10400000 - 392*1024):
            raise ValueError('Expected a complete Pico 2 Cortex-M33 monitor')
        payload.extend(block[32:32 + size])
    if not all(marker in payload for marker in
               (version.encode('ascii') + b'\0', b'CVM %s pico2 Cortex-M33', b'CHECKSUM')):
        raise ValueError('Pico 2 monitor does not match Studio ' + version)
    return data
