#!/usr/bin/env python3
"""Check the actual expanded candidate ROM, not just its staging inputs."""
import argparse
import json
from pathlib import Path
import sys
from audit_rom_languages import nitro
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'lang'))
from expand_latin_candidates import CODES, decode, sha
from stage_latin_growth import EXPECTED
from compact_latin import expand


def audit(rom, baseline, candidates):
    files = nitro(rom)
    expected_paths = {f'lang/{code}/supplement.bin' for code in CODES}
    if expected_paths != {name for name in files if name.endswith('/supplement.bin')}:
        raise ValueError('missing or unexpected supplemental pack')
    result = {code: dict(entry) for code,entry in baseline.items()}
    for code in CODES:
        folder = candidates/code
        if not folder.is_dir():
            folder = candidates/f'wordPass-{code}-growth-candidate'
        report = json.loads((folder/'REPORT.json').read_text())
        prefix = f'lang/{code}/'
        base = files[prefix+'dict.bin']
        if base[:4]==b'WPC3':base=expand(base)
        extra = files[prefix+'supplement.bin']
        old, new = decode(base), decode(extra)
        if (sha(base) != report['baseline_sha256'] or sha(extra) != EXPECTED[code] or
                sha(files[prefix+'letters.bin']) != report['letters_sha256'] or
                sha(files[prefix+'pools.bin']) != report['pools_sha256'] or
                old.keys() & new.keys() or len(new) != 100000 or set(new.values()) != {1} or
                result[code]['words'] != len(old)):
            raise ValueError(code+': embedded data failed preservation')
        result[code].update(base_words=len(old), supplemental_words=len(new),
                            words=len(old)+len(new), supplement_sha256=sha(extra),
                            supplement_mode='Classic full library; manual validation only')
    return {'languages':result, 'total_words':sum(row['words'] for row in result.values()),
            'new_supplemental_words':900000, 'status':'experimental candidate; automatic hints and Daily use base Latin dictionaries'}


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('rom',type=Path)
    p.add_argument('--baseline-audit',type=Path,required=True)
    p.add_argument('--candidates',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    report=audit(a.rom.read_bytes(),json.loads(a.baseline_audit.read_text()),a.candidates)
    a.output.write_text(json.dumps(report,indent=2)+'\n')
    print('LATIN GROWTH ROM AUDIT OK:',report['total_words'],'total entries;',report['new_supplemental_words'],'new Classic paths')
