#!/usr/bin/env python3
"""Build eight indexed WordPass packs offline from the published prefixes and pinned selections."""
import argparse
import gzip
import hashlib
from itertools import chain
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw
import gen_assets
import gen_extended
from import_lexicons import Candidate, LOCALES, ROOT, sha256, units_for
from pack_format import decode_pack, encode_v2

CJK_FONT = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
LATIN_FONT = '/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf'
HINDI_FONT = '/usr/share/fonts/truetype/noto/NotoSansDevanagari-Regular.ttf'


class Baselines:
    def __init__(self,path=None):
        self.path = path
        self.temp = None

    def __enter__(self):
        if self.path is None:
            self.temp = tempfile.TemporaryDirectory()
            self.path = Path(self.temp.name)
            subprocess.run([sys.executable,str(ROOT/'gen_extended.py'),'--include-greek',
                            '--out',str(self.path)],check=True)
        manifest = json.loads((self.path/'EXTENDED-MANIFEST.json').read_text())
        self.pins = json.loads((ROOT/'imported/SOURCES.json').read_text())['baseline']['packs']
        self.hindi_ids = next(item['tile_map'] for item in manifest if item['language']=='hi')
        return self

    def get(self,index):
        generated = decode_pack((self.path/f'{index}.bin').read_bytes())
        with gzip.open(ROOT/'imported/baseline'/f'{index}.bin.gz','rb') as stream:
            archived = stream.read(65537)
        if hashlib.sha256(archived).hexdigest()!=self.pins[f'cjk/{index}.bin']:
            raise ValueError('shipped baseline checksum mismatch')
        pack = decode_pack(archived)
        if pack['format']!=1 or pack['records']!=generated['records']:
            raise ValueError('generated baseline disagrees with released word records')
        # Font and shaping versions can alter UI strip counts. Keep shipped
        # glyphs, labels and the ASCII font byte-exact on every build host.
        return pack,self.hindi_ids if LOCALES[index]=='hi' else {}

    def __exit__(self,*exc):
        if self.temp:
            self.temp.cleanup()


