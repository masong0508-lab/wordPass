"""Experimental CJX1/CJX2 supplement codecs. Never replace a published CJK1/2 pack.

Only already renderable tile IDs and readings may be added. Records are sorted
on numeric tile IDs; definitions stay on disk. Synthetic fixtures are QA only.
"""
import argparse
import itertools
from pathlib import Path
import struct

from pack_format import checksum, decode_pack, encode_v2, metadata_bytes, require

HEADER = struct.Struct('<4sIIII')
ENTRY = struct.Struct('<6HIHH')
LONG_ENTRY = struct.Struct('<20HIHH')
LONG_UNITS = 20
MAX_WORDS = 250000
MAX_BYTES = 32 * 1024 * 1024


def tile_ok(locale, cp):
    if locale in (0,1,2): return 0x3000 <= cp <= 0xffff and not 0xd800 <= cp <= 0xdfff
    if locale == 3: return 0xac00 <= cp <= 0xd7a3
    if locale == 4: return 0xe000 <= cp < 0xf000
    if locale == 5: return 97 <= cp <= 122
    if locale == 6: return 97 <= cp <= 122 or cp in map(ord,'çğışöüâîû')
    if locale == 7: return 0x370 <= cp <= 0x3ff
    return False


def encode(base_bytes, records, locale, max_units=6):
    require(max_units in (6,LONG_UNITS), 'unsupported supplement width')
    entry = ENTRY if max_units==6 else LONG_ENTRY
    magic = b'CJX1' if max_units==6 else b'CJX2'
    base = decode_pack(base_bytes)
    known = {r[0] for r in base['records']}
    glyphs = {cp for cp,rows in base['glyphs'].items() if any(rows)}
    rows = sorted(records, key=lambda r:r[0])
    require(1 <= len(rows) <= MAX_WORDS, 'invalid supplement count')
    entries, text = bytearray(), bytearray()
    for tiles, reading, meaning in rows:
        require(2 <= len(tiles) <= max_units and all(cp in glyphs and tile_ok(locale,cp) for cp in tiles), 'unrenderable tiles')
        require(tiles not in known, 'duplicate or published spelling')
        known.add(tiles)
        require(all(ord(c)<128 or ord(c) in glyphs for c in reading), 'unrenderable reading')
        meta = metadata_bytes(reading,meaning)
        entries.extend(entry.pack(*tiles,*([0]*(max_units-len(tiles))),len(text),len(meta),0))
        text.extend(meta)
    payload = entries + text
    require(HEADER.size + len(payload) <= MAX_BYTES, 'supplement exceeds 32 MiB')
    return HEADER.pack(magic,len(rows),checksum(base_bytes),len(text),checksum(payload)) + payload


def fixtures(out):
    # Deliberately synthetic combinations; never stage in a playable release.
    out.mkdir(parents=True, exist_ok=True)
    glyphs = {cp:(0xffff,)*16 for cp in range(97,123)}
    base = encode_v2([((97,97),'aa','base test')],glyphs,[(97,)],bytes(950))
    (out/'base.bin').write_bytes(base)
    rows = [(p,'','Synthetic fixture') for p in itertools.islice(itertools.product(range(97,123),repeat=4),100000)]
    packed = encode(base,rows,5)
    (out/'extra.cjx').write_bytes(packed)
    for name, content in [('wrong-base.cjx',packed[:8]+bytes(4)+packed[12:]),
                          ('truncated.cjx',packed[:-1]),
                          ('bad-checksum.cjx',packed[:-1]+bytes([packed[-1]^1]))]:
        (out/name).write_bytes(content)
    # Structural mutations with valid checksums, not just bit-flip detection.
    for name, offset, replacement in [('duplicate.cjx',HEADER.size+ENTRY.size,packed[HEADER.size:HEADER.size+12]),
                                       ('bad-offset.cjx',HEADER.size+12,struct.pack('<I',1))]:
        changed = bytearray(packed)
        changed[offset:offset+len(replacement)] = replacement
        struct.pack_into('<I',changed,16,checksum(memoryview(changed)[HEADER.size:]))
        (out/name).write_bytes(changed)
    try: encode(base,[rows[0],rows[0]],5)
    except ValueError: pass
    else: raise AssertionError('duplicate accepted')
    try: encode(base,[((97,97),'','duplicate base')],5)
    except ValueError: pass
    else: raise AssertionError('published word accepted')
    try: encode(base,[((97,0x3b1),'','missing glyph')],5)
    except ValueError: pass
    else: raise AssertionError('missing glyph accepted')
    game = out/'nitro:'/'cjk'
    game.mkdir(parents=True,exist_ok=True)
    # Visible QA-only glyphs/font; do not put this directory into any ROM.
    game_base = encode_v2([((97,97),'aa','base test')],glyphs,[(97,)]*32,
                     bytes((i%255)+1 for i in range(950)))
    (game/'5.bin').write_bytes(game_base)
    (game/'5.cjx').write_bytes(encode(game_base,rows,5))
    # Mixed lengths, including shared prefixes and the maximum width.
    long_rows = [((97,98),'ab','short fixture'), ((97,98,99,100,101,102,103),'','seven fixture'),
                 (tuple(range(97,117)),'','twenty fixture')]
    extended=encode(base,long_rows,5,LONG_UNITS)
    (out/'long.cjx').write_bytes(extended)
    (out/'long-game.cjx').write_bytes(encode(game_base,long_rows,5,LONG_UNITS))
    capacity_rows = [(p+(122,)*16,'','Synthetic capacity fixture')
                     for p in itertools.islice(itertools.product(range(97,123),repeat=4),200000)]
    (out/'long-capacity.cjx').write_bytes(encode(base,capacity_rows,5,LONG_UNITS))
    del capacity_rows
    for name,offset,replacement in [('long-bad-offset.cjx',HEADER.size+40,struct.pack('<I',1)),
                                    ('long-gap.cjx',HEADER.size+4,struct.pack('<H',99))]:
        changed=bytearray(extended)
        changed[offset:offset+len(replacement)]=replacement
        struct.pack_into('<I',changed,16,checksum(memoryview(changed)[HEADER.size:]))
        (out/name).write_bytes(changed)
    try: encode(base,long_rows,5)
    except ValueError: pass
    else: raise AssertionError('CJX1 accepted a longer record')
    print(f'CJX1 QA ONLY: {len(rows)} records, {len(packed)} bytes, base stamp {checksum(base):08x}')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--fixtures',type=Path,required=True)
    fixtures(p.parse_args().fixtures)
