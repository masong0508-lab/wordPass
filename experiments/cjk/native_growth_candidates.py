#!/usr/bin/env python3
"""Make candidate CJX1 supplements, keeping the published packs immutable.

Use the original source policy and a retained, SHA-256-identified snapshot.
Only tiles that can already be dealt and readings that can already be rendered
are eligible. The requested target is not a license to invent short words.
"""
import argparse
from collections import Counter
import hashlib
from itertools import chain
import json
from pathlib import Path
import shutil

from import_lexicons import Candidate, LOCALES, ROOT, source_rows, units_for, write_rows, sha256
from pack_format import decode_pack, encode_v2, metadata_bytes
from stream_pack import HEADER, ENTRY, LONG_ENTRY, LONG_UNITS, MAX_BYTES, MAX_WORDS, encode, tile_ok
from growth_attested_forms import FORM_LOCALES, source_forms, selftest as form_selftest
import growth_spell_candidates as spelling


def additional_target(baseline, target, total_target=None):
    """Resolve a requested absolute floor against the actual pinned base."""
    if total_target is not None:
        if total_target < 1:
            raise ValueError('total target must be positive')
        target = max(0, total_target - baseline)
    if not 0 <= target <= MAX_WORDS:
        raise ValueError(f'supplement target must be 0..{MAX_WORDS}')
    return target


def choose(locale, base, rows, mapping, target, max_units=6):
    if max_units not in (6,LONG_UNITS):
        raise ValueError('unsupported candidate width')
    stride = ENTRY.size if max_units==6 else LONG_ENTRY.size
    budget = MAX_BYTES-HEADER.size
    index = LOCALES.index(locale)
    known = {tiles for tiles, _, _ in base['records']}
    dealt = {cp for tiles in known for cp in tiles}
    glyphs = {cp for cp, bits in base['glyphs'].items() if any(bits)}
    used = set(known)
    added, records, rejected = [], [], Counter()
    if target == 0:
        return added, records, rejected
    for row in rows:
        units = units_for(locale, row.word, max_units=max_units)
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
            meta = metadata_bytes(row.reading, row.meaning)
        except ValueError:
            rejected['metadata'] += 1
            continue
        cost = stride+len(meta)
        if cost>budget:
            rejected['supplement_storage_budget'] += 1
            continue
        budget -= cost
        used.add(tiles)
        records.append((tiles, row.reading, row.meaning))
        added.append(row)
        if len(added) == target:
            break
    return added, records, rejected


def short_candidates(locale, rows, long_words, max_units=6):
    """Inventory long spellings, offering only the requested width to the candidate pack."""
    for row in rows:
        units = units_for(locale, row.word, max_units=36)
        if not units or not row.source_id or any(c in row.source_id for c in '\t\r\n'):
            continue
        if len(units)>6:
            long_words.setdefault(row.word, (len(units), row))
        if len(units)<=max_units:
            yield row


