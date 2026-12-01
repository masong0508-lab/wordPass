#!/usr/bin/env python3
"""Make reproducible offline selections from checksum-pinned dictionary snapshots."""
import argparse
from dataclasses import dataclass
import gzip
import hashlib
import importlib.metadata
import json
from pathlib import Path
import re
import unicodedata as ud
import xml.etree.ElementTree as ET

import gen_extended
from pack_format import metadata_bytes

ROOT = Path(__file__).resolve().parent
LOCALES = ('zh-Hans','zh-Hant','ja','ko','hi','id','tr','el')
POS = frozenset('noun verb adj adv num pron det conj prep postp intj particle'.split())
BAD_TAGS = frozenset('form-of alt-of abbreviation acronym initialism archaic obsolete dated rare '
                     'dialectal dialect nonstandard misspelling eye-dialect offensive derogatory '
                     'vulgar slur proper-noun surname given-name romanization historical historic name '
                     'uncommon regional proscribed'.split())
# Regional and nonstandard varieties explicitly tagged in the pinned snapshots.
REGIONAL = frozenset('Yukjin Gyeongsang Yanbian Hamgyong Gangwon Seoul Harbin Koryo-mar Dandong '
                     'Shenyang North-Korea South-Korea Russia China Japan US UK Canada Northern '
                     'Southern Eastern Western Southeastern Southwestern South North Middle '
                     'Kaliarda Egyptiot Cyprus Katharevousa Jakarta Prokem Medan Riau Borneo Banten '
                     'West-Java Bombay Delhi Hinglish Konya Lubunyaca Afyonkarahisar Adana Antalya '
                     'Bulgaria Denizli'.split())
LEXICAL_REFERENCE = re.compile(
    r'\b(?:abbreviation|acronym|initialism|misspelling|clipping|contraction|shortening) (?:of|for)\b|'
    r'\b(?:basic|imperative|apheretic|apocopic|syncopic|possessive|contracted|variant|'
    r'alternative|censored|nonstandard|misspelled|filter-avoidance|colloquial) (?:form|spelling) of\b|'
    r'\b(?:basic/imperative|accusative|dative|genitive|nominative|participle|imperative|tense)'
    r'(?: singular| plural)? of\b|^a (?:(?:male|female|unisex) )?given name\b|'
    r'^(?:the )?name of the (?:Latin|Greek) (?:script )?letter\b',re.I)
SOURCE_CATEGORY = re.compile(r'(?:given names|proper nouns|surnames|letter names|'
                             r'non-lemma forms|verb forms|noun forms|misspellings)$',re.I)
BAD_GLOSS = re.compile(
    r'^(?:(?:alternative|obsolete|archaic|dated|rare|dialectal|regional) '
    r'(?:form|spelling|name|variant) (?:of|for)\b|(?:synonym|inflection|plural|past tense) of\b|'
    r'a (?:surname|given name)\b)', re.I)
# A bare English adjective may be the translation itself ("rare, precious").
# Delimiters identify textual usage labels; structured usage tags are checked separately.
USAGE_WORD = r'(?:obsolete|archaic|dated|dialectal|rare|regional)'
USAGE_LABEL = re.compile(
    rf'^(?:\({USAGE_WORD}(?:\s*[,;][^)]*)?\)|{USAGE_WORD}\s*:)', re.I)
PUNCTUATION = str.maketrans({'’':"'", '‘':"'", '“':'"', '”':'"', '–':'-', '—':'--',
                              '…':'...', '\xa0':' '})
