#!/usr/bin/env python3
"""Losslessly repack WPD3 for DS RAM, keeping canonical source images unchanged.

WPC3 uses the same header counts, letter bits, alphabetical order and tier
bit, but only ceil((5*length+1)/8) bytes per record. The transform and its
inverse validate every key and padding bit; no dictionary word is removed.
"""
import argparse
from pathlib import Path
import struct

OLD=(4,4,4,4,5,6,7,7,8,8,9,9,10,11,11,12,13,13)
TIGHT=tuple((5*n+8)//8 for n in range(3,21))

def convert(data, compact):
    source=data[:4]
    if source not in (b'WPD3',b'WPC3') or len(data)<76:
        raise ValueError('invalid Latin dictionary header')
    widths=TIGHT if source==b'WPC3' else OLD
    output=TIGHT if compact else OLD
    counts=struct.unpack_from('<18I',data,4)
    if not sum(counts) or len(data)!=76+sum(n*w for n,w in zip(counts,widths)):
        raise ValueError('invalid dictionary size/counts')
    result=bytearray((b'WPC3' if compact else b'WPD3')+data[4:76])
    at=76
    for n,count,w,dst in zip(range(3,21),counts,widths,output):
        shift=8*w-5*n;dstshift=8*dst-5*n
        last=-1
        for _ in range(count):
            raw=int.from_bytes(data[at:at+w],'big');at+=w
            key=raw>>shift
            if key<=last or raw&((1<<shift)-2):
                raise ValueError('invalid dictionary sort order/padding')
            if any((key>>(5*j))&31>=26 for j in range(n)):
                raise ValueError('invalid letter code')
            last=key
            result.extend(((key<<dstshift)|(raw&1)).to_bytes(dst,'big'))
    return bytes(result)

def expand(data):
    return convert(data,False)

def compact(data):
    return convert(data,True)

def write(path,data):
    if not path.exists() or path.read_bytes()!=data:
        path.write_bytes(data)

def repack(path,destination):
    raw=path.read_bytes()
    packed=compact(raw)
    if expand(packed)!=expand(raw):
        raise ValueError('dictionary roundtrip mismatch')
    write(destination,packed)
    print(f'{path}: {len(raw):,} -> {len(packed):,} bytes (all records preserved)')

def selftest():
    counts=[2]*18
    data=bytearray(b'WPD3'+struct.pack('<18I',*counts))
    for n,w in zip(range(3,21),OLD):
        data.extend((1).to_bytes(w,'big'))
        data.extend((25<<(8*w-5*n)).to_bytes(w,'big'))
    raw=bytes(data);packed=compact(raw)
    assert packed[:4]==b'WPC3' and len(packed)<len(raw)
    assert expand(packed)==raw and compact(packed)==packed
    for bad in (raw[:-1],b'BAD!'+raw[4:],raw[:77]+bytes([255])+raw[78:]):
        try:compact(bad)
        except ValueError:pass
        else:raise AssertionError('damaged dictionary accepted')
    print('WPC3 QA: all 18 lengths, tier bits, exact roundtrip and corruption checks')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--builtin',type=Path)
    p.add_argument('--output',type=Path)
    p.add_argument('--lang-root',type=Path)
    p.add_argument('--selftest',action='store_true')
    a=p.parse_args()
    if a.selftest:selftest()
    if a.builtin:
        if not a.output:p.error('--output required with --builtin')
        repack(a.builtin,a.output)
    if a.lang_root:
        for path in sorted(a.lang_root.glob('*/dict.bin')):
            repack(path,path)