class Face:
    """Check the selected face's cmap, then rasterize the whole unit with RAQM."""
    def __init__(self,path,index=0):
        self.path = path
        self.index = index
        ranges = subprocess.check_output(['fc-query','--index',str(index),'--format','%{charset}',
                                           path],text=True).split()
        self.coverage = set()
        for interval in ranges:
            begin,_,end = interval.partition('-')
            self.coverage.update(range(int(begin,16),int(end or begin,16)+1))
        self.fonts = {}

    def render(self,text):
        if any(ord(c) not in self.coverage for c in text):
            return None
        for size in range(16,9,-1):
            if size not in self.fonts:
                self.fonts[size] = gen_extended.font_at(self.path,size,self.index)
            font = self.fonts[size]
            x0,y0,x1,y1 = font.getbbox(text)
            w,h = x1-x0,y1-y0
            if 0 < w <= 16 and 0 < h <= 16:
                im = Image.new('L',(16,16))
                ImageDraw.Draw(im).text(((16-w)//2-x0,(16-h)//2-y0),text,font=font,fill=255)
                pixels = im.load()
                rows = tuple(sum((pixels[x,y]>=90) << (15-x) for x in range(16)) for y in range(16))
                return rows if any(rows) else None
        return None


class Renderer:
    def __init__(self,locale):
        self.latin = Face(LATIN_FONT)
        if locale in LOCALES[:4]:
            family = (*gen_assets.FACES,'Noto Sans CJK KR')[LOCALES.index(locale)]
            index = next(i for i in range(5) if gen_extended.font_at(CJK_FONT,16,i).getname()[0]==family)
            self.native = Face(CJK_FONT,index)
        elif locale=='hi':
            self.native = Face(HINDI_FONT)
        else:
            self.native = self.latin
        self.cache = {}

    def __call__(self,text,reading):
        # Kana/Han readings use the locale's face; diacritics use Noto Sans.
        face = self.latin if reading and ord(text) < 0x3000 else self.native
        key = (face,text)
        if key not in self.cache:
            self.cache[key] = face.render(text)
        return self.cache[key]


def extend(locale, old, candidates, ids, render):
    records = list(old['records'])
    glyphs = old['glyphs'].copy()
    mapping = ids.copy()
    next_id = max(mapping.values(),default=0xdfff)+1
    known = {tiles for tiles,_,_ in records}
    added = []
    for row in candidates:
        if len(records) >= 25000:
            break
        units = units_for(locale,row.word)
        if not units:
            continue
        new_ids = {}
        if locale=='hi':
            for unit in units:
                if unit not in mapping and unit not in new_ids:
                    new_ids[unit] = next_id+len(new_ids)
            if next_id+len(new_ids)>0xf000:
                continue
            tiles = tuple(mapping[u] if u in mapping else new_ids[u] for u in units)
        else:
            tiles = tuple(ord(u) for u in units)
        if tiles in known:
            continue
        needed = [(cp,u,False) for cp,u in zip(tiles,units) if cp not in glyphs]
        needed.extend((ord(c),c,True) for c in row.reading if ord(c)>=128 and ord(c) not in glyphs)
        if len(glyphs)+len({cp for cp,_,_ in needed})>8192:
            continue
        new_glyphs = {}
        for cp,text,reading in needed:
            mask = render(text,reading)
            if mask is None:
                break
            new_glyphs[cp] = mask
        else:
            glyphs.update(new_glyphs)
            mapping.update(new_ids)
            next_id += len(new_ids)
            records.append((tiles,row.reading,row.meaning))
            known.add(tiles)
            added.append(row)
    return records,glyphs,mapping,added


def selected(path,expected):
    if sha256(path)!=expected:
        raise ValueError(f'{path}: selection SHA-256 mismatch')
    with gzip.open(path,'rt',encoding='utf8') as stream:
        for line in stream:
            yield Candidate(*line.rstrip('\n').split('\t'))


def selection_spec(manifest, locale):
    """Return ordered, pinned inputs and totals without replacing earlier rows."""
    primary = manifest['selections'][locale]
    inputs = [primary]
    added, total = primary['added'], primary['total']
    supplement = manifest.get('supplements', {}).get(locale)
    if supplement is not None:
        if (supplement['previous_total'] != total or supplement['added'] <= 0
                or supplement['total'] != total + supplement['added']
                or supplement['total'] > 25000
                or supplement['base_selection_sha256_gzip'] != primary['sha256_gzip']):
            raise ValueError(f'{locale}: inconsistent supplemental selection')
        inputs.append(supplement)
        added += supplement['added']
        total = supplement['total']
    return inputs, added, total


def copy_source_notices(source, out):
    notices = out/'source-notices'
    notices.mkdir(parents=True,exist_ok=True)
    for name in ('NOTICES.md','SOURCES.json'):
        shutil.copyfile(source/name,notices/name)
    shutil.copytree(source/'licenses',notices/'licenses',dirs_exist_ok=True)
    return sha256(notices/'SOURCES.json')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',required=True,type=Path)
    args = parser.parse_args()
    source = ROOT/'imported'
    manifest = json.loads((source/'SOURCES.json').read_text())
    out = args.out
    out.mkdir(parents=True,exist_ok=True)
    source_manifest_sha256 = copy_source_notices(source,out)
    report = {'format':'CJK2','source_manifest_sha256':source_manifest_sha256,'locales':[]}
    with Baselines() as baseline:
        shutil.copyfile(baseline.path/'cjk_ui_ids.h',out/'cjk_ui_ids.h')
        for index,locale in enumerate(LOCALES):
            old,ids = baseline.get(index)
            selections, expected_added, expected_total = selection_spec(manifest, locale)
            rows = chain.from_iterable(selected(source/item['filename'], item['sha256_gzip'])
                                       for item in selections)
            records,glyphs,mapping,added = extend(locale,old,rows,ids,Renderer(locale))
            if len(added)!=expected_added or len(records)!=expected_total:
                raise ValueError(f'{locale}: fonts or baseline cannot reproduce vetted selection')
            blob = encode_v2(records,glyphs,old['labels'],old['ascii_font'])
            parsed = decode_pack(blob)
            if records!=parsed['records']:
                raise ValueError(f'{locale}: pack did not round-trip')
            path = out/f'{index}.bin'
            path.write_bytes(blob)
            data = dict(language=locale, records=len(records), baseline=len(old['records']),
                        added=len(added), glyphs=len(glyphs), pack_bytes=len(blob),
                        resident_bytes=parsed['resident_bytes'],sha256=sha256(path))
            print(locale, data, flush=True)
            if locale=='hi':
                data['tile_map'] = mapping
            report['locales'].append(data)
    (out/'EXPANDED-MANIFEST.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')


if __name__=='__main__':
    main()
