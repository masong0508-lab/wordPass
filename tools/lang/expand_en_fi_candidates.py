#!/usr/bin/env python3
"""Source-checked English and Finnish candidates; never modify a shipping pack."""
import argparse
import contextlib
import gzip
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import urllib.request

from expand_latin_candidates import PIN, SpellChecker, decode, eligible, encode, select, sha
from long_inventory import collect_long, write_inventory, selftest as long_selftest
from common import ROOT

EN_PIN = '20f5cc9b3f0ccc8ce45d814c532b7c2031bba31c'
FI_PIN = '525f9b560de45753a5ea01069454e72e9aa541c6'
EN_BLOBS = {'words_alpha.txt':'d3a119e7ce57d068c3f3c9cbd694fc2ff14571ab',
            'LICENSE.md':'efb98088164f5786b17e83ed384971fc3c74f93c'}
FI_BLOBS = {'content/2018/fi/fi_full.txt':'dc8b2d98290bc9949ab961fd4014be7cc2348db7',
            'LICENSE':'d187c9c649ae4a1b6c912e6cf691b4866121bfee'}
SPELL_BLOBS = {
    'en':('b41fd203e6daf76934db99dec6572a230516368a','9e7cb1e2f1c2cc3faff5a7ae2d5c041091017bdb','6b5b49088c4ae6f871bdb1c741b15fd837868572'),
    'en-GB':('85edde560296b643498da7292eabd09740682dd8','9e7cb1e2f1c2cc3faff5a7ae2d5c041091017bdb','663781aee8593b882e79d01d28e7e54d2ec64947')}
FI_CLASSES = frozenset('nimisana laatusana nimisana_laatusana teonsana seikkasana asemosana lukusana suhdesana sidesana huudahdussana kieltosana'.split())


def fetch(repo, pin, path, blob, dest, report):
    url = f'https://raw.githubusercontent.com/{repo}/{pin}/{path}'
    with urllib.request.urlopen(url, timeout=120) as stream:
        data = stream.read(64*1024*1024+1)
    if not data or len(data)>64*1024*1024 or hashlib.sha1(f'blob {len(data)}\0'.encode()+data).hexdigest()!=blob:
        raise ValueError('source blob mismatch: '+path)
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_bytes(data)
    report[str(dest.name) if dest.parent.name=='source' else f'{dest.parent.name}/{dest.name}'] = dict(url=url,git_blob=blob,sha256=sha(data),bytes=len(data))
    return dest


def english_letters():
    # All letters are dealt; use the exact published English vowel/Qu rules.
    # This is an eligibility description, not a replacement tile-bag asset.
    data = bytearray(68); data[4]=1
    data[12:16]=(0x104111).to_bytes(4,'little');data[16:42]=bytes([1]*26)
    return data


def english_forms(path):
    for line in path.open(encoding='ascii'):
        word=line.strip()
        if len(word)>=4 and re.fullmatch('[a-z]+',word):
            yield word


def finnish_forms(path):
    for line in path.open(encoding='utf-8'):
        fields=line.split()
        if len(fields)==2 and fields[1].isdigit() and int(fields[1])>=2 and fields[0].islower() and fields[0].isalpha():
            yield fields[0]


def english_check(checkers, words):
    # Require acceptance in BOTH spell dictionaries until new variant metadata
    # is available; this cannot accidentally widen one-dialect play.
    return set().union(*(check(words) for check in checkers))


def finnish_check(voikko, words):
    # Reject proper names, abbreviations and unknown analyses; spelling alone
    # would admit many names and unsupported compounds.
    return {w for w in words if not voikko.spell(w) or not any(
        a.get('CLASS') in FI_CLASSES for a in voikko.analyze(w))}


