#!/usr/bin/env python3
"""Additional real Greek/Turkish/Hindi word candidates, with no generated suffixes.

Use exact lowercase dictionary surface forms corroborated by a pinned corpus
and accepted by the original Hunspell engine. This is candidate vocabulary,
not a guarantee of lexical/editorial quality. Missing definitions are explicit.
"""
import ctypes
import ctypes.util
import hashlib
from pathlib import Path
import urllib.request

from import_lexicons import Candidate, units_for

DICT_PIN='8cfea406b505e4d7df52d5a19bce525df98c54ab'
FREQ_PIN='525f9b560de45753a5ea01069454e72e9aa541c6'
LIBREOFFICE_PIN='79195b017e6d70151337856c59e7d13d311d6630'
PINS={
    'hi':('146545b06232a3fbd241f5709e999e29062bfa47',
          '6fca3ed326ab982de207ae120efc1659fc90d093',
          '5b6e7c66c276e7610d4a73c70ec1a1f7c1003259',
          '6036afb5137ab3caa4053418f8ad1f234a1bdcd6'),
    'tr':('8462432906aded651c05dedc13c3b5f127035837',
          'c663303c9a9c0549c4ec825a1840249c5ab67601',
          '31821280dc22483b1df9974d941472501a564f30',
          'a57a6d386ac8cafcd39eca82968877ad222ceac1'),
    'el':('e490e628150303209f174d806f74708d46b7ca2a',
          'c85beebd333105355340dcd434f8286460b3e285',
          'c67a49438619db7709c80161b7faf6f2e537fa3c',
          '3bb8a697f5f814c2082c9d062dd01be2e2fa6cf9'),
}
MAX_SOURCE=128*1024*1024
MIN_OCCURRENCES=2
MEANING='Spelling verified; definition unavailable.'

def specs(locale):
    dic,aff,license_blob,freq=PINS[locale]
    base=f'https://raw.githubusercontent.com/wooorm/dictionaries/{DICT_PIN}/dictionaries/{locale}/'
    corpus=f'https://raw.githubusercontent.com/hermitdave/FrequencyWords/{FREQ_PIN}/'
    files = {
        'index.dic':(base+'index.dic',dic),
        'index.aff':(base+'index.aff',aff),
        'license':(base+'license',license_blob),
        'frequency.txt':(corpus+f'content/2018/{locale}/{locale}_full.txt',freq),
        'frequency-README.md':(corpus+'README.md','699216f2874089f5ac0bf487c5c8ab9cf5a613d6'),
        'frequency-code-LICENSE':(corpus+'LICENSE','d187c9c649ae4a1b6c912e6cf691b4866121bfee'),
    }
    if locale=='hi':
        root=f'https://raw.githubusercontent.com/LibreOffice/dictionaries/{LIBREOFFICE_PIN}/hi_IN/'
        files.update({
            'index.dic':(root+'hi_IN.dic',dic),
            'index.aff':(root+'hi_IN.aff',aff),
            'license':(root+'COPYING',license_blob),
            'dictionary-Copyright':(root+'Copyright','01562e9396ffce32d698101ec1b0445ee84675a9'),
            'dictionary-README':(root+'README_hi_IN.txt','ed3cdb260452cbbdfa5425da4626b3b036f0ed3f'),
        })
    return files

def identify(path,url,blob):
    size=path.stat().st_size
    if not 0<size<=MAX_SOURCE:
        raise ValueError('invalid spelling source length: '+path.name)
    git=hashlib.sha1(f'blob {size}\0'.encode())
    sha=hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''):
            git.update(block);sha.update(block)
    if git.hexdigest()!=blob:
        raise ValueError('pinned spelling source blob mismatch: '+path.name)
    return dict(url=url,git_blob=blob,sha256=sha.hexdigest(),bytes=size)

def fetch(locale,root):
    root.mkdir(parents=True)
    report={}
    for name,(url,blob) in specs(locale).items():
        dest=root/name;size=0
        with urllib.request.urlopen(url,timeout=120) as response,dest.open('wb') as f:
            while True:
                block=response.read(1024*1024)
                if not block:break
                size+=len(block)
                if size>MAX_SOURCE:raise ValueError('spelling source exceeds limit')
                f.write(block)
        report[name]=identify(dest,url,blob)
    return report

def verify(locale,root,report):
    actual={name:identify(root/name,url,blob) for name,(url,blob) in specs(locale).items()}
    if actual!=report:
        raise ValueError('spelling source report mismatch: '+locale)

def eligible(locale,word):
    # Devanagari is uncased and contains combining signs; the existing Hindi
    # orthographic-unit validator is the authoritative tile-shape check.
    if locale=='hi':return bool(units_for(locale,word,max_units=20))
    return word.islower() and word.isalpha() and bool(units_for(locale,word,max_units=20))

