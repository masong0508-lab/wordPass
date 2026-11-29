#!/usr/bin/env python3
"""Build bounded CJK starter vocabulary and optional 16px raster glyphs."""
import argparse, json, unicodedata, struct, hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent
LOCALES = ("zh-Hans", "zh-Hant", "ja")
LABELS = ("简体中文", "繁體中文", "日本語")
FACES = ("Noto Sans CJK SC", "Noto Sans CJK TC", "Noto Sans CJK JP")

UI = {
    "SCORE": ("分数", "分數", "得点"),
    "ACCEPT": ("确认", "確認", "決定"),
    "CLEAR": ("清除", "清除", "消去"),
    "HINT": ("提示", "提示", "ヒント"),
    "OPEN": ("揭开", "揭開", "開く"),
    "CANCEL": ("取消", "取消", "取消"),
    "NEXT": ("继续", "繼續", "次へ"),
    "MENU": ("菜单", "選單", "メニュー"),
    "PASS": ("密码", "密碼", "暗号"),
    "MOVES": ("步数", "步數", "手数"),
    "DONE": ("找到密码", "找到密碼", "暗号発見"),
    "NEXT_BOARD": ("继续下一局", "繼續下一局", "次の盤面へ"),
    "LINK_TWO": ("至少连接两个字", "至少連接兩個字", "二文字以上つなぐ"),
    "UNKNOWN": ("词库中没有这个词", "詞庫中沒有這個詞", "語彙集にない単語"),
    "MAKE_WORD": ("连接文字组成词语", "連接文字組成詞語", "文字をつないで単語に"),
    "CLUE": ("待找字/未开格", "待找字/未開格", "残り字/未開封"),
    "OPEN_PROMPT": ("点按并松开以揭开", "點按並放開以揭開", "マスに触れて離す"),
    "WORD_PROMPT": ("连词取线索，揭格找密码", "連詞取線索，揭格找密碼", "単語で手掛かりを得る"),
    "NO_HINT": ("没有找到词", "沒有找到詞", "単語が見つからない"),
    "RECOVER": ("重排", "重排", "再配置"),
    "RECOVERY_COST": ("再按重排，耗费一步", "再按重排，耗費一步", "再配置は一手消費"),
    "RECOVERY_BLOCKED": ("没有相邻未开格", "沒有相鄰未開格", "隣接した未開封マスなし"),
    "SHELF": ("关卡", "關卡", "棚"),
    "HEAT": ("热度", "熱度", "熱量"),
    "FIRE_WARN": ("先灭火再揭开", "先滅火再揭開", "消火してから開く"),
    "FIRE_LOST": ("火势蔓延，失败", "火勢蔓延，失敗", "火が最下段に到達"),
    "RETRY": ("重试", "重試", "再挑戦"),
    "TRAIN_WORD": ("先点提示，再确认", "先點提示，再確認", "ヒントから単語を決定"),
    "TRAIN_OPEN": ("点揭开，再点格子", "點揭開，再點格子", "開くを選びマスに触れる"),
    "TRAIN_CLUE": ("数字表示相邻密码数", "數字表示相鄰密碼數", "数字は周囲の暗号の数"),
    "TRAIN_PASS": ("找齐全部密码字", "找齊全部密碼字", "暗号の文字を全部探す"),
}

def read_words():
    sets = {x: [] for x in LOCALES}
    seen = {x: set() for x in LOCALES}
    for lineno, line in enumerate((ROOT / "words.tsv").read_text(encoding="utf-8").splitlines(), 1):
        lang, word, reading, gloss = line.split("\t")
        assert lang in sets and word == unicodedata.normalize("NFC", word), lineno
        assert 2 <= len(word) <= 6 and all(0x3000 <= ord(c) <= 0xffff for c in word), lineno
        assert word not in seen[lang] and reading.isascii() and gloss.isascii(), lineno
        assert 0 < len(reading) <= 30 and 0 < len(gloss) <= 30, lineno
        seen[lang].add(word)
        sets[lang].append((word, reading, gloss))
    assert all(len(sets[x]) >= 252 for x in LOCALES)
    # Preserve the old record sequence exactly, including pronunciation.
    # The integrated game uses these 132 entries for earlier Daily dates.
    old = (
        '27704091a7f1ba7700863a3ae0563c0b1144dc093020d694da50a3cbee4ee94e',
        'c790a89d98a7587893af3396389cbdd5b48fadaebd0f17672c81be2e35ee5e4c',
        '610ba83d08503dfb3d7d0f612de041fc9c350c8f25f49986a80b298803245e1a',
    )
    for i, locale in enumerate(LOCALES):
        prefix = b''.join(struct.pack('<6HBx31s31s',
                          *([ord(c) for c in w]+[0]*(6-len(w))),
                          len(w), r.encode('ascii'), g.encode('ascii'))
                          for w,r,g in sets[locale][:132])
        assert hashlib.sha256(prefix).hexdigest()==old[i], locale
    return sets

def q(s):
    return json.dumps(s, ensure_ascii=True)

def words_header(sets):
    out = ['#ifndef CJK_WORDS_GENERATED_H', '#define CJK_WORDS_GENERATED_H', '#include "cjk_core.h"']
    for i, lang in enumerate(LOCALES):
        out.append(f'static const CjWord words{i}[] = {{')
        for word, reading, gloss in sets[lang]:
            ids = ','.join(hex(ord(c)) for c in word)
            out.append(f'    {{{{{ids}}},{len(word)},{q(reading)},{q(gloss)}}},')
        out.append('};')
    out.append('static const CjLexicon lexicons[3] = {')
    for i in range(3):
        out.append(f'    {{words{i},sizeof words{i}/sizeof words{i}[0],NULL,0}},')
    out.extend(('};', '#endif'))
    return '\n'.join(out) + '\n'

