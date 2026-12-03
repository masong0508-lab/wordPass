#!/usr/bin/env python3
"""Stage the two remaining audited Latin supplements from immutable CI artifacts.

The pinned payloads are the actual source-filtered outputs of run 46983110799.
The English additions were accepted by both US and UK Hunspell; Finnish
additions were checked by Voikko. Recheck exact source blobs, spelling
mappings, counts and baseline identity, without downloading another source.
"""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
from expand_latin_candidates import decode, eligible, sha
from expand_en_fi_candidates import EN_BLOBS, FI_BLOBS, SPELL_BLOBS, english_letters, english_forms, finnish_forms
from compact_latin import expand

EXPECTED={
    'en':(638,'5cc39a88b4b33105d5c89c87186fed75c03d107dd0801ab92394fbdb0218cd7a',
          '2b4566ab4ee06d69d600a525b2fcd0033cea56ec0740526f2c92eb18549a43eb'),
    'fi':(100000,'88b06c483a314c50fb893c65a13ccfc61d612a76041cdad4ee4e11c07ebacb36',
          'dd0ab17db6508d93c841b3f545a650a280f6a5c8dad788333826a739ed19ea7e'),
}
def folder_for(candidates,code):
    folder=candidates/code
    return folder if folder.is_dir() else candidates/f'wordPass-{code}-remaining-growth-candidate'

def validate(code,folder,base,pools,letters,payload=None):
    count,payload_sha,base_sha=EXPECTED[code]
    report=json.loads((folder/'REPORT.json').read_text())
    base=expand(base) if base[:4]==b'WPC3' else base
    old=decode(base)
    expected=(folder/'supplement.bin').read_bytes()
    if payload is None:payload=expected
    new=decode(payload)
    if (payload!=expected or sha(payload)!=payload_sha or sha(base)!=base_sha or
        report['language']!=code or report['baseline_sha256']!=base_sha or
        report['pools_sha256']!=sha(pools) or report['baseline_count']!=len(old) or
        report['supplement_sha256']!=payload_sha or report['supplement_bytes']!=len(payload) or
        report['added']!=count or len(new)!=count or report['target']!=100000 or
        report['target_met']!=(count==100000) or report['projected_total']!=len(old)+count or
        len(payload)>1024*1024 or old.keys()&new.keys() or set(new.values())!={1}):
        raise ValueError(code+': changed or overlapping candidate data')
    src=folder/'source'
    blobs={Path(path).name:blob for path,blob in (EN_BLOBS if code=='en' else FI_BLOBS).items()}
    if code=='en':
        for dialect,ids in SPELL_BLOBS.items():
            for name,blob in zip(('index.dic','index.aff','license'),ids):blobs[f'{dialect}/{name}']=blob
    for name,blob in blobs.items():
        raw=(src/name).read_bytes()
        actual=hashlib.sha1(f'blob {len(raw)}\0'.encode()+raw).hexdigest()
        if actual!=blob or report['source'][name]['sha256']!=sha(raw):
            raise ValueError(code+': changed source '+name)
    if code=='fi':
        for name in ('voikko-versions.txt','voikko-resource-hashes.json','libvoikko1-copyright.txt',
                     'voikko-fi-copyright.txt','python3-libvoikko-copyright.txt'):
            if not (src/name).stat().st_size:raise ValueError('missing Voikko provenance')
    seen=set();raw_forms=set()
    with gzip.open(folder/'surface-forms.tsv.gz','rt',encoding='utf8') as f:
        for line in f:
            word,raw=line.rstrip('\n').split('\t')
            if word in seen or word not in new or eligible(raw,old,letters)!=word:
                raise ValueError(code+': invalid source spelling mapping')
            seen.add(word);raw_forms.add(raw)
    if seen!=new.keys():raise ValueError(code+': incomplete source mapping')
    source_forms=english_forms(src/'words_alpha.txt') if code=='en' else finnish_forms(src/'fi_full.txt')
    for raw in source_forms:
        raw_forms.discard(raw)
        if not raw_forms:break
    if raw_forms:raise ValueError(code+': source-attestation mismatch')
    return dict(base_words=len(old),supplemental_words=count,words=len(old)+count,
                supplement_sha256=payload_sha,supplement_mode='Classic full library and Word Hunt')

def stage(candidates,lang_root,data_root):
    validated=[]
    for code in EXPECTED:
        folder=folder_for(candidates,code)
        source=data_root if code=='en' else lang_root/'fi'
        base=(source/'dict.bin').read_bytes();pools=(source/'pools.bin').read_bytes()
        letters=english_letters() if code=='en' else (source/'letters.bin').read_bytes()
        payload=(folder/'supplement.bin').read_bytes()
        summary=validate(code,folder,base,pools,letters,payload)
        target=lang_root/'en-extra.bin' if code=='en' else lang_root/'fi'/'supplement.bin'
        validated.append((target,payload))
        print(code,summary,flush=True)
    for path,payload in validated:path.write_bytes(payload)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--candidates',type=Path,required=True)
    p.add_argument('--lang-root',type=Path,required=True)
    p.add_argument('--data-root',type=Path,default=Path('data'))
    a=p.parse_args()
    stage(a.candidates,a.lang_root,a.data_root)
