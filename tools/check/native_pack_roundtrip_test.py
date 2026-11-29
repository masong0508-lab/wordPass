"""Compare every field of generated packs with the runtime C reader.

Build the host reader from the repository root:
    gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexperiments/cjk/source \
        experiments/cjk/test_pack_roundtrip.c experiments/cjk/source/cjk_pack.c \
        -o /tmp/native-pack-roundtrip

Then run:
    python3 tools/check/native_pack_roundtrip_test.py /tmp/native-pack-roundtrip PACK_DIR
"""

from argparse import ArgumentParser
from pathlib import Path
from struct import pack
from subprocess import check_output
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'experiments' / 'cjk'))
from pack_format import decode_pack


def canonical_payload(result):
    records = result['records']
    glyphs = result['glyphs']
    payload = bytearray(pack('<HHHI', result['format'], len(records), len(glyphs),
                             result['resident_bytes']))
    for tiles, reading, meaning in records:
        payload += pack('<B' + 'H' * len(tiles), len(tiles), *tiles)
        payload += reading.encode('utf-8') + b'\0' + meaning.encode('ascii') + b'\0'
    for index in result['order'] or ():
        payload += pack('<H', index)
    for cp, rows in sorted(glyphs.items()):
        payload += pack('<17H', cp, *rows)
    for label in result['labels']:
        payload += pack('<15H', *label, *([0] * (15 - len(label))))
    payload += result['ascii_font']
    return payload


def main():
    parser = ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('reader', type=Path)
    parser.add_argument('pack_directory', type=Path)
    parser.add_argument('--locales', type=int, choices=(3, 7, 8), default=8)
    args = parser.parse_args()
    ui_count = 31 if args.locales == 3 else 32
    for locale in range(args.locales):
        path = args.pack_directory / f'{locale}.bin'
        decoded = decode_pack(path.read_bytes())
        expected = canonical_payload(decoded)
        observed = check_output([args.reader.resolve(), str(locale), str(ui_count), path])
        if expected != observed:
            offset = next((i for i, (a, b) in enumerate(zip(expected, observed)) if a != b),
                          min(len(expected), len(observed)))
            raise SystemExit(f'{path}: Python and C differ at byte {offset} '
                             f'(lengths {len(expected)}, {len(observed)})')
        print(f"{path}: CJK{decoded['format']}, {len(decoded['records']):,} words, "
              f"{len(decoded['glyphs']):,} glyphs, {decoded['resident_bytes']:,} DS heap bytes")


if __name__ == '__main__':
    main()
