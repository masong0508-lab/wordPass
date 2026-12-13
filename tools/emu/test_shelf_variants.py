#!/usr/bin/env python3
"""Exercise unlockable board sizes through the real DS title and touch input."""
from pathlib import Path
import sys
from wp import Emu, symbol, ST_TITLE
from elf_abi import member_offsets

ST_VARIANT=12
LAYOUTS=((9,7,38,33,35,29,10),(10,9,27,22,24,19,5),(5,4,20,17,18,15,8))

def main(rom,elf,out):
    out=Path(out);out.mkdir(parents=True,exist_ok=True)
    e=Emu(rom,elf);e.run(120)
    assert e.state()['state']==ST_TITLE
    def enter():
        e.hold('L');e.hold('R');e.press('SELECT',settle=20)
        e.hold('R',False);e.hold('L',False)
    enter()
    assert e.state()['state']==ST_TITLE,'training gate bypassed'
    e.set_tutor(1);enter()
    assert e.state()['state']==ST_VARIANT
    members=('size','cols','rows','cells','targetTiles','goals','len','score','solution','waiting','matched','hintUses','hintCell','hintShown','target','last','logOpen')
    offsets=member_offsets(elf,'variantShelf',members)
    addr=symbol(elf,'variantShelf')
    def raw(name,n):
        a=addr+offsets[name];return bytes(e.mem.unsigned[a:a+n])
    def num(name):
        return int.from_bytes(raw(name,4),'little')
    def word(name):
        return raw(name,65).split(b'\0',1)[0].decode('ascii')
    def probe_input():
        size=num('size');rows=num('rows')
        x,y,dx,dy,w,h,odd=LAYOUTS[size]
        e.emu.input.touch_set_pos(x+w//2,y+h//2);e.run(5)
        e.emu.input.touch_set_pos(x+w//2,y+(rows-1)*dy+h//2);e.run(5)
        assert num('len')==rows,'fast stylus stroke skipped cells'
        e.emu.input.touch_set_pos(x+w//2,y+h//2);e.run(5)
        assert num('len')==1,'fast backtrack failed'
        e.emu.input.touch_release();e.run(5)
        e.press('Y',settle=5);assert num('len')==0
        e.press('UP',settle=5);e.press('SELECT',settle=5)
        assert num('len')==1,'controller selection failed'
        e.press('B',settle=5);assert num('len')==0
        e.tap(229,85,settle=5)
        assert raw('hintUses',1)[0]==1 and raw('hintShown',1)[0]==1 and raw('hintCell',1)[0]==raw('solution',1)[0]
        assert num('len')==0,'hint must not add a tile'
        e.tap(229,85,settle=5);assert raw('hintUses',1)[0]==1
        e.press('X',settle=10);assert raw('hintUses',1)[0]==1 and raw('hintShown',1)[0]==0
    def solve():
        size=num('size');cols=num('cols');rows=num('rows')
        x,y,dx,dy,w,h,odd=LAYOUTS[size]
        path=raw('solution',num('targetTiles'))
        assert len(path)==len(set(path)) and all(cell<cols*rows for cell in path)
        for cell in path:
            c,r=divmod(cell,rows)
            e.tap(x+c*dx+w//2,y+r*dy+(c&1)*odd+h//2,hold=4,settle=2)
        assert num('len')==len(path)
        target=word('target')
        e.press('A',settle=30)
        assert raw('waiting',1)==b'\x01' and raw('matched',1)==b'\x01'
        assert word('last')==target and num('score')>0
        before=(num('score'),num('goals'),word('target'))
        e.press('X',settle=10)
        assert raw('waiting',1)==b'\x01' and before==(num('score'),num('goals'),word('target'))
    assert num('cells')==25
    # Both LCDs must remain stable after the dirty slices/banks settle.
    e.run(40)
    first=e.emu.screenshot().convert('RGB').tobytes()
    e.run(1)
    assert first==e.emu.screenshot().convert('RGB').tobytes(),'idle Word Hunt redraw changed the screen'
    # Opening the history must invalidate the static top screen, and
    # closing it must restore the exact board without a redeal.
    before=(num('score'),num('goals'),word('target'),raw('solution',num('targetTiles')))
    e.tap(229,36,settle=20)
    assert raw('logOpen',1)==b'\x01'
    assert e.emu.screenshot().convert('RGB').tobytes()!=first
    e.press('B',settle=20)
    assert raw('logOpen',1)==b'\x00'
    assert before==(num('score'),num('goals'),word('target'),raw('solution',num('targetTiles')))
    assert e.emu.screenshot().convert('RGB').tobytes()==first,'closing log did not restore the HUD'
    e.press('R',settle=20);assert num('cells')==56
    e.press('R',settle=20);assert num('cells')==25,'large shelf unlocked prematurely'
    e.shot(str(out/'compact.png'))
    for i in range(3):
        solve();assert num('goals')==i+1
        if i<2:e.press('A',settle=20)
    e.shot(str(out/'grand-unlocked.png'))
    prior=word('target')
    e.press('A',settle=20)
    assert num('goals')==3 and not raw('waiting',1)[0]
    assert 3<=num('targetTiles')<=10,'fourth Compact round should be a shorter recovery goal'
    assert word('target')!=prior,'recovery round repeated the preceding word'
    solve();assert num('goals')==4
    e.shot(str(out/'recovery-round.png'))
    e.press('R',settle=20);assert num('cells')==56
    e.press('R',settle=20);assert num('cells')==100
    probe_input();e.shot(str(out/'grand.png'));solve()
    e.shot(str(out/'grand-solved.png'))
    e.press('START',settle=20);assert e.state()['state']==ST_TITLE
    enter();e.press('L',settle=20);assert num('cells')==100
    print('WORD HUNT DS QA: training gate, compact progression, 56/100-tile selection and session unlock')

if __name__=='__main__':
    main(*sys.argv[1:])