# An orthographic unit has one base or conjunct, at most one dependent vowel,
# then optional nasalization and visarga. Check before the existing segmenter.
HINDI_CONSONANT = '[क-ह]़?'
HINDI_UNIT = re.compile('(?:'+HINDI_CONSONANT+'(?:्'+HINDI_CONSONANT+')*[ऺऻा-ौॎॏॕ-ॗॢॣ]?|[ऄ-औ])[ऀ-ं]?ः?')
CEDICT = re.compile(r'^(\S+) (\S+) \[([^\]]+)\] /(.+)/$')
BAD_CHINESE = re.compile(r'^(?:CL:|see |also written |same as |used in |surname\b)|'
                         r'\b(?:variant of|abbr\.|abbreviation|archaic|obsolete|dialect(?:al)?|'
                         r'misspelling|vulgar|derogatory|rare(?:ly)? (?:used|form)|Taiwan pr\.)|'
                         r'\((?:Tw|Cantonese|Taiwanese|dialect|dialectal|archaic|rare|old)\)', re.I)
BAD_JAPANESE = re.compile(r'\b(?:abbreviation|archaic|dated|derogatory|historical term|'
                          r'obsolete|rare|vulgar|slur|offensive|unclassified name|surname)\b', re.I)

# The JMdict DTD expands these JMnedict name types inside <misc>. Fields
# such as fiction or religion can also label common words in <field>, so
# check the source element as well as the value.
JP_NAME_TYPES = frozenset({
    'character', 'company name', 'creature', 'deity', 'document', 'event', 'fiction',
    'given name or forename, gender not specified', 'group', 'legend', 'mythology',
    'object', 'organization name', 'other', 'full name of a particular person',
    'place name', 'product name', 'religion', 'service', 'ship name', 'railway station',
    'family or surname', 'unclassified name', 'work of art, literature, music, etc. name',
})
FIRST_PERSON = re.compile(r"^I(?:$| [a-z]|['’](?:m|ll|d|ve)\b)")


@dataclass(frozen=True, slots=True)
class Candidate:
    word: str
    reading: str
    meaning: str
    source_id: str
    priority: int = 100
    rank_word: str = ''


def units_for(locale, word, max_units=6):
    if not word or word != ud.normalize('NFC',word):
        return None
    if locale in LOCALES[:3]:
        def playable(c):
            cp = ord(c)
            if 0x3400 <= cp <= 0x4dbf or 0x4e00 <= cp <= 0x9fff:
                return True
            return (locale == 'ja' and (c in '々ー' or
                    0x3041 <= cp <= 0x3096 or 0x30a1 <= cp <= 0x30fa))
        if not all(playable(c) for c in word):
            return None
        units = tuple(word)
    else:
        if locale == 'el' and not word.islower():
            return None
        try:
            units = tuple(gen_extended.split_word(locale,word))
        except (AssertionError,ValueError):
            return None
        if locale == 'hi' and not all(HINDI_UNIT.fullmatch(u) for u in units):
            return None
    return units if 2 <= len(units) <= max_units else None


def candidate(word, reading, gloss, source_id, priority=100, rank_word=''):
    gloss = gloss.translate(PUNCTUATION).strip()
    # Uncombined marks cannot be positioned against a previous cell by the DS.
    if any(ud.category(c).startswith(('M','C')) for c in reading):
        return None
    try:
        metadata_bytes(reading,gloss)
    except ValueError:
        return None
    return Candidate(word,reading,gloss,source_id,priority,rank_word)


def kaikki_meaning(sense):
    path = [gloss.strip() for gloss in sense.get('glosses',())]
    if not path or not path[-1] or path[-1].endswith(':'):
        return None
    meaning = ''
    for gloss in path:
        if (not gloss or BAD_GLOSS.search(gloss) or LEXICAL_REFERENCE.search(gloss) or
                re.match(r'^[A-Z][\w-]+ form of ',gloss) or
                USAGE_LABEL.match(gloss)):
            return None
        if meaning:
            meaning += ' ' if meaning.endswith((':',';','.','!','?')) else '; '
        meaning += gloss
    return meaning


