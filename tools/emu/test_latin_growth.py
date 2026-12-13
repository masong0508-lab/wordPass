#!/usr/bin/env python3
"""Touch-submit a genuine appended word in every expanded Latin language."""
from pathlib import Path
import sys
from fatrig import FatEmu, patch_dldi, make_card
from wp import language_pick_xy
from wp import TILE, ST_TITLE, ST_LANGPICK, ST_PLAY, COLS, ROWS
from elf_abi import member_offsets
from wp import symbol
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'check'))
from audit_rom_languages import nitro


def main(rom,elf,output,flavor='nine',long_inventory=None):
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'lang'))
    from expand_latin_candidates import decode, CODES
    from compact_latin import expand
    packed=nitro(Path(rom).read_bytes())
    out=Path(output);out.mkdir(parents=True,exist_ok=True)
    dldi=patch_dldi(rom,str(out/'growth.nds'));card=str(out/'growth.img')
    make_card(card,[('wordPass.nds',Path(dldi).read_bytes())])
    e=FatEmu(dldi,elf,card,argv=False,dismiss=False)
    assert e.flags()['fatReady'] and e.flags()['fsReady']
    addr=symbol(elf,'S');so=member_offsets(elf,'S',('library',))
    def library(value):
        e.mem.unsigned[addr+so['library']]=value
        e.run(2)
    def wait(state):
        for _ in range(4000):
            if e.state()['state']==state:
                e.run(16)
                if e.state()['state']==state:return
            e.run(1)
        raise AssertionError((state,e.state()['state']))
    languages=tuple(CODES)+('fi','en') if flavor=='all11' else tuple(CODES)
    long_rows={code:[] for code in languages}
    if long_inventory:
        for line in Path(long_inventory).read_text(encoding='utf-8').splitlines():
            code,word,tiles,raw=line.split('\t')
            assert code in long_rows and 21<=len(word)<=64
            long_rows[code].append((word,int(tiles)))
        assert any(long_rows.values()),"no staged long words"
    tested_long=0
    for code in languages:
        idx=0 if code=='en' else 10 if code=='fi' else CODES.index(code)+1
        if e.state()['state']==ST_TITLE:e.tap(55,14,settle=12)
        wait(ST_LANGPICK)
        e.tap(*language_pick_xy(idx),settle=16);wait(ST_TITLE)
        assert e.state()['language']==idx
        library(0);e.set_tutor(1)
        e.tap(52,147,settle=18);wait(ST_PLAY);e.set_tutor(1)
        if code=='en':
            # Packed-byte audit separately proves disjoint English keys.
            base={};extra=decode(packed['lang/en-extra.bin'])
            assert len(extra)==638 and e.state()['spelling']==0
        else:
            raw_base=packed[f'lang/{code}/dict.bin']
            base=decode(expand(raw_base) if raw_base[:4]==b'WPC3' else raw_base)
            extra=decode(packed[f'lang/{code}/supplement.bin'])
            assert len(extra)==100000
        word=next(w for w in extra if 5<=len(w)<=8 and 'q' not in w and w not in base)
        path=[(0,r) for r in range(len(word))]
        for (c,r),letter in zip(path,word):e.set_cell(c,r,TILE,letter)
        library(1);e.chain(path)
        assert e.state()['chainLen']==len(word) and e.state()['chainScore']==0,(code,word,e.state())
        before=e.state()['turn'];e.press('A',settle=12)
        assert e.state()['turn']==before
        library(0)
        # A rejected chain stays selected; if a frontend clears it, re-chain.
        if e.state()['chainLen']!=len(word):
            e.press('B',settle=12);e.chain(path)
        for _ in range(4000):
            if e.state()['chainScore']>0:break
            e.run(1)
        else:raise AssertionError((code,word,'no score preview'))
        e.shot(str(out/f'{code}-new-selected.png'))
        e.press('A',settle=30)
        for _ in range(4000):
            if e.state()['turn']==before+1:break
            e.run(1)
        else:raise AssertionError((code,word,'submit did not advance'))
        assert e.state()['lastWord'].lower()==word and e.state()['lastWordTier']==2,(code,word,e.state())
        e.shot(str(out/f'{code}-new-accepted.png'))
        # Reset the DS, preserving the saved language selection on the card.
        e.power_cycle(dismiss=False);wait(ST_TITLE)
        if long_rows[code]:
            # Submit an exact newly staged long word, not an old curated
            # word or a synthetic string. Use a fresh shelf for each locale.
            library(0);e.set_tutor(1)
            e.tap(52,147,settle=18);wait(ST_PLAY)
            e.set_heat(0);e.set_burn(0,99)
            qu=code=='en' or bool(packed[f'lang/{code}/letters.bin'][4])
            word,expected=max(long_rows[code],key=lambda row:(row[1],len(row[0]),row[0]))
            spelling=word.replace('qu','q') if qu else word
            assert len(spelling)==expected and expected<=COLS*ROWS,(code,word,expected)
            path=[(c,r) for c in range(COLS) for r in (range(ROWS) if c%2==0 else range(ROWS-1,-1,-1))]
            for (c,r),letter in zip(path,spelling):e.set_cell(c,r,TILE,letter)
            e.run(30);e.chain(path[:expected])
            before=e.state()
            assert before['chainLen']==expected and before['chainScore']>0,(code,word,before)
            e.shot(str(out/f'{code}-long-new-selected.png'))
            e.press('A',settle=30)
            for _ in range(4000):
                if e.state()['turn']==before['turn']+1:break
                e.run(1)
            else:raise AssertionError((code,word,'long word did not score'))
            after=e.state()
            assert after['lastWordTier']==2 and after['score']==before['score']+before['chainScore']
            go=member_offsets(elf,'G',('lastWord',))
            base_addr=symbol(elf,'G')+go['lastWord']
            stored=bytes(e.mem.unsigned[base_addr:base_addr+65]).split(b'\0',1)[0].decode('ascii')
            assert stored==word,(code,stored,word)
            tested_long+=1
            e.power_cycle(dismiss=False);wait(ST_TITLE)
    if long_inventory:
        assert tested_long==sum(bool(rows) for rows in long_rows.values())
        print(f'LONG INVENTORY EMULATOR OK: {tested_long} source-checked extended-word submissions')
    print(f'LATIN GROWTH EMULATOR OK: {len(languages)} appended-word submissions')


if __name__=='__main__':main(*sys.argv[1:])
