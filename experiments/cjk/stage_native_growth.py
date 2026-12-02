#!/usr/bin/env python3
"""Validate sourced native candidates and prepare an opt-in ROM supplement set.

Only the separately generated CJX2 records are staged. No base dictionary,
password, glyph, or published record ID is changed. Candidate shortfalls are
reported rather than filled with synthetic entries. The standard ROM never
consumes this directory.
"""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import shutil

from pack_format import decode_pack, require
from stream_pack import encode, LONG_UNITS, MAX_WORDS, MAX_BYTES

LOCALES=('zh-Hans','zh-Hant','ja','ko','hi','id','tr','el')
ROOT=Path(__file__).resolve().parent
MAX_TOTAL_BYTES=256*1024*1024

def digest(data):
    return hashlib.sha256(data).hexdigest()

def file_digest(path):
    with path.open('rb') as f:
        h=hashlib.sha256()
        for chunk in iter(lambda:f.read(1024*1024),b''):
            h.update(chunk)
    return h.hexdigest()

def load(path):
    return json.loads(path.read_text(encoding='utf-8'))

def source_rows(path):
    with gzip.open(path,'rt',encoding='utf-8') as f:
        for line in f:
            fields=line.rstrip('\n').split('\t')
            require(len(fields)==4 and bool(fields[3]),'invalid source row')
            yield tuple(fields)

