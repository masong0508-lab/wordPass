#!/usr/bin/env python3
"""Grow a published RU/UK WPD4 dictionary from pinned Hunspell sources.

The old words, common tiers and Ukrainian spelling masks are mandatory. Keep
published tile weights and password pools unchanged. Never replace a baseline
or claim a requested addition count if the source or memory budget falls short.
"""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct

import dict_v4 as d4
import tiles_v2 as t2
import pools_v2 as p2
from fetch_cyr_upstream import FILES, PIN, accept
from import_cyr_hunspell import (
    DEFAULT_BUDGET, UK_APOSTROPHES, apostrophe_paths, canonical_uk_apostrophe,
    normalize,
)
from hunspell import expand


def records(data, code):
    """Decode exact tile paths, original rarity tiers and spelling masks."""
    d4.verify(data)
    a = d4.alphabet(code)
    if tuple(a) != struct.unpack_from('<33I', data, 20):
        raise ValueError('baseline has the wrong alphabet')
    counts = struct.unpack_from('<18I', data, 20+4*len(a))
    off = 20+4*len(a)+72
    mask_at = len(data)-3*sum(counts) if data[5] & d4.UK_APOSTROPHE else None
    result = {}
    for n, count in enumerate(counts, 3):
        width = d4.rec_width(n, 6)
        for _ in range(count):
            value = int.from_bytes(data[off:off+width], 'big')
            off += width
            word = ''.join(chr(a[(value >> (width*8-(j+1)*6)) & 63]) for j in range(n))
            mask = 0
            if mask_at is not None:
                mask = int.from_bytes(data[mask_at:mask_at+3], 'little')
                mask_at += 3
            result[word] = (value & 1, mask)
    return result


