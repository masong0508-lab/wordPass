#!/usr/bin/env python3
"""Source-policy tests run offline without wordfreq or the upstream dumps."""
import importlib
import importlib.util
from pathlib import Path
import sys
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'experiments/cjk'))


class ImportTests(unittest.TestCase):
    def setUp(self):
        self.assertIsNotNone(importlib.util.find_spec('import_lexicons'), 'missing importer')
        self.imp = importlib.import_module('import_lexicons')

    def test_jmdict_form_and_sense_restrictions(self):
        entry = ET.fromstring("""<entry><ent_seq>12</ent_seq>
        <k_ele><keb>甲乙</keb></k_ele><k_ele><keb>乙甲</keb></k_ele>
        <r_ele><reb>かな</reb><re_nokanji/></r_ele>
        <r_ele><reb>こう</reb><re_restr>甲乙</re_restr></r_ele>
        <r_ele><reb>おつ</reb><re_restr>乙甲</re_restr></r_ele>
        <sense><misc>archaic</misc><gloss>first archaic gloss</gloss></sense>
        <sense><stagk>乙甲</stagk><stagr>おつ</stagr><gloss>second spelling</gloss></sense>
        <sense><stagr>こう</stagr><gloss>first spelling</gloss></sense>
        <sense><stagr>かな</stagr><gloss>kana only</gloss></sense></entry>""")
        self.assertEqual([(c.word, c.reading, c.meaning) for c in self.imp.japanese(entry)],
                         [('甲乙','こう','first spelling'), ('乙甲','おつ','second spelling'),
                          ('かな','かな','kana only')])

    def test_source_gloss_and_native_spelling(self):
        entry = {'word':'ışık','pos':'noun','lang_code':'tr',
                 'senses':[{'tags':['form-of'],'glosses':['inflected']},
                           {'glosses':['The first applicable definition is kept in full.'], 'id':'sense-a'},
                           {'glosses':['shorter']}]}
        row = self.imp.kaikki('tr', entry)
        self.assertEqual((row.word, row.reading, row.meaning, row.source_id),
                         ('ışık','ışık','The first applicable definition is kept in full.', 'sense-a'))
        entry['senses'][1]['glosses'] = ['x' * 256]
        self.assertIsNone(self.imp.kaikki('tr',entry))

    def test_source_romanization_and_missing_reading(self):
        entry = {'word':'κόσμος','lang_code':'el','pos':'noun','senses':[{'glosses':['world']}]}
        self.assertEqual(self.imp.kaikki('el',entry).reading, '')
        entry['forms'] = [{'tags':['romanization'],'form':'kósmos'}]
        row = self.imp.kaikki('el', entry)
        self.assertEqual((row.word,row.reading), ('κόσμος','kósmos'))

    def test_unstructured_wiktionary_forms_and_region_labels(self):
        for gloss,tags,category in [
                ('syllabic abbreviation of pemilihan umum',[], ''),
                ('second-person singular possessive form of hal',[], ''),
                ('basic/imperative of menganggap',[], ''),
                ('a female given name from Latin',[], ''),
                ('Ordu form of azaski',[], 'Ordu Turkish'),
                ('a dog',['Gyeongsang'],''),
                ('The name of the Latin script letter V/v.',[], 'Latin letter names')]:
            entry = {'word':'usul', 'lang_code':'tr', 'pos':'noun',
                     'senses':[{'glosses':[gloss], 'tags':tags, 'categories':[{'name':category}]}]}
            with self.subTest(gloss=gloss,tags=tags):
                self.assertIsNone(self.imp.kaikki('tr',entry))

    def test_usually_kana_spelling_uses_applicable_sense(self):
        entry=ET.fromstring("""<entry><ent_seq>123</ent_seq><k_ele><keb>物事</keb></k_ele>
        <r_ele><reb>ものごと</reb></r_ele>
        <sense><stagk>異形</stagk><misc>word usually written using kana alone</misc><gloss>wrong</gloss></sense>
        <sense><misc>word usually written using kana alone</misc><gloss>things</gloss></sense></entry>""")
        self.assertEqual([(c.word,c.reading,c.meaning) for c in self.imp.japanese(entry)],
                         [('物事','ものごと','things'),('ものごと','ものごと','things')])

    def test_jmdict_name_categories_and_untagged_capitals(self):
        for field,value in [('misc','full name of a particular person'), ('pos','proper noun'),
                            ('misc','place name'), ('misc','given name or forename, gender not specified'),
                            ('misc','railway station')]:
            with self.subTest(field=field, value=value):
                entry = ET.fromstring(f"""<entry><r_ele><reb>かな</reb></r_ele>
                    <sense><{field}>{value}</{field}><gloss>some title</gloss></sense></entry>""")
                self.assertEqual(list(self.imp.japanese(entry)), [])
        for gloss in ['Tokyo', 'Japan', 'Japanese crested ibis', 'I Ching']:
            with self.subTest(gloss=gloss):
                entry = ET.fromstring(f"""<entry><ent_seq>100</ent_seq><r_ele><reb>かな</reb></r_ele>
                    <sense><gloss>{gloss}</gloss></sense><sense><gloss>a common word</gloss></sense></entry>""")
                row, = self.imp.japanese(entry)
                self.assertEqual((row.meaning,row.source_id),('a common word','100:2'))
        for gloss in ['I', "I'm sorry", 'I see']:
            entry = ET.fromstring(f"""<entry><r_ele><reb>かな</reb></r_ele>
                <sense><gloss>{gloss}</gloss></sense></entry>""")
            self.assertEqual(next(self.imp.japanese(entry)).meaning, gloss)

    def test_kaikki_complete_nested_greek_and_indonesian_meanings(self):
        for locale, word, glosses, expected in [
                ('el','λίθος',['masculine form:','stone (building material)'],
                 'masculine form: stone (building material)'),
                ('id','oral',['oral:', 'relating to the mouth'], 'oral: relating to the mouth')]:
            entry = {'lang_code':locale,'word':word,'pos':'noun','senses':[{'glosses':glosses}]}
            with self.subTest(locale=locale):
                self.assertEqual(self.imp.kaikki(locale,entry).meaning, expected)

    def test_kaikki_qualifiers_apply_across_the_complete_path(self):
        for path in [['(obsolete)', 'relating to the mouth'],
                     ['oral:', 'syllabic abbreviation of another word'],
                     ['oral:', 'archaic:', 'a usage']]:
            entry = {'lang_code':'id','word':'oral','pos':'adj',
                     'senses':[{'glosses':path},{'glosses':['spoken rather than written']}]}
            with self.subTest(path=path):
                self.assertEqual(self.imp.kaikki('id',entry).meaning,'spoken rather than written')

    def test_usage_words_as_translations_and_as_labels(self):
        def select(glosses, tags=()):
            entry = {'lang_code':'tr', 'word':'nadir', 'pos':'adj',
                     'senses':[{'glosses':glosses, 'tags':tags}]}
            return self.imp.kaikki('tr',entry)

        for gloss in ['rare','rare, precious','rare earth metal','archaic',
                      'archaic language','regional, territorial','dated clothing']:
            with self.subTest(gloss=gloss):
                row = select([gloss])
                self.assertIsNotNone(row)
                self.assertEqual(row.meaning,gloss)
        for path in [['(rare)','precious'],['rare:','precious'],['(rare, archaic) precious'],
                     ['rare spelling of a word'],['archaic form of a word']]:
            with self.subTest(path=path):
                self.assertIsNone(select(path))
        self.assertIsNone(select(['precious'], tags=['rare']))

    def test_cedict_old_senses(self):
        pair = self.imp.chinese('轎車 轿车 [jiao4 che1] /(old) enclosed carriage/(automotive) sedan/',1)
        self.assertEqual([row.meaning for row in pair], ['(automotive) sedan']*2)
        self.assertEqual(self.imp.chinese('管家 管家 [guan3 jia1] /(old) butler/',1), ())

    def test_hindi_units_and_script_filter(self):
        self.assertEqual(self.imp.units_for('hi','किताब'), ('कि','ता','ब'))
        for bad in ('िक','क्','्क','कािम','कं्क'):
            self.assertIsNone(self.imp.units_for('hi',bad), bad)
        for loc,bad in [('el','Κόσμος'), ('tr','IŞIK'), ('ja','か・な')]:
            self.assertIsNone(self.imp.units_for(loc,bad))

    def test_paired_chinese_lexical_sense(self):
        line = '後臺 后台 [hou4 tai2] /variant of XYZ/backstage/other gloss/'
        simplified, traditional = self.imp.chinese(line, 42)
        self.assertEqual((simplified.word,traditional.word,simplified.meaning,
                          traditional.reading), ('后台','後臺','backstage','hou4 tai2'))
        self.assertEqual(self.imp.chinese('北京 北京 [Bei3 jing1] /Beijing/', 43), ())


if __name__=='__main__':
    unittest.main()
