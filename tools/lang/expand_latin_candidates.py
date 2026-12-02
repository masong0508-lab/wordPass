#!/usr/bin/env python3
"""Generate disjoint, source-checked WPD3 vocabulary supplements (not retail ROM inputs).

Keep the published validation dictionary, common tiers, pools and letter bag
unchanged. Download at the immutable source revision; save exact provenance.
The Hunspell C library independently checks every selected surface form.
"""
import argparse
import ctypes
import ctypes.util
import gzip
import hashlib
import json
from pathlib import Path
import re
import struct
import urllib.request

import common
import gen_dict
import hunspell
from long_inventory import eligible_long, collect_long, write_inventory, selftest as long_selftest
from sanitize_retail import sanitize, unpack_word, unreachable

PIN = '8cfea406b505e4d7df52d5a19bce525df98c54ab'
CODES = ('es', 'fr', 'de', 'it', 'pt', 'nl', 'sv', 'pl', 'da')
MAX_SOURCE_BYTES = 16 * 1024 * 1024
# Git blob IDs at PIN, ordered dic/aff/license. Verify the fetched bytes.
BLOBS = {
    'es': ('719bc8ca190a1866485ddf088d20733b64e3e4da','4bab8067f3bbcce50c9d5ea48243911681beb062','5747bc9585ed346daaa6a049a9d2b26b3bb2ad0d'),
    'fr': ('bd1e9b0fed954db8f07c7c9d20888afd55f35305','5c24e468f8344f8d044a4107c887535c5a8a5e38','1b156be880e815ce234885128b37f2203cc774fa'),
    'de': ('5bb091ebbb23e18812c28f9e72a7ee0907fee6e3','825f3fa5fcc57afcd253f76568d756ef44713ebe','3702ed2564d457d437533173a38cdc844843026b'),
    'it': ('0f224a23da400b3aeea4e9201be7361b7983e79a','3154d0846a6330b0c66c4e919ae20b44c842fc1c','14383a439732fa2d748d422ca4f4bd7e958cbb19'),
    'pt': ('f6ce0d73f0301caa112be347645f7c5bdfb73c4b','8e2a1442775e3e25f827c4e693bcd6874ba020e5','bfc16998d97662b7cd52ac2042e402acaf6980be'),
    'nl': ('d71da6b2ed11332bdd94f7442be4cbab7b2595a8','42dcd0445337237b83c6748b877f7edb83e1fd4b','d4e4efda065a486ce9b2f64d433452bf154eb894'),
    'sv': ('70f1a1509fa9b8e74f702123b4b094d23153d94a','795902c06eae9cded2632e236569e28007ba2b5a','ec1c9d868268109508610a49c4bf3be2b585f245'),
    'pl': ('c7dbafb8966cae673a623bdd9748356def4124cb','114777eb782bcafa60a5baff0001ac68f162fd04','b6e1f9e6ce96f73d221a3c1ac06c548684f321b3'),
    'da': ('ac7a3c9f5a125b5caa127767d1462c9301169f6c','31813a45615fecd7af5dff3549dbd67037320c56','8c7d9f358789fd0e12f069b50109e40262ffbde8'),
}



def sha(data):
    return hashlib.sha256(data).hexdigest()


def decode(data):
    if len(data) < 76 or data[:4] != b'WPD3':
        raise ValueError('invalid WPD3 header')
    result = {}
    off = 76
    for n, count in enumerate(struct.unpack_from('<18I', data, 4), 3):
        width = gen_dict.REC_FOR[n]
        previous = ''
        for _ in range(count):
            record = data[off:off+width]
            if len(record) != width:
                raise ValueError('truncated WPD3 record')
            word = unpack_word(record, n)
            tier = record[-1] & 1
            if word <= previous or not re.fullmatch('[a-z]+', word) or gen_dict.pack(word,tier) != record:
                raise ValueError('invalid order, letters or padding')
            result[word] = tier
            previous = word
            off += width
    if off != len(data) or not result:
        raise ValueError('invalid WPD3 size/count')
    return result