def select_additions(old, eligible, count, budget, base_bytes, mask_bytes, seed):
    """Use cheapest reachable records first; seeded ordering within each length.

    WPD4 uses fixed record widths per length, so this finds a maximum-size
    addition within the available bytes, without manufacturing frequency ranks.
    """
    if count < 1 or budget < base_bytes or mask_bytes not in (0,3):
        raise ValueError('invalid addition or byte budget')
    groups = {}
    for w in eligible:
        if w not in old:
            groups.setdefault(d4.rec_width(len(w),6)+mask_bytes, []).append(w)
    rng = random.Random(seed)
    added = set()
    used = base_bytes
    for cost, group in sorted(groups.items()):
        group.sort()
        n = min(len(group), count-len(added), (budget-used)//cost)
        if n:
            added.update(rng.sample(group,n))
            used += n*cost
        if len(added)==count:
            break
    return added, used


def sha(data):
    return hashlib.sha256(data).hexdigest()


def run(code, source, baseline, out, requested=100000, budget=DEFAULT_BUDGET):
    source = Path(source)
    baseline = Path(baseline)
    out = Path(out)
    if baseline.resolve()==out.resolve() or out.exists():
        raise ValueError('choose a fresh output directory; never overwrite a published pack')
    paths = {}
    for kind,(name,pin) in FILES[code].items():
        paths[kind] = source/name
        accept(paths[kind].read_bytes(),pin)
    old_data = (baseline/'dict.bin').read_bytes()
    old_tiles = (baseline/'tiles.bin').read_bytes()
    old_pools = (baseline/'pools.bin').read_bytes()
    old = records(old_data,code)
    t2.verify(old_tiles,old_data)
    p2.verify(old_data,old_pools)
    manifest = json.loads((baseline/'SOURCE-MANIFEST.json').read_text())
    notice = (baseline/'LICENSE-SOURCE.txt').read_bytes()
    if (manifest['language']!=code or manifest['retained_word_count']!=len(old)
            or manifest['dictionary_source_sha256']!=sha(paths['dic'].read_bytes())
            or manifest['affix_source_sha256']!=sha(paths['aff'].read_bytes())
            or manifest['license_notice_sha256']!=sha(notice)
            or notice!=paths['notice'].read_bytes()):
        raise ValueError('baseline does not match pinned source and notices')
    print(code, 'expanding pinned source...', flush=True)
    forms = expand(str(paths['dic']),str(paths['aff']),allow_internal_apostrophes=code=='uk')
    idx = {cp:i for i,cp in enumerate(d4.alphabet(code))}
    words, apostrophized = set(), set()
    for form in forms:
        word = normalize(form,idx)
        if word is not None:
            words.add(word)
        if code=='uk' and any(c in form for c in UK_APOSTROPHES):
            apostrophized.add(canonical_uk_apostrophe(form))
    del forms
    spellings, collisions = apostrophe_paths(apostrophized,words) if code=='uk' else ({},0)
    words.update(spellings)
    # Do not introduce a word containing a tile the published bag cannot deal.
    weights = old_tiles[32+4*len(idx):32+5*len(idx)]
    allowed = {chr(cp) for cp,i in idx.items() if weights[i]}
    words = {w for w in words if all(c in allowed for c in w)}
    if not old.keys() <= words:
        raise ValueError('source no longer attests every published path')
    for word,(_,mask) in old.items():
        want = d4.project_uk(spellings[word])[1] if word in spellings else 0
        if want!=mask:
            raise ValueError('source spelling changed for '+word)
    mask_bytes = 3 if old_data[5] & d4.UK_APOSTROPHE else 0
    if code=='uk' and not mask_bytes:
        raise ValueError('use the released Ukrainian spelling-aware baseline')
    added, expected_bytes = select_additions(old,words,requested,budget,len(old_data),mask_bytes,
                                             0x20261130+(code=='uk'))
    merged = set(old)|added
    common = {w for w,(tier,_) in old.items() if tier==0}
    chosen_spellings = {w:spellings[w] for w in merged if w in spellings}
    new = d4.build(code,merged,common,chosen_spellings)
    actual = records(new,code)
    if (len(new)!=expected_bytes or len(new)>budget or len(actual)!=len(old)+len(added)
            or any(actual[w]!=v for w,v in old.items())
            or set(actual)-set(old)!=added or any(actual[w][0]!=1 for w in added)):
        raise ValueError('expansion failed preservation or size checks')
    t2.verify(old_tiles,new)
    p2.verify(new,old_pools)
    out.mkdir(parents=True,exist_ok=False)
    for name,data in [('dict.bin',new),('tiles.bin',old_tiles),('pools.bin',old_pools),('LICENSE-SOURCE.txt',notice)]:
        (out/name).write_bytes(data)
    extra = baseline/'THEME-EXTRAS.json'
    if extra.exists():
        (out/extra.name).write_bytes(extra.read_bytes())
    report = dict(code=code, requested_additions=requested, actual_additions=len(added),
                  target_met=len(added)==requested, baseline_words=len(old), total_words=len(actual),
                  source_commit=PIN, source_eligible_paths=len(words), old_dictionary_sha256=sha(old_data),
                  new_dictionary_sha256=sha(new), dictionary_bytes=len(new), dictionary_byte_budget=budget,
                  tiles_sha256=sha(old_tiles), pools_sha256=sha(old_pools), original_records_preserved=True,
                  common_tiers_preserved=True, new_records_rare=True, source_spelling_masks_preserved=True,
                  selection='shortest record widths first; deterministic seeded sampling within width; not frequency ranked',
                  status='experimental; requires linked ROM, emulator, checkpoint migration and native-speaker review')
    manifest.update(retained_word_count=len(actual),dictionary_bytes=len(new),
                    ukrainian_apostrophe_forms_retained=len(chosen_spellings),
                    ukrainian_apostrophe_forms_unrepresented=len(apostrophized)-len(chosen_spellings),
                    unranked_source_sampling_limit=len(actual),
                    unranked_source_sampling_policy=report['selection'],
                    expansion=report)
    (out/'SOURCE-MANIFEST.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
    (out/'EXPANSION-REPORT.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,ensure_ascii=False),flush=True)
    return report


def selftest():
    old={'АБВ':(0,0)}
    eligible={'АБВ','АБГ','АБД','АБДЕ','АБДЕЖ'}
    got, used = select_additions(old,eligible,2,17,10,0,42)
    assert got=={'АБГ','АБД'} and used==16
    got, used = select_additions(old,eligible,4,15,10,0,42)
    assert len(got)==1 and used==13
    data = d4.build('uk',{'МЯСО','ЇЖАК'},{'ЇЖАК'},{'МЯСО':'МʼЯСО'})
    assert records(data,'uk')=={'МЯСО':(1,2),'ЇЖАК':(0,0)}
    print('PRESERVING EXPANSION SELFTEST OK')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--selftest',action='store_true')
    p.add_argument('--code',choices=('ru','uk'))
    p.add_argument('--source',type=Path)
    p.add_argument('--baseline',type=Path)
    p.add_argument('--out',type=Path)
    p.add_argument('--add-words',type=int,default=100000)
    p.add_argument('--max-dict-bytes',type=int,default=DEFAULT_BUDGET)
    a=p.parse_args()
    if a.selftest:selftest()
    elif not all((a.code,a.source,a.baseline,a.out)):p.error('provide source, baseline, out and code')
    else:run(a.code,a.source,a.baseline,a.out,a.add_words,a.max_dict_bytes)
