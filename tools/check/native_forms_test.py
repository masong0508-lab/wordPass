#!/usr/bin/env python3
"""Offline source-policy regressions for append-only native grammatical forms."""
from copy import deepcopy
import gzip
import hashlib
import importlib
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'experiments/cjk'))
from import_lexicons import Candidate


class FormsTests(unittest.TestCase):
    def setUp(self):
        self.assertIsNotNone(importlib.util.find_spec('import_forms'), 'missing forms importer')
        self.mod = importlib.import_module('import_forms')
        self.lemma = {'word': 'κόσμος', 'pos': 'noun', 'lang_code': 'el',
                      'forms': [{'form': 'kósmos', 'tags': ['romanization']}],
                      'senses': [{'id': 'lemma-world', 'glosses': ['world']} ]}
        self.form = {'word': 'κόσμου', 'pos': 'noun', 'lang_code': 'el',
                     'forms': [{'form': 'kósmou', 'tags': ['romanization']}],
                     'senses': [{'id': 'form-world', 'tags': ['form-of', 'genitive', 'singular'],
                                 'form_of': [{'word': 'κόσμος'}],
                                 'glosses': ['genitive singular of κόσμος (kósmos)']}]}
        self.existing = {'κόσμος': Candidate('κόσμος', 'kósmos', 'world', 'lemma-world')}

    def index(self, entries=None, existing=None):
        return self.mod.collect_lemmas('el', entries or [self.lemma],
                                      self.existing if existing is None else existing)

    def select(self, form=None, index=None):
        return self.mod.form_candidate('el', form or self.form,
                                       self.index() if index is None else index)

    def test_attested_case_preserves_reading_definition_and_both_source_ids(self):
        row = self.select()
        self.assertEqual((row.word, row.reading, row.meaning),
                         ('κόσμου', 'kósmou', 'Noun form (genitive singular): world'))
        self.assertIn('form-world', row.source_id)
        self.assertIn('lemma-world', row.source_id)

    def test_parent_must_be_existing_and_same_part_of_speech(self):
        self.assertIsNone(self.select(index=self.index(existing={})))
        form = deepcopy(self.form)
        form['pos'] = 'adj'
        self.assertIsNone(self.select(form))
        form['pos'] = 'name'
        self.assertIsNone(self.select(form))

    def test_ambiguous_parent_meanings_are_rejected_in_any_order(self):
        other = deepcopy(self.lemma)
        other['senses'][0] = {'id': 'lemma-order', 'glosses': ['order']}
        for entries in ([self.lemma, other], [other, self.lemma]):
            with self.subTest(entries=entries):
                self.assertIsNone(self.select(index=self.index(entries=entries)))

    def test_multiple_accepted_senses_in_one_parent_entry_are_ambiguous(self):
        for senses in ([{'id': 'lemma-world', 'glosses': ['world']},
                        {'id': 'lemma-order', 'glosses': ['order']}],
                       [{'id': 'lemma-order', 'glosses': ['order']},
                        {'id': 'lemma-world', 'glosses': ['world']}]):
            lemma = deepcopy(self.lemma)
            lemma['senses'] = senses
            self.assertIsNone(self.select(index=self.index(entries=[lemma])))

    def test_parent_must_match_the_previously_selected_source_sense_and_meaning(self):
        for old in (Candidate('κόσμος', 'kósmos', 'world', 'another-sense'),
                    Candidate('κόσμος', 'kósmos', 'order', 'lemma-world'), None):
            self.assertIsNone(self.select(index=self.index(existing={'κόσμος': old})))

    def test_existing_spelling_with_a_different_selected_part_of_speech_is_rejected(self):
        adjective = {'word': 'acı', 'pos': 'adj', 'lang_code': 'tr',
                     'senses': [{'id': 'aci-adjective', 'glosses': ['bitter, acrid']}]}
        noun = {'word': 'acı', 'pos': 'noun', 'lang_code': 'tr',
                'senses': [{'id': 'aci-noun', 'glosses': ['pain, suffering, ache']}]}
        existing = {'acı': Candidate('acı', 'acı', 'bitter, acrid', 'aci-adjective')}
        for entries in ([adjective, noun], [noun, adjective]):
            index = self.mod.collect_lemmas('tr', entries, existing)
            self.assertIn(('acı', 'adj'), index)
            self.assertNotIn(('acı', 'noun'), index)

    def test_repeated_identical_parent_definition_is_not_ambiguous(self):
        self.assertIsNotNone(self.select(index=self.index(entries=[self.lemma, self.lemma])))

    def test_form_with_multiple_eligible_parents_is_rejected_within_or_across_entries(self):
        other = deepcopy(self.lemma)
        other['word'] = 'κόσμο'
        other['senses'] = [{'id': 'other-parent', 'glosses': ['order']}]
        existing = dict(self.existing, κόσμο=Candidate('κόσμο', 'kósmo', 'order', 'other-parent'))
        second = deepcopy(self.form)
        second['senses'][0]['id'] = 'other-form'
        second['senses'][0]['form_of'] = [{'word': 'κόσμο'}]
        combined = deepcopy(self.form)
        combined['senses'].extend(second['senses'])
        index = self.index(entries=[self.lemma, other], existing=existing)
        self.assertIsNone(self.select(combined, index))
        for forms in ([self.form, second], [second, self.form], [combined]):
            entries = [self.lemma, other, *forms]
            self.assertEqual(self.mod.select_forms('el', lambda: iter(entries), existing), [])

    def test_syncretic_cases_of_the_same_parent_keep_the_first_attested_label(self):
        other = deepcopy(self.form)
        other['senses'][0]['id'] = 'other-case'
        other['senses'][0]['tags'] = ['form-of', 'accusative', 'plural']
        entries = [self.lemma, self.form, other]
        rows = self.mod.select_forms('el', lambda: iter(entries), self.existing)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0].meaning, 'Noun form (genitive singular): world')

    def test_unknown_and_disallowed_tags_are_not_silently_dropped(self):
        for tag in ('archaic', 'dialectal', 'rare', 'offensive', 'proper-noun',
                    'Cyprus', 'unknown-feature', 'possessive'):
            form = deepcopy(self.form)
            form['senses'][0]['tags'].append(tag)
            with self.subTest(tag=tag):
                self.assertIsNone(self.select(form))
            form = deepcopy(self.form)
            form['tags'] = [tag]
            with self.subTest(entry_tag=tag):
                self.assertIsNone(self.select(form))

    def test_parent_names_and_obsolete_parent_entries_are_rejected(self):
        for field, value in [('tags', ['proper-noun']), ('tags', ['archaic']),
                             ('tags', ['Cyprus'])]:
            lemma = deepcopy(self.lemma)
            lemma[field] = value
            self.assertIsNone(self.select(index=self.index(entries=[lemma])))

    def test_parent_requires_explicit_source_sense_identity(self):
        lemma = deepcopy(self.lemma)
        del lemma['senses'][0]['id']
        self.assertIsNone(self.select(index=self.index(entries=[lemma])))

    def test_form_requires_explicit_unique_reference_and_source_id(self):
        for change in ({'form_of': []}, {'form_of': [{'word': 'κόσμος'}, {'word': 'άλλος'}]},
                       {'id': ''}, {'tags': ['genitive', 'singular']},
                       {'tags': ['form-of']}, {'alt_of': [{'word': 'κόσμος'}]},
                       {'glosses': []}):
            form = deepcopy(self.form)
            form['senses'][0].update(change)
            with self.subTest(change=change):
                self.assertIsNone(self.select(form))

    def test_native_script_length_and_romanization_checks(self):
        for spelling in ('Κόσμου', 'κόσμου!', 'κοσμουx', 'α', 'κόσμουου'):
            form = deepcopy(self.form)
            form['word'] = spelling
            with self.subTest(spelling=spelling):
                self.assertIsNone(self.select(form))
        form = deepcopy(self.form)
        form['forms'][0]['form'] = 'ko\u0301smou'
        self.assertEqual(self.select(form).reading, 'kósmou')

    def test_overlong_meanings_are_rejected_instead_of_truncated(self):
        lemma = deepcopy(self.lemma)
        lemma['senses'][0]['glosses'] = ['x' * 250]
        self.assertIsNone(self.select(index=self.index(entries=[lemma])))

    def test_only_attested_noun_and_adjective_declensions_are_admitted(self):
        lemma = {'word': 'ev', 'pos': 'noun', 'lang_code': 'tr',
                 'senses': [{'id': 'ev-noun', 'glosses': ['house']} ]}
        form = {'word': 'evler', 'pos': 'noun', 'lang_code': 'tr',
                'senses': [{'id': 'evler-noun', 'glosses': ['plural of ev'],
                            'tags': ['form-of', 'plural'], 'form_of': [{'word': 'ev'}]}]}
        index = self.mod.collect_lemmas('tr', [lemma],
                                      {'ev': Candidate('ev', 'ev', 'house', 'ev-noun')})
        row = self.mod.form_candidate('tr', form, index)
        self.assertEqual((row.word, row.reading, row.meaning),
                         ('evler', 'evler', 'Noun form (plural): house'))
        self.assertIsNone(self.mod.form_candidate('id', form, index))

    def test_selection_is_stable_and_excludes_existing_and_duplicate_forms(self):
        entries = [self.lemma, self.form, deepcopy(self.form)]
        rows = self.mod.select_forms('el', lambda: iter(entries), self.existing)
        self.assertEqual([row.word for row in rows], ['κόσμου'])
        self.assertEqual(rows, self.mod.select_forms('el', lambda: iter(entries), self.existing))
        self.assertEqual(self.mod.select_forms('el', lambda: iter(entries),
                                              dict(self.existing, κόσμου=None)), [])


