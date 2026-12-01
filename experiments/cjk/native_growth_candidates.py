#!/usr/bin/env python3
"""Make candidate CJX1 supplements, keeping the published packs immutable.

Use the original source policy and a retained, SHA-256-identified snapshot.
Only tiles that can already be dealt and readings that can already be rendered
are eligible. The requested target is not a license to invent short words.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import shutil

from import_lexicons import Candidate, LOCALES, ROOT, source_rows, units_for, write_rows, sha256
from pack_format import decode_pack, encode_v2, metadata_bytes
from stream_pack import encode, tile_ok


def choose(locale, base, rows, mapping, target):
    index = LOCALES.index(locale)
    known = {tiles for tiles, _, _ in base['records']}
    dealt = {cp for tiles in known for cp in tiles}
    glyphs = {cp for cp, bits in base['glyphs'].items() if any(bits)}
    used = set(known)
    added, records, rejected = [], [], Counter()
    for row in rows:
        units = units_for(locale, row.word)
        if not units or not row.source_id or any(c in row.source_id for c in '\t\r\n'):
            rejected['shape_or_source_id'] += 1
            continue
        tiles = tuple(mapping.get(u, 0) for u in units) if locale == 'hi' else tuple(map(ord, units))
        if tiles in used:
            rejected['base_or_duplicate'] += 1
            continue
        if any(cp not in dealt or cp not in glyphs or not tile_ok(index, cp) for cp in tiles):
            rejected['new_tile_required'] += 1
            continue
        if any(ord(c) >= 128 and ord(c) not in glyphs for c in row.reading):
            rejected['new_reading_glyph_required'] += 1
            continue
        try:
            metadata_bytes(row.reading, row.meaning)
        except ValueError:
            rejected['metadata'] += 1
            continue
        used.add(tiles)
        records.append((tiles, row.reading, row.meaning))
        added.append(row)
        if len(added) == target:
            break
    return added, records, rejected


def build(locale, base_root, snapshot, expected_sha, out, target):
    if out.exists() or not 1 <= target <= 100000:
        raise ValueError('fresh output and target 1..100000 required')
    idx = LOCALES.index(locale)
    manifest = json.loads((base_root/'EXPANDED-MANIFEST.json').read_text())
    prior = manifest['locales'][idx]
    base_bytes = (base_root/f'{idx}.bin').read_bytes()
    if prior['language'] != locale or prior['sha256'] != hashlib.sha256(base_bytes).hexdigest():
        raise ValueError('baseline does not match its published manifest')
    base = decode_pack(base_bytes)
    if prior['records'] != len(base['records']):
        raise ValueError('baseline count mismatch')
    if sha256(snapshot) != expected_sha:
        raise ValueError('source snapshot SHA-256 mismatch')
    provenance = next(s for s in json.loads((ROOT/'imported/SOURCES.json').read_text())['sources'] if locale in s['locales'])
    rows, records, rejected = choose(locale, base, source_rows(locale, snapshot), prior.get('tile_map', {}), target)
    out.mkdir(parents=True)
    write_rows(out/'source-rows.tsv.gz', rows)
    if records:
        payload = encode(base_bytes, records, idx)
        (out/f'{idx}.cjx').write_bytes(payload)
    else:
        payload = b''
    report = dict(language=locale, baseline=len(base['records']), baseline_sha256=prior['sha256'],
                  source_url=provenance['url'], source_sha256=expected_sha,
                  matches_previous_snapshot=expected_sha==provenance['sha256_gzip'],
                  source_license=provenance['license'], source_license_url=provenance['license_url'],
                  added=len(records), target=target, target_met=len(records)==target,
                  projected_total=len(base['records'])+len(records), rejected=dict(rejected),
                  supplement_sha256=hashlib.sha256(payload).hexdigest() if payload else None,
                  supplement_bytes=len(payload), source_rows_sha256=sha256(out/'source-rows.tsv.gz'),
                  status='candidate only; new glyphs and longer words require a separate engine change')
    (out/'REPORT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    # Preserve the exact acquired source and the existing attribution notices.
    shutil.copyfile(snapshot,out/'source.gz')
    shutil.copytree(ROOT/'imported/licenses',out/'licenses')
    print(json.dumps(report,ensure_ascii=False,indent=2),flush=True)


def selftest():
    raw = encode_v2([((97,98),'ab','base')],{97:(1,)*16,98:(1,)*16,99:(1,)*16},[(97,)],bytes(950))
    base = decode_pack(raw)
    rows = [Candidate(w,w,m,s) for w,m,s in [('ab','base','1'),('ba','new','2'),('ba','duplicate','3'),('bc','not dealt','4'),('aaa','new','5'),('a','short','6')]]
    selected, records, rejected = choose('id',base,rows,{},100000)
    assert [r.word for r in selected]==['ba','aaa'] and len(records)==2
    assert rejected=={'base_or_duplicate':2,'new_tile_required':1,'shape_or_source_id':1}
    assert encode(raw,records,5).startswith(b'CJX1')
    print('NATIVE CANDIDATE QA: duplicate, dealt glyph, length, source and target-shortfall policy')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--selftest',action='store_true')
    p.add_argument('--locale',choices=LOCALES)
    p.add_argument('--base',type=Path)
    p.add_argument('--snapshot',type=Path)
    p.add_argument('--snapshot-sha256')
    p.add_argument('--out',type=Path)
    p.add_argument('--target',type=int,default=100000)
    a=p.parse_args()
    if a.selftest:selftest()
    elif not all((a.locale,a.base,a.snapshot,a.snapshot_sha256,a.out)):p.error('supply locale, base, exact source snapshot/hash and output')
    else:build(a.locale,a.base,a.snapshot,a.snapshot_sha256,a.out,a.target)
