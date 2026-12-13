#!/usr/bin/env python3
"""Exercise native Word Hunt through the real integrated DS title and stylus."""
from pathlib import Path
import sys
import struct
from fatrig import FatEmu, patch_dldi, make_card
from wp import language_pick_xy
from wp import symbol
from elf_abi import member_offsets

LAYOUTS=((9,7,38,33,35,29,10),(10,9,27,22,24,19,5),(5,4,20,17,18,15,8))
ST_TITLE,ST_PICK,ST_HUNT,ST_CYR_HUNT=0,8,13,14

def main(rom,elf,output,flavor='base',order='normal'):
    packed=None
    if flavor=='growth':
        sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'check'))
        from audit_rom_languages import nitro
        packed=nitro(Path(rom).read_bytes())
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
        try:
            address=symbol(elf,'cjkLaunchStatus')
            launch=tuple(int.from_bytes(bytes(e.mem.unsigned[address+4*i:address+4*i+4]),'little') for i in range(6))
        except (KeyError,ValueError,RuntimeError,AssertionError):
            launch=None
        raise AssertionError({'expected':state,'actual':e.state()['state'],'msg':e.state()['msg'],
                              'native_launch_locale_step_error_phase_item_extra_count':launch})
    language_offset=member_offsets(elf,'S',('language',))['language']
    def selected_language():
        return int(e.mem.unsigned[symbol(elf,'S')+language_offset])
    def select(i):
        if e.state()['state']==ST_TITLE:e.tap(55,14,settle=12)
        wait(ST_PICK)
        e.tap(*language_pick_xy(i),settle=12)
        wait(ST_TITLE)
        assert selected_language()==i
    def enter(state):
        e.hold('L');e.hold('R');e.press('SELECT',settle=12)
        e.hold('R',False);e.hold('L',False);wait(state)
    native=symbol(elf,'cjkHunt')
    fields=member_offsets(elf,'cjkHunt',('grid','tiles','target','last','lastLen','lastId'))
    grid=native+fields['grid']
    gf=member_offsets(elf,'variantShelf',('size','cols','rows','cells','targetTiles','goals','len','score','solution','waiting','matched','hintUses','hintCell','hintShown'))
    def raw(addr,n):
        return bytes(e.mem.unsigned[addr:addr+n])
    def num(name,n=4):
        return int.from_bytes(raw(grid+gf[name],n),'little')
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
        assert num('hintUses',1)==1 and num('hintShown',1)==1 and num('hintCell',1)==raw(grid+gf['solution'],1)[0]
        assert num('len')==0,'hint must not add a tile'
        e.tap(229,85,settle=5);assert num('hintUses',1)==1
        e.press('X',settle=10);assert num('hintUses',1)==1 and num('hintShown',1)==0
    epoch_addr=symbol(elf,'cjkEpoch')
    def committed_epoch():
        return int.from_bytes(raw(epoch_addr,4),'little')
    def change_board(key):
        # Size is assigned early in nhBegin, before synchronous dictionary
        # I/O and route planting finish. Wait for the frontend's committed
        # epoch, not just the early size field. Keep the original tap
        # hold/release timing below; never retry a dropped gameplay tap.
        is_native=selected_language()>=13
        before=committed_epoch() if is_native else None
        e.press(key,settle=20)
        if is_native:
            for _ in range(2000):
                if committed_epoch()!=before:
                    e.run(4);break
                e.run(1)
            else:raise AssertionError(('board transition timeout',selected_language(),key))
    def solve():
        size=num('size');cols=num('cols');rows=num('rows')
        x,y,dx,dy,w,h,odd=LAYOUTS[size]
        path=raw(grid+gf['solution'],num('targetTiles'))
        assert 2<=len(path)<=20 and len(path)==len(set(path))
        for index,cell in enumerate(path):
            c,r=divmod(cell,rows);assert c<cols
            if index:
                pc,pr=divmod(path[index-1],rows)
                dc,dr=c-pc,r-pr
                assert (dc==0 and abs(dr)==1) or (abs(dc)==1 and dr in (0,1 if pc&1 else -1)),(selected_language(),size,list(path))
            e.tap(x+c*dx+w//2,y+r*dy+(c&1)*odd+h//2,hold=4,settle=2)
            assert num('len')==index+1,('lost tile',selected_language(),size,index,cell,num('len'),list(path))
        assert num('len')==len(path)
        target=raw(native+fields['target'],2*len(path))
        expected_mask=raw(cyr_addr+cyr_offsets['targetMask'],4) if selected_language()<13 else None
        before=num('score')
        e.press('A',settle=20)
        assert num('matched',1)==1 and num('waiting',1)==1
        assert num('score')>before and num('len')==0
        assert raw(native+fields['last'],len(target))==target
        if expected_mask is not None:assert raw(cyr_addr+cyr_offsets['lastMask'],4)==expected_mask
        before=(num('score'),num('goals'))
        e.press('X',settle=10)
        assert num('waiting',1)==1 and before==(num('score'),num('goals'))
    def solve_supplement(locale):
        assert packed is not None and num('cells')==100
        change_board('A');assert not num('waiting',1)
        data=packed[f'cjk/{locale}.cjx']
        magic,count,stamp,textsize,checksum=struct.unpack_from('<4sIIII',data)
        assert magic==b'CJX2' and count>0
        base_count=struct.unpack_from('<H',packed[f'cjk/{locale}.bin'],4)[0]
        active_target=raw(native+fields['target'],2*num('targetTiles'))
        # Fixture uses a genuine embedded long key, not generated text.
        for ordinal in range(count):
            keys=tuple(cp for cp in struct.unpack_from('<20H',data,20+ordinal*48) if cp)
            if len(keys)>6 and struct.pack('<'+'H'*len(keys),*keys)!=active_target:
                break
        else:raise AssertionError((locale,'no distinct expanded long key'))
        rows=num('rows');x,y,dx,dy,w,h,odd=LAYOUTS[2]
        path=[c*rows+r for c in range(num('cols')) for r in (range(rows) if c%2==0 else range(rows-1,-1,-1))][:len(keys)]
        for cell,cp in zip(path,keys):
            addr=native+fields['tiles']+2*cell
            e.mem.unsigned[addr]=cp&255;e.mem.unsigned[addr+1]=cp>>8
        e.run(10)
        for cell in path:
            c,r=divmod(cell,rows);e.tap(x+c*dx+w//2,y+r*dy+(c&1)*odd+h//2,hold=4,settle=2)
        assert num('len')==len(keys)
        before=num('score')
        e.press('A',settle=20)
        assert num('waiting',1)==1 and num('score')>before
        assert int.from_bytes(raw(native+fields['lastId'],4),'little',signed=True)==base_count+ordinal
        assert int.from_bytes(raw(native+fields['lastLen'],4),'little')==len(keys)
        assert raw(native+fields['last'],2*len(keys))==struct.pack('<'+'H'*len(keys),*keys)
        e.shot(str(out/f'growth-{locale}-accepted.png'))
        print('Native supplement accepted',locale,ordinal,len(keys),flush=True)
    cyr_addr=symbol(elf,'cyrHunt')
    cyr_offsets=member_offsets(elf,'cyrHunt',('game','targetMask','lastMask'))
    wait(ST_PICK)
    locales=([20]+list(range(11,20))+[20]) if order=='greek-first' else list(range(11,21))
    for round_index,i in enumerate(locales):
        native=(cyr_addr+cyr_offsets['game']) if i<13 else symbol(elf,'cjkHunt')
        grid=native+fields['grid']
        select(i);e.set_tutor(1);enter(ST_CYR_HUNT if i<13 else ST_HUNT)
        assert num('cells')==25;probe_input();solve()
        change_board('R');assert num('cells')==56;solve()
        if round_index>=2:
            change_board('R');assert num('cells')==100;solve()
            if packed is not None and i>=13:solve_supplement(i-13)
        e.shot(str(out/f'native-hunt-{i}.png'))
        e.press('START',settle=20);wait(ST_TITLE)
        # Native Word Hunt never changes the active language.
        assert selected_language()==i
    print('NATIVE HUNT DS QA: ten script locales, real targets, three sizes, cumulative Compact unlock')

if __name__=='__main__':
    main(*sys.argv[1:])