class SupplementBuildTests(unittest.TestCase):
    def test_previous_selected_files_remain_byte_identical(self):
        root = Path(__file__).resolve().parents[2]/'experiments/cjk'
        pins = json.loads((root/'published_expanded_09246ec.json').read_text())['locales']
        for locale, pin in pins.items():
            with self.subTest(locale=locale):
                self.assertEqual(hashlib.sha256((root/'imported'/pin['selection_filename']).read_bytes()).hexdigest(),
                                 pin['selection_sha256_gzip'])

    def test_committed_supplements_are_valid_unique_and_disjoint(self):
        import gen_expanded
        from import_lexicons import units_for
        from pack_format import decode_pack, metadata_bytes
        root = Path(__file__).resolve().parents[2]/'experiments/cjk'
        manifest = json.loads((root/'imported/SOURCES.json').read_text())
        for locale, index in [('el', 7), ('tr', 6)]:
            with self.subTest(locale=locale):
                inputs, _, expected_total = gen_expanded.selection_spec(manifest, locale)
                self.assertEqual(len(inputs), 2)
                with gzip.open(root/'imported/baseline'/f'{index}.bin.gz', 'rb') as stream:
                    base = decode_pack(stream.read())
                known = {tuple(t) for t, _, _ in base['records']}
                for item in inputs:
                    rows = list(gen_expanded.selected(root/'imported'/item['filename'], item['sha256_gzip']))
                    self.assertEqual(len(rows), item['added'])
                    for row in rows:
                        tiles = tuple(ord(c) for c in units_for(locale, row.word))
                        self.assertNotIn(tiles, known)
                        known.add(tiles)
                        metadata_bytes(row.reading, row.meaning)
                        self.assertTrue(row.source_id)
                self.assertEqual(len(known), expected_total)

    def test_supplements_follow_the_unchanged_primary_selection(self):
        from import_lexicons import Candidate, write_rows
        import gen_expanded
        spec = getattr(gen_expanded, 'selection_spec', None)
        self.assertTrue(callable(spec), 'generator has no append-only supplement contract')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            rows = [Candidate('κόσμος', 'kósmos', 'world', 'base'),
                    Candidate('κόσμου', 'kósmou', 'Noun form (genitive singular): world', 'form')]
            entries = []
            for name, row in zip(('el.tsv.gz', 'el-forms.tsv.gz'), rows):
                path = root / name
                write_rows(path, [row])
                entries.append({'filename': name,
                                'sha256_gzip': hashlib.sha256(path.read_bytes()).hexdigest()})
            base = dict(entries[0], added=1, total=94)
            supplement = dict(entries[1], added=1, previous_total=94, total=95,
                              base_selection_sha256_gzip=entries[0]['sha256_gzip'])
            manifest = {'selections': {'el': base}, 'supplements': {'el': supplement}}
            sources, added, total = spec(manifest, 'el')
            actual = [row for item in sources
                      for row in gen_expanded.selected(root/item['filename'], item['sha256_gzip'])]
            self.assertEqual([row.word for row in actual], [row.word for row in rows])
            self.assertEqual((added, total), (2, 95))
            self.assertEqual(spec({'selections': {'el': base}}, 'el'), ([base], 1, 94))
            for change in ({'previous_total': 93}, {'total': 96}, {'added': -1},
                           {'base_selection_sha256_gzip': 'wrong'}):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    spec({'selections': {'el': base},
                          'supplements': {'el': dict(supplement, **change)}}, 'el')
            (root/'el-forms.tsv.gz').write_bytes(gzip.compress(b'changed\n'))
            with self.assertRaises(ValueError):
                list(gen_expanded.selected(root/'el-forms.tsv.gz', entries[1]['sha256_gzip']))


if __name__ == '__main__':
    unittest.main()