def kaikki(locale, entry, max_units=6):
    word = entry.get('word','')
    if (entry.get('lang_code') != locale or entry.get('pos') not in POS or
            BAD_TAGS.intersection(entry.get('tags',())) or not units_for(locale,word,max_units)):
        return None
    for sense in entry.get('senses',()):
        categories = [c.get('name','') if isinstance(c,dict) else c
                      for c in sense.get('categories',())]
        if ('form_of' in sense or 'alt_of' in sense or
                BAD_TAGS.intersection(sense.get('tags',())) or
                REGIONAL.intersection(sense.get('tags',())) or
                any(SOURCE_CATEGORY.search(c) for c in categories)):
            continue
        meaning = kaikki_meaning(sense)
        if meaning is None:
            continue
        # Turkish and Indonesian are already written in the Latin alphabet.
        reading = word if locale in ('tr','id') else next(
            (f['form'] for f in entry.get('forms',()) if f.get('tags') == ['romanization']
             and f.get('form') and not f.get('source')), '')
        return candidate(word, ud.normalize('NFC',reading), meaning,
                         sense.get('id',word))
    return None


def chinese(line, number, max_units=6):
    match = CEDICT.fullmatch(line.rstrip())
    if not match:
        return ()
    traditional, simplified, reading, senses = match.groups()
    if (not re.fullmatch(r"[a-zü:0-5 ',-]+",reading) or
            not all(units_for(loc,word,max_units) for loc,word in zip(LOCALES,(simplified,traditional)))):
        return ()
    for gloss in senses.split('/'):
        if not gloss or BAD_CHINESE.search(gloss):
            continue
        pair = tuple(candidate(word,reading,gloss,str(number),rank_word=simplified)
                     for word in (simplified,traditional))
        return pair if all(pair) else ()
    return ()


def tags(node, path):
    return [element.text for element in node.findall(path) if element.text]


def jp_candidate(entry, word, reading_node, kanji_node, usually_kana=False):
    reading = reading_node.findtext('reb','')
    pri = tags(reading_node,'re_pri')
    if kanji_node is not None:
        pri += tags(kanji_node,'ke_pri')
    priority = min([100] + [0 for p in pri if p in ('news1','ichi1','spec1','spec2','gai1')]
                   + [int(p[2:]) for p in pri if re.fullmatch(r'nf\d\d',p)])
    pos = []
    for number,sense in enumerate(entry.findall('sense'),1):
        pos = tags(sense,'pos') or pos
        misc = tags(sense,'misc')
        if usually_kana and 'word usually written using kana alone' not in misc:
            continue
        restricted_k = tags(sense,'stagk')
        restricted_r = tags(sense,'stagr')
        if ((restricted_k and (kanji_node is None or word not in restricted_k)) or
                (restricted_r and reading not in restricted_r) or sense.find('dial') is not None or
                'proper noun' in pos or JP_NAME_TYPES.intersection(misc) or
                any(BAD_JAPANESE.search(t) for t in misc + pos)):
            continue
        gloss = next((g.text for g in sense.findall('gloss') if g.text and
                      g.get('{http://www.w3.org/XML/1998/namespace}lang','eng')=='eng'), None)
        if gloss is not None:
            gloss = gloss.strip()
            if gloss[:1].isupper() and not FIRST_PERSON.match(gloss):
                continue
            return candidate(word,reading,gloss,f"{entry.findtext('ent_seq')}:{number}",priority)
    return None


def japanese(entry, max_units=6):
    readings = [r for r in entry.findall('r_ele') if r.find('re_inf') is None]
    kanji = entry.findall('k_ele')
    for spelling in kanji:
        word = spelling.findtext('keb','')
        if spelling.find('ke_inf') is not None or not units_for('ja',word,max_units):
            continue
        for r in readings:
            restricted = tags(r,'re_restr')
            if r.find('re_nokanji') is not None or (restricted and word not in restricted):
                continue
            row = jp_candidate(entry,word,r,spelling)
            if row:
                yield row
                break
    for r in readings:
        word = r.findtext('reb','')
        if units_for('ja',word,max_units):
            needs_kana_label = bool(kanji) and r.find('re_nokanji') is None
            row = jp_candidate(entry,word,r,None,usually_kana=needs_kana_label)
            if row:
                yield row


