#!/usr/bin/env python3
"""Compare expanded assets with independent pins from the shipped05ac ROM."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'experiments/cjk'))
from pack_format import decode_pack, metadata_bytes

def digest(data):return hashlib.sha256(data).hexdigest()

class PreservationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.pins=json.loads((ROOT/'experiments/cjk/released_native_05ac.json').read_text())['locales']
        cls.packs={locale:decode_pack((ASSETS/f'{i}.bin').read_bytes()) for i,locale in enumerate(cls.pins)}

    def test_all_released_records_keep_order_tiles_readings_and_meanings(self):
        for locale,pin in self.pins.items():
            with self.subTest(locale=locale):
                pack=self.packs[locale]
                self.assertEqual(pack['format'],2)
                self.assertGreater(len(pack['records']),pin['count'])
                prefix=bytearray()
                for tiles,reading,meaning in pack['records'][:pin['count']]:
                    self.assertLessEqual(len(reading.encode('ascii')),30)
                    self.assertLessEqual(len(meaning.encode('ascii')),30)
                    prefix+=struct.pack('<6HBx31s31s',*(tuple(tiles)+(0,)*(6-len(tiles))),
                                        len(tiles),reading.encode('ascii'),meaning.encode('ascii'))
                self.assertEqual(digest(prefix),pin['records_sha256'])

    def test_every_original_glyph_label_and_ascii_bitmap_remains_identical(self):
        for locale,pin in self.pins.items():
            with self.subTest(locale=locale):
                pack=self.packs[locale]
                glyphs=b''.join(struct.pack('<17H',cp,*pack['glyphs'][cp]) for cp in pin['glyph_codes'])
                self.assertEqual(digest(glyphs),pin['glyphs_sha256'])
                self.assertEqual(len(pack['labels']),pin['ui_count'])
                labels=b''.join(struct.pack('<15H',*(tuple(label)+(0,)*(15-len(label)))) for label in pack['labels'])
                self.assertEqual(digest(labels+pack['ascii_font']),pin['ui_ascii_sha256'])

    def test_entire_previous_expansion_keeps_records_glyphs_and_ui(self):
        pins=json.loads((ROOT/'experiments/cjk/published_expanded_09246ec.json').read_text())['locales']
        for locale,pin in pins.items():
            with self.subTest(locale=locale):
                pack=self.packs[locale]
                self.assertGreaterEqual(len(pack['records']),pin['count'])
                prefix=b''.join(struct.pack('<6HB',*(tuple(tiles)+(0,)*(6-len(tiles))),len(tiles))
                                +metadata_bytes(reading,meaning)
                                for tiles,reading,meaning in pack['records'][:pin['count']])
                self.assertEqual(digest(prefix),pin['records_sha256'])
                glyphs=b''.join(struct.pack('<17H',cp,*pack['glyphs'][cp]) for cp in pin['glyph_codes'])
                self.assertEqual(digest(glyphs),pin['glyphs_sha256'])
                labels=b''.join(struct.pack('<15H',*(tuple(label)+(0,)*(15-len(label)))) for label in pack['labels'])
                self.assertEqual(digest(labels+pack['ascii_font']),pin['ui_ascii_sha256'])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets',type=Path,required=True)
    args,tests=parser.parse_known_args();ASSETS=args.assets
    unittest.main(argv=[sys.argv[0]]+tests)
