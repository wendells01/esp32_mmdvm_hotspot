"""Check a PlatformIO tft-commercial OTA file and the companion USB image."""
from pathlib import Path
import hashlib
import struct
import sys

base = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.pio/build/tft-commercial')
ota = (base / 'firmware.bin').read_bytes()
factory = (base / 'firmware.factory.bin').read_bytes()
table = (base / 'partitions.bin').read_bytes()
boot = (base / 'bootloader.bin').read_bytes()
assert factory[:len(boot)] == boot
assert factory[0x8000:0x8000+len(table)] == table
assert factory[0x20000:] == ota and len(ota) <= 0x600000
assert factory[0x1e000:0x20000] != b'\xff' * 8192
for name, data in [('boot', boot), ('ota', ota)]:
    assert data[0] == 0xe9 and struct.unpack_from('<H', data, 12)[0] == 9, name
    assert data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:], name
for pos, (label, offset, size) in enumerate([
        ('nvs', 0x9000, 0x15000), ('otadata', 0x1e000, 0x2000),
        ('app0', 0x20000, 0x600000), ('app1', 0x620000, 0x600000),
        ('spiffs', 0xc20000, 0x3d0000), ('coredump', 0xff0000, 0x10000)]):
    magic, start, length, raw = struct.unpack_from('<HxxII16s', table, pos * 32)
    assert magic == 0x50aa and (raw.rstrip(b'\0').decode(), start, length) == (label, offset, size)
for token in [b'MMDVM-BOARD:tft-commercial;', b'_BM_TFT_BETA', b'/api/bm-quality',
              b'/service-telegram', b'/api/watchlist', b'/bm-ota/firmware/update_tft_commercial_beta.bin']:
    assert token in ota, token
for route in [b'/api/voice', b'/player', b'/api/player/decoder', b'/api/xlx-link',
              b'/api/pocsag-send', b'/api/ysf-link', b'/api/m17-link']:
    assert route + b'\0' not in ota, route
for name, data in [('OTA', ota), ('USB', factory)]:
    print(name, len(data), hashlib.sha256(data).hexdigest())
