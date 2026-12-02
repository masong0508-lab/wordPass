"""Candidate-only intake of explicitly listed Kaikki grammatical forms.

No invented morphology. Keep the original snapshot and the form/lemma sense
IDs. A source must identify a unique accepted parent of the same POS.
This does not modify the published six-tile packs or earlier supplements.
"""
import re
import unicodedata as ud

from import_lexicons import REGIONAL, candidate, kaikki, units_for
from import_forms import json_entries

FORM_LOCALES = frozenset(('el','tr','id','hi','ko'))
PARTS = {'noun':'Noun','adj':'Adjective','verb':'Verb'}
GRAMMAR = frozenset((
    'definite indefinite nominative accusative genitive dative vocative ablative '
    'locative instrumental equative comitative singular plural dual masculine feminine neuter '
    'first-person second-person third-person present past future non-past imperfect '
    'perfect pluperfect aorist imperative indicative subjunctive conditional optative '
    'infinitive participle gerund active passive middle positive comparative superlative'
).split())
FORM_TAGS = GRAMMAR | {'form-of'}
BAD_CATEGORY = re.compile(r'(?:given names|proper nouns|surnames|letter names|misspellings)$',re.I)


def parents(locale, entries, max_units):
    """Keep one exact accepted meaning per parent/POS, fail closed on ambiguity."""
    out = {}
    for entry in entries:
        pos = entry.get('pos')
        if entry.get('lang_code') != locale or pos not in PARTS or REGIONAL.intersection(entry.get('tags',())):
            continue
        for sense in entry.get('senses',()):
            source_id = sense.get('id')
            if not isinstance(source_id,str) or not source_id or any(c in source_id for c in '\t\r\n'):
                continue
            row = kaikki(locale,dict(entry,senses=[sense]),max_units=max_units)
            if row is None or row.source_id != source_id:
                continue
            key = (row.word,pos)
            if key not in out:
                out[key] = row
            elif out[key] is not None and out[key].meaning != row.meaning:
                out[key] = None
    return {key:row for key,row in out.items() if row is not None}


def explicit_forms(locale, entry, lemmas, max_units):
    word,pos=entry.get('word',''),entry.get('pos')
    entry_tags=set(entry.get('tags',()))
    if (locale not in FORM_LOCALES or entry.get('lang_code')!=locale or pos not in PARTS
            or not units_for(locale,word,max_units=max_units) or entry_tags-FORM_TAGS):
        return
    for sense in entry.get('senses',()):
        tags=entry_tags|set(sense.get('tags',()))
        refs=sense.get('form_of',())
        source_id=sense.get('id')
        categories=[c.get('name','') if isinstance(c,dict) else c for c in sense.get('categories',())]
        if ('form-of' not in tags or tags-FORM_TAGS or not tags&GRAMMAR or len(refs)!=1
                or 'alt_of' in sense or not sense.get('glosses')
                or not isinstance(source_id,str) or not source_id or any(c in source_id for c in '\t\r\n')
                or any(BAD_CATEGORY.search(c) for c in categories)):
            continue
        parent=refs[0].get('word','')
        lemma=lemmas.get((parent,pos))
        if lemma is None or word==parent:
            continue
        label=' '.join(sorted(tags&GRAMMAR))
        reading=word if locale in ('tr','id') else next(
            (f['form'] for f in entry.get('forms',()) if f.get('tags')==['romanization']
             and f.get('form') and not f.get('source')),'')
        row=candidate(word,ud.normalize('NFC',reading),
                      f'{PARTS[pos]} form ({label}): {lemma.meaning}',
                      f'{source_id};lemma={lemma.source_id}',rank_word=parent)
        if row is not None:
            yield (parent,pos),row


def select_forms(locale, entries, max_units=36):
    if locale not in FORM_LOCALES:
        raise ValueError('unsupported form locale')
    lemmas=parents(locale,entries(),max_units)
    accepted={}
    for entry in entries():
        for key,row in explicit_forms(locale,entry,lemmas,max_units):
            if row.word not in accepted:
                accepted[row.word]=(key,row)
            elif accepted[row.word] is not None and accepted[row.word][0]!=key:
                accepted[row.word]=None
    return [pair[1] for pair in accepted.values() if pair is not None]


def source_forms(locale,path,max_units=36):
    yield from select_forms(locale,lambda:json_entries(path),max_units)


def selftest():
    # Synthetic source structure for QA only. Never distributed as word data.
    def lemma(word,sid,gloss):
        return dict(lang_code='tr',word=word,pos='noun',senses=[dict(id=sid,glosses=[gloss])])
    def form(word,parent,sid,tags=('plural','form-of')):
        return dict(lang_code='tr',word=word,pos='noun',senses=[dict(id=sid,
            glosses=['grammatical form'],tags=list(tags),form_of=[dict(word=parent)])])
    data=[lemma('kitap','l1','book'),lemma('defter','l2','notebook'),
          form('kitaplar','kitap','f1'),form('defterler','defter','f2'),
          form('kitapları','kitap','f3'),form('kitapları','defter','f4'),
          form('kitabı','kitap','f5',('singular','form-of','obsolete')),
          form('kitaplarla','kitap','f6',('plural','instrumental','form-of'))]
    got={r.word:r for r in select_forms('tr',lambda:iter(data),20)}
    assert set(got)=={'kitaplar','defterler','kitaplarla'}
    assert got['kitaplar'].source_id=='f1;lemma=l1' and got['kitaplar'].meaning.endswith('book')
    assert not select_forms('tr',lambda:iter([lemma('kitap','a','book'),lemma('kitap','b','volume'),
                                            form('kitaplar','kitap','f1')]),20)
    print('ATTESTED FORM QA: distinct same-POS parents, explicit tags, long forms and ambiguity rejection')


if __name__=='__main__':
    selftest()