def dictionary_lines(locale,path):
    """Store only explicit surface spellings; preserve first source line ID."""
    words={}
    with path.open(encoding='utf-8') as f:
        if not f.readline().strip().isdigit():raise ValueError('missing Hunspell count')
        for line_number,line in enumerate(f,2):
            fields=line.split()
            if not fields:continue
            word=fields[0].split('/',1)[0]
            if eligible(locale,word):words.setdefault(word,line_number)
    return words

class SpellChecker:
    def __init__(self,root):
        lib=ctypes.util.find_library('hunspell-1.7')
        if not lib:raise RuntimeError('libhunspell-1.7 is required')
        self.lib=ctypes.CDLL(lib)
        self.lib.Hunspell_create.argtypes=[ctypes.c_char_p,ctypes.c_char_p]
        self.lib.Hunspell_create.restype=ctypes.c_void_p
        self.lib.Hunspell_destroy.argtypes=[ctypes.c_void_p]
        self.lib.Hunspell_destroy.restype=None
        self.lib.Hunspell_spell.argtypes=[ctypes.c_void_p,ctypes.c_char_p]
        self.lib.Hunspell_spell.restype=ctypes.c_int
        self.lib.Hunspell_get_dic_encoding.argtypes=[ctypes.c_void_p]
        self.lib.Hunspell_get_dic_encoding.restype=ctypes.c_char_p
        self.handle=self.lib.Hunspell_create(str(root/'index.aff').encode(),str(root/'index.dic').encode())
        if not self.handle:raise RuntimeError('Hunspell dictionary open failed')
        encoding=self.lib.Hunspell_get_dic_encoding(self.handle)
        if not encoding or encoding.upper()!=b'UTF-8':
            self.lib.Hunspell_destroy(self.handle)
            raise ValueError('expected UTF-8 spelling dictionary')
    def __enter__(self):return self
    def __exit__(self,*exc):self.lib.Hunspell_destroy(self.handle)
    def __call__(self,word):
        return bool(self.lib.Hunspell_spell(self.handle,word.encode('utf-8')))

def intersect(locale,words,lines,check):
    # Corpus order is the frequency order supplied by the retained source.
    # Explicit matching avoids inventing morphological forms and preserves
    # accents/orthography. Spell checker handles forbidden or affix-only roots.
    seen=set()
    for line in lines:
        fields=line.split()
        if len(fields)!=2 or not fields[1].isascii() or not fields[1].isdigit():continue
        word,count=fields[0],int(fields[1])
        if count<MIN_OCCURRENCES or word not in words or word in seen:continue
        seen.add(word)
        if not check(word):continue
        yield Candidate(word,'',MEANING,f'hunspell-{locale}:{words[word]};frequency={count}')

def source_rows(locale,root):
    words=dictionary_lines(locale,root/'index.dic')
    with SpellChecker(root) as check,(root/'frequency.txt').open(encoding='utf-8') as lines:
        yield from intersect(locale,words,lines,check)

def verify_selected(locale,root,report,selected):
    verify(locale,root,report)
    if not selected:return
    remaining=dict(selected)
    for row in source_rows(locale,root):
        if row.word in remaining:
            if (row.reading,row.meaning,row.source_id)!=remaining.pop(row.word):
                raise ValueError('spelling source mapping changed: '+row.word)
        if not remaining:break
    if remaining:raise ValueError('unverified selected spelling-source records')

def selftest():
    words={'kitap':2,'kitaplar':3,'kitaplarla':4,'yanlış':5}
    lines=['kitap 20','kitaplar 8','kitaplarla 2','kitaplar 4',
           'Kitap 999','yanlış 10','yok 100','kitap 1','bozuk ?']
    rows=list(intersect('tr',words,lines,lambda w:w!='yanlış'))
    assert [r.word for r in rows]==['kitap','kitaplar','kitaplarla']
    assert rows[2].source_id=='hunspell-tr:4;frequency=2'
    assert all(r.meaning==MEANING and not r.reading for r in rows)
    assert eligible('el','ευχαριστώ') and not eligible('el','Ευχαριστώ')
    assert eligible('tr','teşekkür') and not eligible('tr','teşekkür')
    assert eligible('hi','कमल') and eligible('hi','नमस्ते')
    assert not eligible('hi','aकमल') and not eligible('hi','कमल-घर')
    assert specs('hi')['dictionary-Copyright'][1]=='01562e9396ffce32d698101ec1b0445ee84675a9'
    print('CROSSCHECKED SPELLING QA: exact intersection, rejection, deduplication, Hindi shape and source IDs')
