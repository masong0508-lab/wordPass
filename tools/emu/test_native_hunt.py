#!/usr/bin/env python3
"""Exercise native Word Hunt through the real integrated DS title and stylus."""
from pathlib import Path
import sys
from fatrig import FatEmu, patch_dldi, make_card
from wp import symbol
from elf_abi import member_offsets

LAYOUTS=((9,7,38,33,35,29,10),(10,9,27,22,24,19,5),(5,4,20,17,18,15,8))
ST_TITLE,ST_PICK,ST_HUNT,ST_CYR_HUNT=0,8,13,14

def main(rom,elf,output):
    out=Path(output);out.mkdir(parents=True,exist_ok=True)
    dldi=patch_dldi(rom,str(out/'hunt.nds'))
    card=str(out/'hunt-card.img')
    make_card(card,[('wordPass.nds',Path(dldi).read_bytes())])
    e=FatEmu(dldi,elf,card,argv=False,dismiss=False)
    assert e.flags()['fatReady'] and e.flags()['fsReady']
    def wait(state):
        for _ in range(5000):
            if e.state()['state']==state:
                e.run(20);return
            e.run(1)
        raise AssertionError((state,e.state()['state']))
    language_offset=member_offsets(elf,'S',('language',))['language']
    def selected_language():
        return int(e.mem.unsigned[symbol(elf,'S')+language_offset])
    def select(i):
        if e.state()['state']==ST_TITLE:e.tap(55,14,settle=12)
        wait(ST_PICK)
        if i<13:e.tap(80,23+i*12+5,settle=12)
        else:e.tap(213,23+21*(i-13)+9,settle=12)
        wait(ST_TITLE)
        assert selected_language()==i
    def enter(state):
        e.hold('L');e.hold('R');e.press('SELECT',settle=12)
        e.hold('R',False);e.hold('L',False);wait(state)
    native=symbol(elf,'cjkHunt')
    fields=member_offsets(elf,'cjkHunt',('grid','target','last','lastLen','lastId'))
    grid=native+fields['grid']
    gf=member_offsets(elf,'variantShelf',('size','cols','rows','cells','targetTiles','goals','len','score','solution','waiting','matched'))
    def raw(addr,n):
        return bytes(e.mem.unsigned[addr:addr+n])
    def num(name,n=4):
        return int.from_bytes(raw(grid+gf[name],n),'little')
    def solve():
        size=num('size');cols=num('cols');rows=num('rows')
        x,y,dx,dy,w,h,odd=LAYOUTS[size]
        path=raw(grid+gf['solution'],num('targetTiles'))
        assert 2<=len(path)<=20 and len(path)==len(set(path))
        for cell in path:
            c,r=divmod(cell,rows);assert c<cols
            e.tap(x+c*dx+w//2,y+r*dy+(c&1)*odd+h//2,hold=4,settle=2)
        assert num('len')==len(path)
        target=raw(native+fields['target'],2*len(path))
        expected_mask=raw(cyr_addr+cyr_offsets['targetMask'],4) if selected_language()<13 else None
        before=num('score')
        e.press('A',settle=20)
        assert num('matched',1)==1 and num('waiting',1)==1
        assert num('score')>before and num('len')==0
        assert raw(native+fields['last'],len(target))==target
        if expected_mask is not None:assert raw(cyr_addr+cyr_offsets['lastMask'],4)==expected_mask
    cyr_addr=symbol(elf,'cyrHunt')
    cyr_offsets=member_offsets(elf,'cyrHunt',('game','targetMask','lastMask'))
    wait(ST_PICK)
    for i in range(11,21):
        native=(cyr_addr+cyr_offsets['game']) if i<13 else symbol(elf,'cjkHunt')
        grid=native+fields['grid']
        select(i);e.set_tutor(1);enter(ST_CYR_HUNT if i<13 else ST_HUNT)
        assert num('cells')==25;solve()
        e.press('R',settle=20);assert num('cells')==56;solve()
        if i>=13:
            e.press('R',settle=20);assert num('cells')==100;solve()
        e.shot(str(out/f'native-hunt-{i}.png'))
        e.press('START',settle=20);wait(ST_TITLE)
        # Native Word Hunt never changes the active language.
        assert selected_language()==i
    print('NATIVE HUNT DS QA: ten script locales, real targets, three sizes, cumulative Compact unlock')

if __name__=='__main__':
    main(*sys.argv[1:])
