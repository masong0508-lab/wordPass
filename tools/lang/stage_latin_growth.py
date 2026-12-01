#!/usr/bin/env python3
"""Stage exact audited supplements without changing any baseline assets."""
import argparse
import gzip
import json
from pathlib import Path
from expand_latin_candidates import BLOBS, PIN, CODES, decode, eligible, sha
import hashlib

# Exact successful CI 46572420766 outputs; fail rather than silently changing
# the selected vocabulary, its baseline or the source notices.
EXPECTED = {
    'da': 'a587f8ca9d0dcc972b4d9794738668c8d3f3abcab2f697d571d513c97bbeeceb',
    'de': '79f5fa2c3425dad25f6bb50632e17f391a4c8f6d6fb1ac9c58d967efbc12a670',
    'es': '41c2150d99e727087d4687a5d80f61de29a804f2faa7aed4dc72768d6e18f931',
    'fr': 'b72add95a2928e633e6f384f6592599353fd7a15f9c8024cb10a75e82f7c59c7',
    'it': '95a12aae54083dbc0295757bfb4baf7e2202afb012206bd3844f37b1111d4175',
    'nl': '83f1e937cf6763c73ab70a61eb02473bf2a33cd79ff1ec5c1f5f49481f9ab8cb',
    'pl': '8bc7407f0419e84f95c1d6268a5ae6ce48891d70ebdbfd9e2fd82c917ace90a8',
    'pt': 'ff9006bf895a6ce804e35baaa4f91e7a4d705dd3f129a672e745a573959329db',
    'sv': '276fe4efb9a59158eaa91fecc34e59ade8ef2fae2567182fecc7dc74928e551c',
}


def stage(candidates, root):
    validated = []
    for code in CODES:
        folder = candidates/code
        if not folder.is_dir():
            folder = candidates/f'wordPass-{code}-growth-candidate'
        dest = root/code
        report = json.loads((folder/'REPORT.json').read_text())
        base, letters, pools = [(dest/name).read_bytes() for name in ('dict.bin','letters.bin','pools.bin')]
        payload = (folder/'supplement.bin').read_bytes()
        old, new = decode(base), decode(payload)
        if (report['language'] != code or report['source_commit'] != PIN or
                report['baseline_count'] != len(old) or report['baseline_sha256'] != sha(base) or
                report['letters_sha256'] != sha(letters) or report['pools_sha256'] != sha(pools) or
                report['supplement_sha256'] != sha(payload) or sha(payload) != EXPECTED[code] or
                len(payload) > 1024*1024 or report['added'] != 100000 or
                len(new) != 100000 or report['projected_total'] != len(old)+len(new) or
                old.keys() & new.keys() or set(new.values()) != {1}):
            raise ValueError(code+': changed, overlapping or incomplete supplement')
        for name, expected in zip(('index.dic','index.aff','license'), BLOBS[code]):
            data = (folder/'source'/name).read_bytes()
            blob = hashlib.sha1(f'blob {len(data)}\0'.encode()+data).hexdigest()
            if blob != expected or sha(data) != report['source'][name]['sha256']:
                raise ValueError(code+': source changed: '+name)
        seen = set()
        with gzip.open(folder/'surface-forms.tsv.gz', 'rt', encoding='utf-8') as forms:
            for row in forms:
                word, raw = row.rstrip('\n').split('\t')
                if word in seen or word not in new or eligible(raw,old,letters) != word:
                    raise ValueError(code+': bad source-to-playable spelling mapping')
                seen.add(word)
        if seen != new.keys():
            raise ValueError(code+': missing source mappings')
        validated.append((dest, payload, code))
        print(code, len(old), '+', len(new), '=', len(old)+len(new), flush=True)
    for dest, payload, code in validated:
        (dest/'supplement.bin').write_bytes(payload)
    print('STAGED', len(validated)*100000, 'verified source-checked candidate paths', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--candidates', type=Path, required=True)
    p.add_argument('--lang-root', type=Path, required=True)
    a = p.parse_args()
    stage(a.candidates, a.lang_root)
