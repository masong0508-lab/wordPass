#!/usr/bin/env python3
"""Check the indexed pack layout independently of its reader."""
import importlib.util
import hashlib
from pathlib import Path
import struct
import sys
import tempfile
import unittest

CJK = Path(__file__).resolve().parents[2]/'experiments/cjk'
sys.path.insert(0,str(CJK))


class PackTests(unittest.TestCase):
    def setUp(self):
        self.assertIsNotNone(importlib.util.find_spec('pack_format'), 'missing pack codec')
        self.codec = importlib.import_module('pack_format')
        self.rows = [((98,97),'ā','b'*255), ((97,98),'','a'), ((98,97),'ba','duplicate')]
        self.glyphs = {i:(255,)*16 for i in (97,98,257)}
        self.labels = [(97,)]
        self.font = bytes(950)

    def encoded(self):
        return self.codec.encode_v2(self.rows, self.glyphs, self.labels, self.font)

    def test_layout_prefix_order_and_resident(self):
        blob = self.encoded()
        self.assertEqual(struct.unpack_from('<4sHHHH', blob), (b'CJK2',3,3,1,0))
        self.assertEqual(struct.unpack_from('<3H',blob,24+42), (1,0,2))
        self.assertEqual(struct.unpack_from('<4I',blob,24+42+6), (0,259,262,275))
        pack = self.codec.decode_pack(blob)
        self.assertEqual(pack['records'], self.rows)
        self.assertEqual(pack['glyphs'], self.glyphs)
        self.assertEqual(pack['labels'], self.labels)
        self.assertEqual(pack['order'], [1,0,2])
        self.assertEqual(pack['resident_bytes'], 3*24+6+16+3*34+30+950)
        self.assertEqual(pack['format'], 2)

    def test_invalid_coverage_text_and_size(self):
        for row in [((98,99),'','a'), ((97,98),'ē','a'), ((98,97),'\n','a'),
                    ((98,97),'',''), ((98,97),'','x'*256), ((98,97),'ā'*32,'a')]:
            with self.subTest(row=row), self.assertRaises(ValueError):
                self.codec.encode_v2([row],self.glyphs,self.labels,self.font)

    def test_missing_ui_rejected_by_writer(self):
        with self.assertRaises(ValueError):
            self.codec.encode_v2(self.rows,self.glyphs,[],self.font)

    def test_valid_checksum_corrupt_tables(self):
        for pos,value in [(24+13,1),(24+42,2),(24+42+6+4,0),(24+42+6+16,13)]:
            data=bytearray(self.encoded())
            data[pos]=value
            checksum=2166136261
            for b in data[24:]:
                checksum=((checksum^b)*16777619)&0xffffffff
            struct.pack_into('<I',data,12,checksum)
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.codec.decode_pack(data)

    def test_hindi_discard_does_not_consume_ids(self):
        self.assertIsNotNone(importlib.util.find_spec('gen_expanded'), 'missing expansion generator')
        from gen_expanded import extend
        from import_lexicons import Candidate
        baseline = dict(records=[((0xe000,0xe001),'ya','old')], glyphs={
            0xe000:(1,)*16, 0xe001:(2,)*16}, labels=[], ascii_font=self.font)
        candidates = [Candidate('नम','ō','reject','a'), Candidate('जम','','add','b'),
                      Candidate('सत','','exceeds capacity','c')]
        def render(text,reading):
            return None if text=='ō' else (1,)*16
        ids={'आ':0xe000,'इ':0xe001,'ए':0xeffd}
        records, glyphs, mapping, added = extend('hi', baseline, candidates, ids, render)
        self.assertEqual(records, [((0xe000,0xe001),'ya','old'), ((0xeffe,0xefff),'','add')])
        self.assertEqual(mapping, {**ids,'ज':0xeffe,'म':0xefff})
        self.assertEqual([c.word for c in added], ['जम'])
        self.assertEqual(set(glyphs),{0xe000,0xe001,0xeffe,0xefff})

    def test_source_notices_are_copied_with_their_original_bytes(self):
        import gen_expanded

        source = CJK/'imported'
        expected = [source/'NOTICES.md', source/'SOURCES.json']
        expected.extend(path for path in (source/'licenses').rglob('*') if path.is_file())
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory)
            copy_notices = getattr(gen_expanded, 'copy_source_notices', None)
            self.assertTrue(callable(copy_notices), 'expanded assets have no source-notice copy step')
            digest = copy_notices(source, out)
            notices = out/'source-notices'
            actual = {path.relative_to(notices): path.read_bytes()
                      for path in notices.rglob('*') if path.is_file()}
            self.assertEqual(actual, {path.relative_to(source): path.read_bytes() for path in expected})
            self.assertEqual(digest, hashlib.sha256((source/'SOURCES.json').read_bytes()).hexdigest())


if __name__=='__main__':
    unittest.main()