def build(locale, base_root, snapshot, expected_sha, out, target, total_target=None, max_units=6, include_forms=False, include_spelling=False):
    if out.exists():
        raise ValueError('fresh output required')
    idx = LOCALES.index(locale)
    manifest = json.loads((base_root/'EXPANDED-MANIFEST.json').read_text())
    prior = manifest['locales'][idx]
    base_bytes = (base_root/f'{idx}.bin').read_bytes()
    if prior['language'] != locale or prior['sha256'] != hashlib.sha256(base_bytes).hexdigest():
        raise ValueError('baseline does not match its published manifest')
    base = decode_pack(base_bytes)
    if prior['records'] != len(base['records']):
        raise ValueError('baseline count mismatch')
    target = additional_target(len(base['records']), target, total_target)
    if sha256(snapshot) != expected_sha:
        raise ValueError('source snapshot SHA-256 mismatch')
    provenance = next(s for s in json.loads((ROOT/'imported/SOURCES.json').read_text())['sources'] if locale in s['locales'])
    out.mkdir(parents=True)
    extra_sources={}
    long_words = {}
    headwords = source_rows(locale, snapshot, max_units=36)
    use_forms = include_forms and locale in FORM_LOCALES
    source = chain(headwords, source_forms(locale,snapshot)) if use_forms else headwords
    if include_spelling and locale in spelling.PINS:
        extra_sources=spelling.fetch(locale,out/'spelling-sources')
        # Prefer every real definition from the primary source before spelling-only entries.
        source=chain(source,spelling.source_rows(locale,out/'spelling-sources'))
    candidates = short_candidates(locale, source, long_words, max_units)
    rows, records, rejected = choose(locale, base, candidates, prior.get('tile_map', {}), target, max_units)
    # Complete the inventory even if the playable candidate quota is met early.
    for _ in candidates:
        pass
    write_rows(out/'source-rows.tsv.gz', rows)
    write_rows(out/'long-word-inventory.tsv.gz', (row for _, row in long_words.values()))
    long_lengths = Counter(length for length, _ in long_words.values())
    if records:
        payload = encode(base_bytes, records, idx, max_units)
        (out/f'{idx}.cjx').write_bytes(payload)
    else:
        payload = b''
    report = dict(language=locale, baseline=len(base['records']), baseline_sha256=prior['sha256'],
                  source_url=provenance['url'], source_sha256=expected_sha,
                  matches_previous_snapshot=expected_sha==provenance['sha256_gzip'],
                  source_license=provenance['license'], source_license_url=provenance['license_url'],
                  added=len(records), target=target, target_met=len(records)==target,
                  candidate_format='CJX1' if max_units==6 else 'CJX2',
                  candidate_max_units=max_units, selected_long_records=sum(len(tiles)>6 for tiles,_,_ in records),
                  attested_forms_enabled=use_forms,
                  selected_attested_forms=sum(';lemma=' in row.source_id for row in rows),
                  spelling_sources=extra_sources,
                  selected_crosschecked_spellings=sum(row.source_id.startswith('hunspell-') for row in rows),
                  spelling_only_entries_note='Exact source spelling and corpus evidence; no invented definition',
                  projected_total=len(base['records'])+len(records),
                  requested_total=total_target if total_target is not None else len(base['records'])+target,
                  shortfall=target-len(records), rejected=dict(rejected),
                  long_word_inventory_count=len(long_words),
                  long_word_inventory_by_units=dict(sorted(long_lengths.items())),
                  long_word_inventory_sha256=sha256(out/'long-word-inventory.tsv.gz'),
                  long_word_inventory_status='source-attested 7..36 tile spellings; not all glyph-validated; overlaps candidate selection; never add inventory count to projected total',
                  supplement_sha256=hashlib.sha256(payload).hexdigest() if payload else None,
                  supplement_bytes=len(payload), source_rows_sha256=sha256(out/'source-rows.tsv.gz'),
                  status='candidate only; no verified ROM; extended glyphs and frontend require integration')
    (out/'REPORT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    # Preserve the exact acquired source and the existing attribution notices.
    shutil.copyfile(snapshot,out/'source.gz')
    shutil.copytree(ROOT/'imported/licenses',out/'licenses')
    print(json.dumps(report,ensure_ascii=False,indent=2),flush=True)


def selftest():
    form_selftest()
    spelling.selftest()
    raw = encode_v2([((97,98),'ab','base')],{97:(1,)*16,98:(1,)*16,99:(1,)*16},[(97,)],bytes(950))
    base = decode_pack(raw)
    rows = [Candidate(w,w,m,s) for w,m,s in [('ab','base','1'),('ba','new','2'),('ba','duplicate','3'),('bc','not dealt','4'),('aaa','new','5'),('a','short','6')]]
    selected, records, rejected = choose('id',base,rows,{},100000)
    assert [r.word for r in selected]==['ba','aaa'] and len(records)==2
    assert rejected=={'base_or_duplicate':2,'new_tile_required':1,'shape_or_source_id':1}
    assert encode(raw,records,5).startswith(b'CJX1')
    longer = Candidate('permainan','permainan','game','7')
    assert units_for('id',longer.word) is None
    assert len(units_for('id',longer.word,max_units=20)) == 9
    inventory = {}
    assert list(short_candidates('id',[rows[0],longer,longer],inventory)) == [rows[0]]
    assert inventory == {'permainan':(9,longer)}
    long_test=Candidate('abababa','abababa','synthetic QA only','8')
    selected_long, long_records, _=choose('id',base,[long_test],{},1,LONG_UNITS)
    assert selected_long==[long_test] and encode(raw,long_records,5,LONG_UNITS).startswith(b'CJX2')
    assert not choose('id',base,[long_test],{},1)[0]
    assert additional_target(25000, 100000, 200000) == 175000
    assert additional_target(6027, 100000, 200000) == 193973
    assert additional_target(201000, 100000, 200000) == 0
    assert additional_target(25000, 100000) == 100000
    assert choose('id',base,rows,{},0) == ([], [], Counter())
    try: additional_target(1, 100000, MAX_WORDS+2)
    except ValueError: pass
    else: raise AssertionError('oversized supplement target accepted')
    print('NATIVE CANDIDATE QA: duplicate, dealt glyph, length, source and absolute target-shortfall policy')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--selftest',action='store_true')
    p.add_argument('--locale',choices=LOCALES)
    p.add_argument('--base',type=Path)
    p.add_argument('--snapshot',type=Path)
    p.add_argument('--snapshot-sha256')
    p.add_argument('--out',type=Path)
    targets=p.add_mutually_exclusive_group()
    targets.add_argument('--target',type=int,default=100000,help='additional records (legacy mode)')
    targets.add_argument('--total-target',type=int,help='minimum combined base and supplement records')
    p.add_argument('--max-units',type=int,choices=(6,LONG_UNITS),default=6)
    p.add_argument('--include-attested-forms',action='store_true',help='append explicit unambiguous grammatical forms in supported Kaikki locales')
    p.add_argument('--include-spelling-sources',action='store_true',help='add pinned Greek/Turkish/Hindi corpus-corroborated spellings after primary definitions')
    a=p.parse_args()
    if a.selftest:selftest()
    elif not all((a.locale,a.base,a.snapshot,a.snapshot_sha256,a.out)):p.error('supply locale, base, exact source snapshot/hash and output')
    else:build(a.locale,a.base,a.snapshot,a.snapshot_sha256,a.out,a.target,a.total_target,a.max_units,a.include_attested_forms,a.include_spelling_sources)
