#!/usr/bin/env python3
"""Real emulator input test for the opt-in full-field Classic candidate."""
from pathlib import Path
import sys
from wp import Emu, COLS, ROWS, TILE, ST_PLAY, symbol
from elf_abi import member_offsets

def main(rom,elf,out):
    out=Path(out)
    out.mkdir(parents=True,exist_ok=True)
    e=Emu(rom,elf)
    e.run(120)
    e.set_tutor(1)
    e.start_classic()
    assert e.state()['state']==ST_PLAY
    assert e.state()['library']==0 and e.state()['spelling']==0
    word='osseocarnisanguineoviscericartilaginonervomedullary'
    path=[(c,r) for c in range(COLS)
          for r in (range(ROWS) if c%2==0 else range(ROWS-1,-1,-1))]
    assert len(word)==51 and len(path)==56
    for i,(c,r) in enumerate(path):
        e.set_cell(c,r,TILE,word[i] if i<len(word) else 'x')
    e.run(30)
    e.chain(path[:len(word)])
    before=e.state()
    assert before['chainLen']==len(word) and before['chainScore']>0,before
    e.shot(str(out/'long-selection.png'))
    e.press('A',settle=60)
    after=e.state()
    assert after['turn']==before['turn']+1
    assert after['score']==before['score']+before['chainScore']
    assert after['chainLen']==0 and after['lastWordTier']==2
    assert after['lastWord']==word[:15]
    offsets=member_offsets(elf,'G',('lastWord','lastWordLen'))
    addr=symbol(elf,'G')
    full=bytes(e.mem.unsigned[addr+offsets['lastWord']:addr+offsets['lastWord']+65])
    assert full.split(b'\0',1)[0].decode()==word
    e.shot(str(out/'long-submitted.png'))
    print('LONG CLASSIC DS QA: real 51-tile touch chain, preview, submission and full word buffer')

if __name__=='__main__':
    main(*sys.argv[1:])