def bitmap(font, ch, w, h):
    from PIL import Image, ImageDraw
    im = Image.new("L", (w, h))
    box = font.getbbox(ch)
    x = (w - box[2] + box[0]) // 2 - box[0]
    y = (h - box[3] + box[1]) // 2 - box[1]
    ImageDraw.Draw(im).text((x, y), ch, fill=255, font=font)
    return [sum((1 << (w-1-x)) for x in range(w) if im.getpixel((x,y)) >= 90) for y in range(h)]

def glyph_header(sets, path):
    from PIL import ImageFont
    fonts = {}
    for idx in range(5):
        font = ImageFont.truetype(str(path), 16, index=idx)
        fonts[font.getname()[0]] = font
    out = ['#ifndef CJK_GLYPHS_GENERATED_H','#define CJK_GLYPHS_GENERATED_H',
           '#include <stdint.h>',
           'typedef struct { uint16_t code, rows[16]; } CjGlyph;']
    out.append('enum {' + ','.join('UI_' + key for key in UI) + ',UI_COUNT};')
    out.append('static const uint16_t cjk_ui[3][UI_COUNT][15] = {')
    for i in range(3):
        out.append('    {')
        for key, texts in UI.items():
            label = texts[i]
            assert 1 <= len(label) <= 14, (key, label)
            if key in ('ACCEPT','CLEAR','HINT','RECOVER','OPEN','CANCEL','NEXT','MENU','SCORE','RETRY'):
                assert len(label) <= 4, (key, label)
            out.append('        {' + ','.join(hex(ord(ch)) for ch in label) + ',0},')
        out.append('    },')
    out.append('};')
    for i, lang in enumerate(LOCALES):
        chars = sorted(set(''.join(w[0] for w in sets[lang]) + LABELS[i] +
                           ''.join(texts[i] for texts in UI.values())))
        out.append(f'static const CjGlyph glyph{i}[] = {{')
        for ch in chars:
            rows = bitmap(fonts[FACES[i]], ch, 16, 16)
            assert any(rows), (lang, ch)
            out.append('    {' + hex(ord(ch)) + ',{' + ','.join(hex(x) for x in rows) + '}},')
        out.append('};')
    ascii_font = ImageFont.load_default()
    out.append('static const uint8_t ascii8[95][10] = {')
    for cp in range(32,127):
        rows = bitmap(ascii_font, chr(cp), 8, 10)
        out.append('    {' + ','.join(hex(x) for x in rows) + '},')
    out.extend(('};','#endif'))
    return '\n'.join(out) + '\n'

def write_packs(sets, path, dest):
    from PIL import ImageFont
    fonts = {}
    for idx in range(5):
        f = ImageFont.truetype(str(path), 16, index=idx)
        fonts[f.getname()[0]] = f
    dest.mkdir(parents=True, exist_ok=True)
    ids = 'enum {' + ','.join('UI_' + k for k in UI) + ',UI_COUNT};'
    (dest/'cjk_ui_ids.h').write_text(ids+'\n', encoding='ascii')
    ascii_font = ImageFont.load_default()
    ascii_bytes = bytes(v for cp in range(32,127) for v in bitmap(ascii_font, chr(cp), 8, 10))
    for i, locale in enumerate(LOCALES):
        words = sets[locale]
        chars = sorted(set(''.join(w[0] for w in words) + LABELS[i] +
                           ''.join(t[i] for t in UI.values())))
        payload = bytearray()
        for word, reading, gloss in words:
            codes = [ord(c) for c in word]+[0]*(6-len(word))
            payload.extend(struct.pack('<6HBx31s31s', *codes, len(word),
                                       reading.encode('ascii'), gloss.encode('ascii')))
        for ch in chars:
            payload.extend(struct.pack('<17H', ord(ch), *bitmap(fonts[FACES[i]], ch,16,16)))
        for labels in UI.values():
            codes = [ord(c) for c in labels[i]]
            assert len(codes) <= 14
            payload.extend(struct.pack('<15H', *(codes+[0]*(15-len(codes)))))
        payload.extend(ascii_bytes)
        checksum = 2166136261
        for b in payload:
            checksum = ((checksum ^ b)*16777619)&0xffffffff
        data = struct.pack('<4sHHHHI', b'CJK1',len(words),len(chars),len(UI),0,checksum)+payload
        assert len(data) <= 65536 and len(words)*24+len(data) <= 131072
        (dest/f'{i}.bin').write_bytes(data)
        print(locale, 'pack', len(data), 'bytes',len(chars),'glyphs')

def main():
    p = argparse.ArgumentParser()
    p.add_argument('--words-only', action='store_true')
    p.add_argument('--font', default='/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc')
    p.add_argument('--pack-dir', type=Path)
    args=p.parse_args()
    sets=read_words()
    out=ROOT/'generated'
    out.mkdir(exist_ok=True)
    (out/'words_generated.h').write_text(words_header(sets), encoding='utf-8')
    if not args.words_only:
        (out/'glyphs_generated.h').write_text(glyph_header(sets, Path(args.font)), encoding='utf-8')
    if args.pack_dir:
        write_packs(sets, Path(args.font), args.pack_dir)
    print('CJK starter records:', {k:len(v) for k,v in sets.items()})

if __name__ == '__main__':
    main()
