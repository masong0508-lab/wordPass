"""Offline candidates only: no change to WPD3 dictionaries, scores or saves."""
from collections import Counter
import gzip
import hashlib
import common

def eligible_long(raw, letters):
    if not raw.isalpha() or not raw.islower():
        return None
    word = common.norm(raw)
    if not word or not 21 <= len(word) <= 64:
        return None
    if any(not letters[16+ord(c)-97] for c in word):
        return None
    if letters[4] and 'q' in word.replace('qu',''):
        return None
    tiles = len(word.replace('qu','q')) if letters[4] else len(word)
    if tiles > 56:
        return None
    return word, tiles

def collect_long(forms, letters, check):
    ranked = sorted((path, tiles, raw) for raw in set(forms)
                    if (info := eligible_long(raw,letters))
                    for path, tiles in (info,))
    selected = {}
    for start in range(0,len(ranked),4096):
        batch=ranked[start:start+4096]
        rejected=check([raw for _,_,raw in batch])
        for path,tiles,raw in batch:
            if raw not in rejected:
                selected.setdefault(path,(tiles,raw))
    return selected

def write_inventory(out, rows):
    path=out/'long-word-inventory.tsv.gz'
    with path.open('wb') as f, gzip.GzipFile(filename='',fileobj=f,mode='wb',mtime=0) as gz:
        for spelling,(tiles,raw) in sorted(rows.items()):
            gz.write(f'{spelling}\t{tiles}\t{raw}\n'.encode('utf-8'))
    return dict(long_word_inventory_count=len(rows),
                long_word_inventory_by_tiles=dict(sorted(Counter(t for t,_ in rows.values()).items())),
                long_word_inventory_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                long_word_inventory_status='source-checked candidates only; not playable in retail mode')

def selftest():
    letters=bytearray(68);letters[4]=1;letters[16:42]=bytes([1]*26)
    a='pneumonoultramicroscopicsilicovolcanoconiosis'
    b='antidisestablishmentarianism'
    assert eligible_long(a,letters)==(a,45)
    assert eligible_long('q'+'a'*25,letters) is None
    assert eligible_long('qu'*28,letters)==('qu'*28,28) # shape test only
    assert eligible_long('a'*57,letters) is None
    assert eligible_long('a'*20,letters) is None
    assert collect_long([a,a,b],letters,lambda forms:{b})=={a:(45,a)}

if __name__=='__main__':
    selftest()