def source_rows(locale,path,max_units=6):
    """Read source-attested candidates; larger limits are for offline QA only."""
    with gzip.open(path,'rt',encoding='utf8') as stream:
        if locale == 'ja':
            # Remove processed subtrees from the root, including their shells.
            events = ET.iterparse(stream,events=('start','end'))
            _,root = next(events)
            for event,node in events:
                if event=='end' and node.tag=='entry':
                    yield from japanese(node,max_units)
                    root.clear()
        elif locale.startswith('zh-'):
            index = LOCALES.index(locale)
            for number,line in enumerate(stream,1):
                pair = chinese(line,number,max_units)
                if pair:
                    yield pair[index]
        else:
            for line in stream:
                row = kaikki(locale,json.loads(line),max_units)
                if row:
                    yield row


def sha256(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()


def ranked(locale, path):
    import langcodes
    from wordfreq import get_frequency_dict, get_frequency_list
    from wordfreq.preprocess import preprocess_text
    lang = 'zh' if locale.startswith('zh-') else locale
    language = langcodes.get(lang)
    frequencies = get_frequency_dict(lang)
    if lang=='zh':
        from wordfreq.chinese import simplify_chinese
    best = {}
    for index,row in enumerate(source_rows(locale,path)):
        key = preprocess_text(row.rank_word or row.word,language)
        if lang=='zh':
            key = simplify_chinese(key)
        order = (-frequencies.get(key,0.0), row.priority, index)
        if row.word not in best or order < best[row.word][0]:
            best[row.word] = (order,row)
    get_frequency_dict.cache_clear()
    get_frequency_list.cache_clear()
    return [row for _,row in sorted(best.values(),key=lambda item:item[0])]


def write_rows(path, rows):
    with path.open('wb') as out, gzip.GzipFile(filename='',mode='wb',fileobj=out,mtime=0) as gz:
        for row in rows:
            gz.write(('\t'.join((row.word,row.reading,row.meaning,row.source_id))+'\n').encode('utf8'))


def main():
    from gen_expanded import Baselines, Renderer, extend
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sources',type=Path,required=True,help='directory of pinned compressed sources')
    p.add_argument('--out',type=Path,default=ROOT/'imported')
    p.add_argument('--baseline',type=Path,help='existing gen_extended.py --include-greek output')
    args = p.parse_args()
    seeds = json.loads((ROOT/'imported/SOURCES.json').read_text())
    if importlib.metadata.version('wordfreq') != seeds['wordfreq']['version']:
        p.error('wordfreq 3.1.1 required')
    args.out.mkdir(parents=True,exist_ok=True)
    seeds['selections'] = {}
    with Baselines(args.baseline) as baseline:
        for i,locale in enumerate(LOCALES):
            info = next(s for s in seeds['sources'] if locale in s['locales'])
            path = args.sources/info['filename']
            if sha256(path) != info['sha256_gzip']:
                raise ValueError(f'{path}: snapshot SHA-256 mismatch')
            rows = ranked(locale,path)
            old,ids = baseline.get(i)
            _,_,_,added = extend(locale,old,rows,ids,Renderer(locale))
            dest = args.out/(locale+'.tsv.gz')
            write_rows(dest,added)
            seeds['selections'][locale] = dict(candidates=len(rows), added=len(added),
                baseline=len(old['records']), total=len(old['records'])+len(added),
                sha256_gzip=sha256(dest), filename=dest.name)
            print(locale,seeds['selections'][locale],flush=True)
    (args.out/'SOURCES.json').write_text(json.dumps(seeds,ensure_ascii=False,indent=2)+'\n')


if __name__=='__main__':
    main()