def stage(base_root,candidates,out):
    # Pillow/locale shaping dependencies are needed only on the intake host,
    # not in the ARM toolchain container verifying the staged output.
    from import_lexicons import units_for
    import growth_spell_candidates as spelling
    require(not out.exists(),'fresh output directory required')
    base_manifest=load(base_root/'EXPANDED-MANIFEST.json')
    provenance=load(ROOT/'imported/SOURCES.json')['sources']
    require(base_manifest.get('format')=='CJK2','expected CJK2 base manifest')
    entries=[];payloads=[]
    for index,locale in enumerate(LOCALES):
        folder=candidates/f'wordPass-{locale}-remaining-growth-candidate-cjx2'
        if not folder.is_dir():folder=candidates/locale
        report=load(folder/'REPORT.json')
        prior=base_manifest['locales'][index]
        base=(base_root/f'{index}.bin').read_bytes()
        base_sha=digest(base)
        require(prior['language']==locale and prior['sha256']==base_sha,'base manifest mismatch: '+locale)
        decoded=decode_pack(base)
        baseline=len(decoded['records'])
        require(prior['records']==baseline and report['language']==locale and
                report['baseline']==baseline and report['baseline_sha256']==base_sha,'candidate base mismatch: '+locale)
        src=next(p for p in provenance if locale in p['locales'])
        require(report['source_url']==src['url'] and report['source_license']==src['license'] and
                report['source_license_url']==src['license_url'] and
                file_digest(folder/'source.gz')==report['source_sha256'],'source provenance mismatch: '+locale)
        rows_path=folder/'source-rows.tsv.gz'
        require(file_digest(rows_path)==report['source_rows_sha256'],'source rows checksum mismatch: '+locale)
        require(report['candidate_format']=='CJX2' and report['candidate_max_units']==LONG_UNITS,'wrong candidate format')
        require(type(report['added']) is int and 0<=report['added']<=MAX_WORDS,'invalid candidate count')
        require(report['requested_total']==200000 and report['target']==max(0,200000-baseline) and
                report['added']<=report['target'] and report['projected_total']==baseline+report['added'] and
                report['shortfall']==report['target']-report['added'] and
                report['target_met']==(report['shortfall']==0),'inconsistent target report')
        records=[];crosschecked={};dealt={cp for tiles,_,_ in decoded['records'] for cp in tiles}
        mapping=prior.get('tile_map',{})
        for word,reading,meaning,sid in source_rows(rows_path):
            units=units_for(locale,word,max_units=LONG_UNITS)
            require(bool(units),'invalid source spelling: '+locale)
            tiles=tuple(mapping.get(u,0) for u in units) if locale=='hi' else tuple(map(ord,units))
            require(all(cp in dealt for cp in tiles),'undealable spelling: '+locale)
            if sid.startswith('hunspell-'):
                require(word not in crosschecked,'duplicate spelling source row')
                crosschecked[word]=(reading,meaning,sid)
            records.append((tiles,reading,meaning))
            require(len(records)<=report['added'],'extra source rows')
        require(len(records)==report['added'],'source count mismatch')
        spell_report=report.get('spelling_sources',{})
        require(len(crosschecked)==report.get('selected_crosschecked_spellings',0),'crosschecked count mismatch')
        if spell_report:
            require(locale in spelling.PINS,'unsupported supplemental spelling source')
            spelling.verify_selected(locale,folder/'spelling-sources',spell_report,crosschecked)
        else:
            require(not crosschecked,'missing spelling provenance')
        path=folder/f'{index}.cjx'
        payload=b''
        if records:
            require(0<path.stat().st_size<=MAX_BYTES,'candidate size invalid')
            payload=path.read_bytes()
            require(payload==encode(base,records,index,LONG_UNITS),'candidate does not reproduce from mapped source rows: '+locale)
            require(report['supplement_sha256']==digest(payload),'candidate checksum mismatch')
        else:
            require(not path.exists() and report['supplement_sha256'] is None,'unexpected empty candidate payload')
        require(len(payload)==report['supplement_bytes'],'candidate bytes mismatch')
        long_count=sum(len(tiles)>6 for tiles,_,_ in records)
        require(long_count==report['selected_long_records'],'long-word count mismatch')
        entries.append(dict(language=locale,index=index,baseline=baseline,base_sha256=base_sha,
                            added=len(records),total=baseline+len(records),shortfall=max(0,200000-baseline-len(records)),
                            long_records=long_count,crosschecked_spellings=len(crosschecked),
                            spelling_sources=spell_report,supplement_bytes=len(payload),
                            supplement_sha256=digest(payload) if payload else None,
                            source_sha256=report['source_sha256'],source_url=src['url'],source_license=src['license'],
                            source_license_url=src['license_url'],source_rows_sha256=report['source_rows_sha256']))
        payloads.append((index,folder,path if records else None))
    total=sum(e['supplement_bytes'] for e in entries)
    require(total<=MAX_TOTAL_BYTES,'supplements alone exceed the entire growth ROM ceiling')
    out.mkdir(parents=True)
    for index,folder,path in payloads:
        if path:shutil.copyfile(path,out/path.name)
        notice=out/'provenance'/LOCALES[index]
        notice.mkdir(parents=True)
        for name in ('REPORT.json','source-rows.tsv.gz'):
            shutil.copyfile(folder/name,notice/name)
        shutil.copytree(folder/'licenses',notice/'licenses')
        if (folder/'spelling-sources').is_dir():
            # Preserve pinned attribution and source files with the candidate, not in the ROM.
            shutil.copytree(folder/'spelling-sources',notice/'spelling-sources')
    manifest=dict(format='CJX2',requested_per_language=200000,locales=entries,supplement_bytes=total,
                  total_records=sum(e['total'] for e in entries),
                  status='structurally verified source-intake candidate; not a ROM or editorial certification')
    (out/'NATIVE-GROWTH-MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(manifest,indent=2))

def verify(base_root,staged):
    manifest=load(staged/'NATIVE-GROWTH-MANIFEST.json')
    require(manifest.get('format')=='CJX2' and len(manifest['locales'])==len(LOCALES),'invalid growth manifest')
    expected=set()
    for index,locale in enumerate(LOCALES):
        row=manifest['locales'][index]
        require(row['language']==locale and row['index']==index,'growth locale order mismatch')
        require(file_digest(base_root/f'{index}.bin')==row['base_sha256'],'wrong base for '+locale)
        if row['added']:
            name=f'{index}.cjx';path=staged/name
            require(0<path.stat().st_size==row['supplement_bytes']<=MAX_BYTES and
                    file_digest(path)==row['supplement_sha256'],'changed supplement: '+locale)
            expected.add(name)
        else:require(row['supplement_bytes']==0 and row['supplement_sha256'] is None,'bad empty supplement')
    require({p.name for p in staged.glob('*.cjx')}==expected,'unexpected supplement file')
    require(sum(e['supplement_bytes'] for e in manifest['locales'])==manifest['supplement_bytes']<=MAX_TOTAL_BYTES,'growth byte budget mismatch')
    return manifest

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base',type=Path,required=True)
    p.add_argument('--candidates',type=Path)
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--verify-only',action='store_true')
    a=p.parse_args()
    if a.verify_only:verify(a.base,a.out)
    elif a.candidates:stage(a.base,a.candidates,a.out)
    else:p.error('--candidates required for staging')
