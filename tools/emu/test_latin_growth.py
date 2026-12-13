#!/usr/bin/env python3
"""Touch-submit a genuine appended word in every expanded Latin language."""
from pathlib import Path
import sys
from fatrig import FatEmu, patch_dldi, make_card
from wp import language_pick_xy
from wp import TILE, ST_TITLE, ST_LANGPICK, ST_PLAY
from elf_abi import member_offsets
from wp import symbol
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'check'))
from audit_rom_languages import nitro


def main(rom,elf,output,flavor='nine'):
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
    print(f'LATIN GROWTH EMULATOR OK: {len(languages)} appended-word submissions')


if __name__=='__main__':main(*sys.argv[1:])