def run(code, out, target):
    if out.exists() or not 1<=target<=100000:raise ValueError('fresh output and target 1..100000 required')
    source=out/'source';source.mkdir(parents=True)
    root=Path(ROOT)/'data'; provenance={}
    folder=root if code=='en' else root/'lang'/'fi'
    base=(folder/'dict.bin').read_bytes();old=decode(base)
    letters=english_letters() if code=='en' else (folder/'letters.bin').read_bytes()
    if code=='en':
        for path,blob in EN_BLOBS.items():fetch('dwyl/english-words',EN_PIN,path,blob,source/Path(path).name,provenance)
        for dialect,blobs in SPELL_BLOBS.items():
            for name,blob in zip(('index.dic','index.aff','license'),blobs):
                fetch('wooorm/dictionaries',PIN,f'dictionaries/{dialect}/{name}',blob,source/dialect/name,provenance)
        with contextlib.ExitStack() as stack:
            checkers=[stack.enter_context(SpellChecker(source/d)) for d in SPELL_BLOBS]
            additions,examined=select(english_forms(source/'words_alpha.txt'),old,letters,target,lambda words:english_check(checkers,words))
            long_rows=collect_long(english_forms(source/'words_alpha.txt'),letters,lambda words:english_check(checkers,words))
        policy='lowercase ASCII, 4..20 letters; attested list and accepted by both pinned US and UK Hunspell dictionaries'
    else:
        for path,blob in FI_BLOBS.items():fetch('hermitdave/FrequencyWords',FI_PIN,path,blob,source/Path(path).name,provenance)
        from libvoikko import Voikko
        # Preserve the checker version and the installed lexicon identity.
        versions=subprocess.check_output(['dpkg-query','-W','libvoikko1','voikko-fi','python3-libvoikko'],text=True)
        (source/'voikko-versions.txt').write_text(versions)
        for package in ('libvoikko1','voikko-fi','python3-libvoikko'):
            notice=Path('/usr/share/doc')/package/'copyright'
            shutil.copyfile(notice,source/f'{package}-copyright.txt')
        resources={}
        for line in subprocess.check_output(['dpkg-query','-L','voikko-fi'],text=True).splitlines():
            p=Path(line)
            if p.is_file():resources[line]=sha(p.read_bytes())
        (source/'voikko-resource-hashes.json').write_text(json.dumps(resources,indent=2)+'\n')
        v=Voikko('fi')
        try:
            additions,examined=select(finnish_forms(source/'fi_full.txt'),old,letters,target,lambda words:finnish_check(v,words))
            long_rows=collect_long(finnish_forms(source/'fi_full.txt'),letters,lambda words:finnish_check(v,words))
        finally:v.terminate()
        policy='source-attested lower-case forms (>=2 occurrences), Voikko spelling and non-name morphology, published tile rules'
    data=encode(additions) if additions else b''
    if data:
        if decode(data)!=dict.fromkeys(additions,1) or old.keys()&additions.keys():raise ValueError('overlap or tier mismatch')
        (out/'supplement.bin').write_bytes(data)
    with (out/'surface-forms.tsv.gz').open('wb') as f, gzip.GzipFile(filename='',fileobj=f,mode='wb',mtime=0) as gz:
        for word,raw in sorted(additions.items()):gz.write(f'{word}\t{raw}\n'.encode())
    report=dict(language=code,baseline_count=len(old),baseline_sha256=sha(base),pools_sha256=sha((folder/'pools.bin').read_bytes()),
                added=len(additions),target=target,target_met=len(additions)==target,projected_total=len(old)+len(additions),
                examined=examined,source=provenance,supplement_sha256=sha(data) if data else None,supplement_bytes=len(data),
                policy=policy,status='candidate only; not embedded or editorially reviewed')
    report.update(write_inventory(out,long_rows))
    (out/'REPORT.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)


def selftest():
    long_selftest()
    old={'word':0};letters=english_letters()
    forms=['word','words','wordy','quack','qat','zzz','Quack','hello']
    got,_=select(forms,old,letters,100000,lambda words:english_check([lambda w:{'wordy'}&set(w),lambda w:{'hello'}&set(w)],words))
    assert got=={'quack':'quack','words':'words'}
    class Checker:
        def spell(self,w):return w!='typo'
        def analyze(self,w):return [{'CLASS':'etunimi' if w=='nimi' else 'nimisana'}]
    assert finnish_check(Checker(),['typo','nimi','talo'])=={'typo','nimi'}
    print('EN/FI CANDIDATE QA: source filtering, spelling agreement, morphology, target shortfall')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--selftest',action='store_true');p.add_argument('--code',choices=('en','fi'));p.add_argument('--out',type=Path);p.add_argument('--target',type=int,default=100000);a=p.parse_args()
    if a.selftest:selftest()
    elif not a.code or not a.out:p.error('provide code and out')
    else:run(a.code,a.out,a.target)
