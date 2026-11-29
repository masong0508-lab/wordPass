#!/usr/bin/env python3
"""Append attested modern declensions to the smallest native dictionaries.

Only the pinned Kaikki snapshots are accepted. Inflection suffixes are never
generated: each added spelling has its own source sense and resolves to an
existing, same-part-of-speech lemma with an unambiguous accepted meaning.
"""
import argparse
import gzip
import json
from pathlib import Path
import re
import unicodedata as ud

from import_lexicons import REGIONAL, ROOT, candidate, kaikki, sha256, units_for, write_rows

LOCALES = ('el', 'tr')
PARTS = {'noun': 'Noun', 'adj': 'Adjective'}
TAG_GROUPS = (
    ('definite', 'indefinite'),
    ('nominative', 'accusative', 'genitive', 'dative', 'vocative', 'ablative',
     'locative', 'instrumental', 'equative', 'comitative'),
    ('masculine', 'feminine', 'neuter'),
    ('singular', 'plural'),
)
ALLOWED_TAGS = frozenset(tag for group in TAG_GROUPS for tag in group) | {'form-of'}
BAD_CATEGORY = re.compile(r'(?:given names|proper nouns|surnames|letter names|misspellings)$', re.I)


def collect_lemmas(locale, entries, existing):
    """Match selected source senses, declining ambiguity within or across entries.

    Existing values are the selected Candidates, or None for legacy records
    without an explicit source identity. Those legacy spellings cannot qualify
    a new parent merely by matching their text.
    """
    meanings, matched = {}, {}
    for entry in entries:
        word, pos = entry.get('word', ''), entry.get('pos', '')
        prior = existing.get(word)
        if prior is None or pos not in PARTS or REGIONAL.intersection(entry.get('tags', ())):
            continue
        for sense in entry.get('senses', ()):
            row = kaikki(locale, dict(entry, senses=[sense]))
            if row is None or row.source_id != sense.get('id'):
                continue
            key = (word, pos)
            meanings.setdefault(key, set()).add(row.meaning)
            if (row.source_id, row.meaning) == (prior.source_id, prior.meaning):
                matched[key] = row
    return {key: row for key, row in matched.items() if len(meanings[key]) == 1}


def form_candidates(locale, entry, lemmas):
    word, pos = entry.get('word', ''), entry.get('pos', '')
    if (locale not in LOCALES or entry.get('lang_code') != locale or pos not in PARTS
            or not units_for(locale, word) or set(entry.get('tags', ())) - ALLOWED_TAGS):
        return
    for sense in entry.get('senses', ()):
        tags = set(entry.get('tags', ())) | set(sense.get('tags', ()))
        refs = sense.get('form_of', ())
        source_id = sense.get('id', '')
        categories = [c.get('name', '') if isinstance(c, dict) else c
                      for c in sense.get('categories', ())]
        if ('form-of' not in tags or tags - ALLOWED_TAGS or not tags & {'singular', 'plural'}
                or len(refs) != 1 or 'alt_of' in sense or not sense.get('glosses')
                or not source_id or any(c in source_id for c in '\t\r\n')
                or any(BAD_CATEGORY.search(c) for c in categories)):
            continue
        parent = refs[0].get('word', '')
        lemma = lemmas.get((parent, pos))
        if lemma is None or word == parent:
            continue
        label = ' '.join('/'.join(tag for tag in group if tag in tags)
                         for group in TAG_GROUPS if any(tag in tags for tag in group))
        reading = word if locale == 'tr' else next(
            (f['form'] for f in entry.get('forms', ()) if f.get('tags') == ['romanization']
             and f.get('form') and not f.get('source')), '')
        row = candidate(word, ud.normalize('NFC', reading),
                        f'{PARTS[pos]} form ({label}): {lemma.meaning}',
                        f'{source_id};lemma={lemma.source_id}', rank_word=parent)
        if row is not None:
            yield row


def form_candidate(locale, entry, lemmas):
    rows = list(form_candidates(locale, entry, lemmas))
    return rows[0] if rows and len({row.rank_word for row in rows}) == 1 else None


def select_forms(locale, entries, existing):
    """Two passes, bounded by the selected lemma/form count rather than dump size."""
    lemmas = collect_lemmas(locale, entries(), existing)
    rows = {}
    for entry in entries():
        word = entry.get('word', '')
        if word in existing:
            continue
        for row in form_candidates(locale, entry, lemmas):
            if word not in rows:
                rows[word] = row
            elif rows[word] is not None and rows[word].rank_word != row.rank_word:
                rows[word] = None
    return [row for row in rows.values() if row is not None]


def json_entries(path):
    with gzip.open(path, 'rt', encoding='utf8') as stream:
        for line in stream:
            yield json.loads(line)


def main():
    from gen_expanded import Baselines, Renderer, extend, selected
    from import_lexicons import LOCALES as PACK_LOCALES

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sources', type=Path, required=True)
    parser.add_argument('--locale', choices=LOCALES, action='append')
    args = parser.parse_args()
    source = ROOT / 'imported'
    manifest_path = source / 'SOURCES.json'
    manifest = json.loads(manifest_path.read_text())
    supplements = manifest.setdefault('supplements', {})
    with Baselines() as baseline:
        for locale in args.locale or LOCALES:
            provenance = next(item for item in manifest['sources'] if locale in item['locales'])
            snapshot = args.sources / provenance['filename']
            if sha256(snapshot) != provenance['sha256_gzip']:
                raise ValueError(f'{locale}: snapshot SHA-256 mismatch')
            selection = manifest['selections'][locale]
            old, ids = baseline.get(PACK_LOCALES.index(locale))
            render = Renderer(locale)
            records, glyphs, ids, base_added = extend(
                locale, old, selected(source / selection['filename'], selection['sha256_gzip']), ids, render)
            if len(records) != selection['total'] or len(base_added) != selection['added']:
                raise ValueError(f'{locale}: previous selection was not reproduced')
            prior = {''.join(chr(cp) for cp in record[0]): i for i, record in enumerate(records)}
            existing = dict.fromkeys(prior)
            existing.update((row.word, row) for row in base_added)
            rows = select_forms(locale, lambda: json_entries(snapshot), existing)
            # Existing vocabulary is already frequency-ranked. Keep forms of
            # those parents together without adding a new ranking dependency.
            rows.sort(key=lambda row: prior[row.rank_word])
            previous = dict(old, records=records, glyphs=glyphs)
            final, _, _, added = extend(locale, previous, rows, ids, render)
            if final[:len(records)] != records:
                raise ValueError(f'{locale}: existing records changed')
            path = source / f'{locale}-forms.tsv.gz'
            write_rows(path, added)
            supplements[locale] = {
                'filename': path.name, 'sha256_gzip': sha256(path), 'added': len(added),
                'previous_total': len(records), 'total': len(final), 'candidates': len(rows),
                'source_id': provenance['id'], 'source_sha256_gzip': provenance['sha256_gzip'],
                'base_selection_sha256_gzip': selection['sha256_gzip'],
                'policy': 'Attested modern noun/adjective declensions; parent matches selected source sense and POS; '
                          'ambiguous parent meanings, multiple qualifying parents and unknown tags rejected; '
                          'complete parent meaning; '
                          'source sense IDs retained; original record order unchanged.',
            }
            print(locale, json.dumps(supplements[locale], ensure_ascii=False), flush=True)
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')


if __name__ == '__main__':
    main()
