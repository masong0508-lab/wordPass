#!/usr/bin/env python3
"""Verify publication checks for the actual native NitroFS bytes."""
import gzip
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import unittest

import audit_rom_languages as audit


ARCHIVE = Path(__file__).resolve().parents[2]/'experiments/cjk/imported/baseline'
TILES = {'zh-Hans':'土木', 'zh-Hant':'文字', 'ja':'日本', 'ko':'한국',
         'hi':'\ue000\ue001', 'id':'ab', 'tr':'aç', 'el':'αβ'}


def checked_header(magic, payload):
    checksum = 2166136261
    for byte in payload:
        checksum = ((checksum ^ byte) * 16777619) & 0xffffffff
    return struct.pack('<4sHHHHI', magic, 1, 2, 1, 0, checksum)


def bitmaps(tiles):
    glyphs = b''.join(struct.pack('<17H', tile, 0x8000, *([0]*15)) for tile in sorted(tiles))
    return glyphs + struct.pack('<15H', tiles[0], *([0]*14)) + bytes(950)


def expanded_pack(letters, meaning=b'meaning'):
    tiles = tuple(map(ord, letters))
    metadata = b'\0' + meaning + b'\0'
    record = struct.pack('<6HBB', *tiles, 0, 0, 0, 0, 2, 0)
    indexes = struct.pack('<HII', 0, 0, len(metadata))
    payload = record + indexes + bitmaps(tiles) + metadata
    return checked_header(b'CJK2', payload) + struct.pack('<II', len(metadata), 0) + payload


def legacy_pack(reading=b'ab', meaning=b'meaning', unused=0):
    tiles = (97, 98)
    record = struct.pack('<6HBx31s31s', *tiles, unused, 0, 0, 0, 2, reading, meaning)
    payload = record + bitmaps(tiles)
    return checked_header(b'CJK1', payload) + payload


def native_rom(packs):
    """Minimal ROM with 0.bin ... 7.bin under cjk in its NitroFS."""
    root_entries = b'\x83cjk\x01\xf0\0'
    cjk_entries = b''.join(b'\x05' + f'{i}.bin'.encode('ascii') for i in packs) + b'\0'
    fnt = struct.pack('<IHHIHH', 16, 0, 2, 16+len(root_entries), 0, 0xf000)
    fnt += root_entries + cjk_entries
    fat_offset = 0x80 + len(fnt)
    fat_end = offset = fat_offset + 8*len(packs)
    fat = bytearray()
    for pack in packs.values():
        fat += struct.pack('<II', offset, offset+len(pack))
        offset += len(pack)
    header = bytearray(0x80)
    struct.pack_into('<4I', header, 0x40, len(header), len(fnt), fat_offset, fat_end-fat_offset)
    return bytes(header) + fnt + fat + b''.join(packs.values())


class ExpandedRomTests(unittest.TestCase):
    def setUp(self):
        self.packs = {i: expanded_pack(letters) for i, letters in enumerate(TILES.values())}
        self.entries = [{'language': locale, 'records': 1,
                         'sha256': hashlib.sha256(self.packs[i]).hexdigest()}
                        for i, locale in enumerate(TILES)]
        self.manifest = {'format': 'CJK2', 'locales': self.entries}

    def check_packs(self, manifest, expected=21):
        with tempfile.TemporaryDirectory() as directory:
            manifest_path = None
            if manifest is not None:
                manifest_path = Path(directory)/'EXPANDED-MANIFEST.json'
                manifest_path.write_text(json.dumps(manifest), encoding='utf-8')
            return audit.audit_native_packs(audit.nitro(native_rom(self.packs)), expected, manifest_path)

    def test_all_eight_manifest_entries_match_embedded_packs(self):
        report = self.check_packs(self.manifest)
        self.assertEqual(tuple(report), tuple(TILES))
        self.assertTrue(all(entry['format'] == 2 and entry['words'] == 1 for entry in report.values()))

    def test_published_cjk1_requires_no_expanded_manifest(self):
        self.packs = {i: gzip.decompress((ARCHIVE/f'{i}.bin.gz').read_bytes()) for i in range(8)}
        for expected in (16, 20, 21):
            with self.subTest(expected=expected):
                report = self.check_packs(None, expected)
                self.assertEqual(tuple(report), tuple(TILES)[:expected-13])
                self.assertTrue(all(entry['format'] == 1 for entry in report.values()))

    def test_archived_cjk1_replacement_rejected_even_with_matching_digest_and_count(self):
        published = gzip.decompress((ARCHIVE/'0.bin.gz').read_bytes())
        self.packs[0] = published
        self.entries[0].update(records=252, sha256=hashlib.sha256(published).hexdigest())
        with self.assertRaisesRegex(ValueError, 'zh-Hans.*CJK2'):
            self.check_packs(self.manifest)

    def test_replacement_with_a_valid_cjk2_pack_fails_digest_check(self):
        self.packs[0] = expanded_pack(TILES['zh-Hans'], b'replacement')
        with self.assertRaisesRegex(ValueError, 'zh-Hans.*SHA-256'):
            self.check_packs(self.manifest)

    def test_incorrect_manifest_count_rejected_with_matching_digest(self):
        self.entries[0]['records'] = 2
        with self.assertRaisesRegex(ValueError, 'zh-Hans.*record count'):
            self.check_packs(self.manifest)

    def test_duplicate_manifest_locale_rejected(self):
        self.entries[-1] = self.entries[0].copy()
        with self.assertRaisesRegex(ValueError, 'duplicate.*zh-Hans'):
            self.check_packs(self.manifest)

    def test_missing_manifest_locale_rejected(self):
        self.entries.pop()
        with self.assertRaisesRegex(ValueError, 'missing.*el'):
            self.check_packs(self.manifest)

    def test_wrong_manifest_locale_rejected(self):
        self.entries[-1]['language'] = 'ko-KR'
        with self.assertRaisesRegex(ValueError, 'unexpected.*ko-KR'):
            self.check_packs(self.manifest)

    def test_missing_embedded_pack_rejected(self):
        del self.packs[7]
        with self.assertRaisesRegex(ValueError, 'missing.*cjk/7.bin'):
            self.check_packs(self.manifest)

    def test_wrong_manifest_format_rejected(self):
        self.manifest['format'] = 'CJK1'
        with self.assertRaisesRegex(ValueError, 'manifest.*CJK2'):
            self.check_packs(self.manifest)

    def test_locale_digests_are_bound_to_the_canonical_rom_paths(self):
        self.packs[0], self.packs[1] = self.packs[1], self.packs[0]
        with self.assertRaisesRegex(ValueError, 'zh-Hans.*SHA-256'):
            self.check_packs(self.manifest)

    def test_expanded_manifest_requires_21_language_mode(self):
        with self.assertRaisesRegex(ValueError, '21 languages'):
            self.check_packs(self.manifest, 20)


