#!/usr/bin/env python3
"""Check generated packs against the released ROM, not their own generator."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[2]
ASSETS=ROOT/'experiments/cjk'
LOCALES=('zh-Hans','zh-Hant','ja','ko','hi','id','tr','el')

class NativePreservationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory(prefix='wordpass-native-packs-')
        cls.out=Path(cls.temp.name)
        subprocess.run([sys.executable,str(ASSETS/'gen_extended.py'),'--include-greek','--out',str(cls.out)],check=True)
        cls.pins=json.loads((ASSETS/'published_native_prefixes.json').read_text())['locales']

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_every_language_has_its_own_pack(self):
        self.assertEqual({p.name for p in self.out.glob('*.bin')},{f'{i}.bin' for i in range(8)})
        for i,n in enumerate((252,252,252,159,176,160,195,93)):
            with self.subTest(locale=LOCALES[i]):
                self.assertEqual(struct.unpack_from('<H',(self.out/f'{i}.bin').read_bytes(),4)[0],n)

    def test_released_records_and_hindi_tiles_remain_byte_identical(self):
        for i,locale in enumerate(LOCALES[:7]):
            with self.subTest(locale=locale):
                data=(self.out/f'{i}.bin').read_bytes();pin=self.pins[locale]
                self.assertEqual(hashlib.sha256(data[16:16+76*pin['count']]).hexdigest(),pin['records_sha256'])

    def test_all_recovered_words_are_playable(self):
        manifest=json.loads((self.out/'EXTENDED-MANIFEST.json').read_text())
        maps={r['language']:r['tile_map'] for r in manifest}
        records={}
        for locale in ('ko','hi','tr','el'):
            i=LOCALES.index(locale);self.assertTrue((self.out/f'{i}.bin').is_file(),locale)
            data=(self.out/f'{i}.bin').read_bytes()
            n=struct.unpack_from('<H',data,4)[0]
            records[locale]=set()
            for j in range(n):
                *tiles,length,_,_=struct.unpack_from('<6HBx31s31s',data,16+76*j)
                records[locale].add(tuple(tiles[:length]))
        for line in (ASSETS/'recovered/pr95_words.tsv').read_text().splitlines():
            locale,segmented,_,_=line.split('\t')
            with self.subTest(locale=locale,word=segmented):
                key=tuple(maps[locale][u] for u in segmented.split('|'))
                self.assertIn(key,records[locale])

if __name__=='__main__':
    unittest.main()