def encode(words):
    groups = [sorted(w for w in words if len(w) == n) for n in range(3,21)]
    if sum(map(len, groups)) != len(words):
        raise ValueError('out-of-range candidate length')
    return b'WPD3' + struct.pack('<18I', *map(len, groups)) + b''.join(
        gen_dict.pack(w, 1) for group in groups for w in group)


def eligible(raw, baseline, letters):
    if not raw.isalpha() or not raw.islower():
        return None
    word = common.norm(raw)
    if not word or not 3 <= len(word) <= 20 or word in baseline:
        return None
    vowels = int.from_bytes(letters[12:16], 'little')
    if any(not letters[16+ord(c)-97] for c in word) or not any(vowels & (1 << (ord(c)-97)) for c in word):
        return None
    if re.search(r'(.)\1\1', word) or (letters[4] and unreachable(word)):
        return None
    return word


class SpellChecker:
    """Check complete raw surface forms with the real Hunspell C library."""
    def __init__(self, source):
        library = ctypes.util.find_library('hunspell-1.7')
        if not library:
            raise RuntimeError('libhunspell-1.7 is required')
        self.lib = ctypes.CDLL(library)
        self.lib.Hunspell_create.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        self.lib.Hunspell_create.restype = ctypes.c_void_p
        self.lib.Hunspell_destroy.argtypes = [ctypes.c_void_p]
        self.lib.Hunspell_spell.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        self.lib.Hunspell_spell.restype = ctypes.c_int
        self.lib.Hunspell_get_dic_encoding.argtypes = [ctypes.c_void_p]
        self.lib.Hunspell_get_dic_encoding.restype = ctypes.c_char_p
        self.handle = self.lib.Hunspell_create(str(source/'index.aff').encode(),str(source/'index.dic').encode())
        if not self.handle:
            raise RuntimeError('failed to open source dictionary')
        self.encoding = self.lib.Hunspell_get_dic_encoding(self.handle).decode('ascii')

    def __enter__(self): return self
    def __exit__(self,*exc): self.lib.Hunspell_destroy(self.handle)
    def __call__(self,forms):
        return {w for w in forms if not self.lib.Hunspell_spell(self.handle,w.encode(self.encoding))}


def select(forms, baseline, letters, target, check):
    # Sort by storage cost, then normalized path and original spelling.
    # No assertion of usage frequency. A different spelling of a retained
    # normalized path is not counted as a second playable word.
    ranked = []
    for raw in forms:
        word = eligible(raw, baseline, letters)
        if word:
            ranked.append((gen_dict.REC_FOR[len(word)], word, raw))
    ranked.sort()
    additions = {}
    for start in range(0, len(ranked), 8192):
        batch = ranked[start:start+8192]
        rejected = check([raw for _,_,raw in batch])
        for _, word, raw in batch:
            if raw not in rejected:
                additions.setdefault(word, raw)
                if len(additions) == target:
                    return additions, len(ranked)
    return additions, len(ranked)


def fetch(code, out):
    source = out/'source'; source.mkdir(parents=True)
    hashes = {}
    for name, expected in zip(('index.dic','index.aff','license'),BLOBS[code]):
        url = f'https://raw.githubusercontent.com/wooorm/dictionaries/{PIN}/dictionaries/{code}/{name}'
        with urllib.request.urlopen(url, timeout=90) as stream:
            data = stream.read(MAX_SOURCE_BYTES+1)
        if not data or len(data)>MAX_SOURCE_BYTES:
            raise ValueError('invalid source length')
        blob = hashlib.sha1(f'blob {len(data)}\0'.encode()+data).hexdigest()
        if blob != expected:
            raise ValueError('pinned source blob mismatch: '+name)
        (source/name).write_bytes(data)
        hashes[name] = {'url':url, 'sha256':sha(data), 'git_blob':blob, 'bytes':len(data)}
    return source, hashes