class NativeGrowthAuditTests(unittest.TestCase):
    def setUp(self):
        from stream_pack import encode
        self.files={f'cjk/{i}.bin':expanded_pack(letters) for i,letters in enumerate(TILES.values())}
        self.rows=[]
        for i,locale in enumerate(TILES):
            base=self.files[f'cjk/{i}.bin']
            # Synthetic fixture only: production artifacts must come from source intake.
            a,b=map(ord,TILES[locale])
            raw=encode(base,[((b,a),'','fixture'),((a,b,a,b,a,b,a),'','long fixture')],i,20)
            self.files[f'cjk/{i}.cjx']=raw
            self.rows.append(dict(language=locale,index=i,baseline=1,base_sha256=hashlib.sha256(base).hexdigest(),
                                  added=2,total=3,shortfall=199997,long_records=1,
                                  supplement_bytes=len(raw),supplement_sha256=hashlib.sha256(raw).hexdigest()))
    def check(self):
        report=audit.audit_native_packs(self.files,21)
        manifest={'format':'CJX2','locales':self.rows,
                  'supplement_bytes':sum(r['supplement_bytes'] for r in self.rows),
                  'total_records':sum(r['total'] for r in self.rows)}
        with tempfile.TemporaryDirectory() as directory:
            p=Path(directory)/'NATIVE-GROWTH-MANIFEST.json'
            p.write_text(json.dumps(manifest))
            audit.audit_native_growth(self.files,report,p)
        return report
    def test_all_eight_supplements_count_distinct_words(self):
        report=self.check()
        self.assertEqual(sum(r['words'] for r in report.values()),24)
        self.assertTrue(all(r['long_supplement_words']==1 and r['target_shortfall']==199997 for r in report.values()))
    def test_changed_embedded_supplement_rejected(self):
        p='cjk/5.cjx'
        self.files[p]=self.files[p][:-1]+b'X'
        with self.assertRaisesRegex(ValueError,'differs from staged'):
            self.check()
    def test_extra_supplement_rejected(self):
        self.files['cjk/8.cjx']=self.files['cjk/5.cjx']
        with self.assertRaisesRegex(ValueError,'unexpected embedded'):
            self.check()
    def test_malformed_key_rejected_even_with_fresh_checksums(self):
        p='cjk/5.cjx';raw=bytearray(self.files[p])
        # Make the first record overlap the published word, with a valid payload checksum.
        raw[20:60]=struct.pack('<20H',97,98,*([0]*18))
        from pack_format import checksum
        struct.pack_into('<I',raw,16,checksum(memoryview(raw)[20:]))
        self.files[p]=bytes(raw)
        self.rows[5]['supplement_sha256']=hashlib.sha256(raw).hexdigest()
        with self.assertRaisesRegex(ValueError,'duplicate supplement'):
            self.check()


class LegacyNativeAuditTests(unittest.TestCase):
    def test_valid_legacy_and_optional_expanded_reading(self):
        self.assertEqual(audit.native(legacy_pack(), 'id')['format'], 1)
        self.assertEqual(audit.native(expanded_pack('ab'), 'id')['format'], 2)

    def test_legacy_text_must_be_nonempty_and_printable(self):
        for field in ('reading', 'meaning'):
            for bad_text in (b'', b'a\x01b', b'a\x7fb'):
                with self.subTest(field=field, text=bad_text), self.assertRaisesRegex(ValueError, field):
                    audit.native(legacy_pack(**{field: bad_text}), 'id')

    def test_legacy_unused_tile_ids_must_be_zero(self):
        with self.assertRaisesRegex(ValueError, 'unused tile'):
            audit.native(legacy_pack(unused=97), 'id')


if __name__ == '__main__':
    unittest.main()