def main(code, out, target):
    if out.exists():
        raise ValueError('use a fresh output directory')
    folder = Path(common.ROOT)/'data/lang'/code
    letters = (folder/'letters.bin').read_bytes()
    pools = (folder/'pools.bin').read_bytes()
    base = (folder/'dict.bin').read_bytes()
    if letters[4]:
        base, _ = sanitize(base)
    old = decode(base)
    source, hashes = fetch(code, out)
    # This optional filter leaves the historical Hunspell expander unchanged
    # when absent. It avoids retaining unrelated source words in the bulk run.
    forms = hunspell.expand(source/'index.dic', source/'index.aff',
                            accept_form=lambda raw: eligible(raw,old,letters) is not None or eligible_long(raw,letters) is not None)
    with SpellChecker(source) as check:
        additions, examined = select(forms, old, letters, target, check)
        long_rows = collect_long(forms, letters, check)
    if not additions:
        raise ValueError('source yielded no new playable paths')
    packed = encode(additions)
    decoded = decode(packed)
    if set(decoded) != set(additions) or set(old) & set(decoded) or set(decoded.values()) != {1}:
        raise ValueError('candidate overlaps or changed tier')
    (out/'supplement.bin').write_bytes(packed)
    with (out/'surface-forms.tsv.gz').open('wb') as f:
        with gzip.GzipFile(filename='', fileobj=f, mode='wb', mtime=0) as gz:
            for word, raw in sorted(additions.items()):
                gz.write(f'{word}\t{raw}\n'.encode('utf-8'))
    report = dict(language=code, source_commit=PIN, source=hashes, baseline_count=len(old),
                  baseline_sha256=sha(base), pools_sha256=sha(pools), letters_sha256=sha(letters),
                  source_candidate_forms=examined, added=len(additions), target=target,
                  target_met=len(additions)==target, projected_total=len(old)+len(additions),
                  supplement_sha256=sha(packed), supplement_bytes=len(packed),
                  status='source-checked candidate only; not embedded, not editorially reviewed',
                  policy='all new paths rare; shortest packed widths first; lower-case forms only')
    report.update(write_inventory(out,long_rows))
    (out/'REPORT.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2),flush=True)


def selftest():
    long_selftest()
    letters = bytearray(68); letters[4]=1
    letters[12:16] = (0x104111).to_bytes(4,'little')
    letters[16:42] = bytes([1]*26)
    old = {'chat':0}
    rows = ['chat','chats','château','chateau','chatte','qat','aaaa','Chat','chaton']
    got, _ = select(rows,old,letters,100000,lambda batch: {'chatte'} & set(batch))
    assert set(got)=={'chats','chateau','chaton'} and got['chateau']=='chateau'
    assert decode(encode(got))==dict.fromkeys(got,1)
    for broken in (encode(got)[:-1], encode(got)+b'\0'):
        try: decode(broken)
        except ValueError: pass
        else: raise AssertionError('bad pack accepted')
    root=Path(common.ROOT)/'data/lang'
    for code in common.CODES:
        data=(root/code/'dict.bin').read_bytes(); before=decode(data)
        if (root/code/'letters.bin').read_bytes()[4]: data,_=sanitize(data)
        after=decode(data)
        assert all(before[w]==t for w,t in after.items())
    print('LATIN CANDIDATE INTAKE OK: normalization, Qu, rarity, disjointness, all ten baseline packs')


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--selftest',action='store_true'); p.add_argument('--code',choices=CODES)
    p.add_argument('--out',type=Path); p.add_argument('--target',type=int,default=100000)
    a=p.parse_args()
    if a.selftest: selftest()
    elif not a.code or not a.out or not 1<=a.target<=100000: p.error('provide code, output and a target of 1..100000')
    else: main(a.code,a.out,a.target)
