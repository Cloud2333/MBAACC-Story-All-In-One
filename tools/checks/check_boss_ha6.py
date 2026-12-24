"""Strict structural validation for the emitted Hantei6 subset; no game launches."""
import struct
from collections import Counter
from pathlib import Path
import sys

ARITY = {}
for n, tags in [
    (0,'AFF1 AFF2 ASS1 ASS2 ASVX AFD1 AFD2 AFD3 AFD4 AFD5 AFD6 AFD7 AFD8 AFD9'),
    (1,'AFDL AFAY AFFE AFJP AFJC AFPR AFHK AFLP AFCT ASCN ASCS ASAA ASMV ASF0 ASF1 ASCT ASMX ATGD ATSU ATKK ATSP ATHS ATHT ATF1 ATBT IFTP EFTP EFNO'),
    (2,'AFGP AFOF AFAL AFZM ATHE ATVV'), (5,'ASV0'),
]:
    for tag in tags.split(): ARITY[tag.encode()] = n
CAPS = {b'FSNI':b'IF',b'FSNE':b'EF',b'FSNH':b'HR',b'FSNA':b'HA'}
STREAMS = {b'AFST':(b'AF',b'AFED'),b'ASST':(b'AS',b'ASED'),b'ATST':(b'AT',b'ATED'),
           b'IFST':(b'IF',b'IFED'),b'EFST':(b'EF',b'EFED')}
VAR = {b'IFPR':10,b'EFPR':12,b'ATHV':3,b'ATGV':3}

def validate(b):
    p=0
    def take(n):
        nonlocal p
        if p+n>len(b): raise ValueError(f'truncated at {p:#x}')
        value=b[p:p+n]; p+=n; return value
    def u(): return int.from_bytes(take(4),'little')
    def expect(condition, label):
        if not condition: raise ValueError(f'{label} at {p:#x}')
    expect(take(32)==b'Hantei6DataFile'.ljust(32,b'\0'),'header')
    expect(take(4)==b'_STR','start')
    size=u(); prior=-1; totals=Counter()
    while (tag:=take(4))!=b'_END':
        expect(tag==b'PSTR','pattern start')
        pid=u(); expect(prior<pid<size,f'pattern {pid}')
        prior=pid; totals['patterns']+=1
        declared=None; seen_patterns=Counter()
        while (tag:=take(4))!=b'PEND':
            if tag in (b'PLVL',b'PSTS',b'PFLG'): u(); continue
            if tag==b'PTCN':
                value=take(u()); expect(value.endswith(b'\0'),f'pattern {pid}: PTCN lacks NUL'); continue
            if tag==b'PTT2': take(u()); continue
            if tag==b'PDS2':
                expect(declared is None and u()==32,'PDS2 size')
                declared=tuple(u() for _ in range(8)); continue
            expect(tag==b'FSTR' and declared is not None,'frame start')
            seen_patterns[b'F']+=1
            slots={}; used={}; frame_as=0
            def slot(key):
                i=u()
                expect(i<slots.get(key,0),f'pattern {pid} frame {seen_patterns[b"F"]-1}: {key.decode()} slot {i} has capacity {slots.get(key,0)}')
                indices = used.setdefault(key, set())
                expect(i not in indices, 'duplicate slot')
                indices.add(i)
            while (tag:=take(4))!=b'FEND':
                if tag in CAPS:
                    k=CAPS[tag]; limit=u(); expect(k not in slots and 0<limit<=255,'capacity')
                    slots[k]=limit; continue
                if tag in (b'HRNM', b'HRAT'):
                    slot(b'HR' if tag==b'HRNM' else b'HA')
                    for _ in range(4):
                        v=struct.unpack('<i',take(4))[0]; expect(-32768<=v<=32767,'box coordinate')
                    seen_patterns[b'HR']+=1; continue
                expect(tag in STREAMS,f'unknown frame tag {tag!r}')
                key,end=STREAMS[tag]; seen_patterns[key]+=1
                frame_as += key==b"AS"
                if key in (b'IF',b'EF'): slot(key)
                while (tag:=take(4))!=end:
                    expect(tag.startswith(key),f'expected {key!r}, got {tag!r}')
                    if tag in VAR:
                        n=u(); expect(n<=VAR[tag],f'{tag!r} arity'); take(n*4)
                    else:
                        expect(tag in ARITY,f'unknown tag {tag!r}'); take(4*ARITY[tag])
            expect(frame_as==1,f"pattern {pid} frame {seen_patterns[b'F']-1}: expected one movement record, got {frame_as}")
            for key,span in slots.items():
                expect(max(used.get(key, ()), default=-1) + 1 == span,'unmatched frame capacity')
        if declared is not None:
            actual=tuple(seen_patterns[k] for k in (b'AF',b'HR',b'EF',b'IF',b'AT',b'AFRT',b'AS',b'F'))
            expect(actual==declared,f'pattern {pid} PDS2 totals {actual} != {declared}')
        totals.update({k.decode():v for k,v in seen_patterns.items()})
    expect(p==len(b),'trailing bytes')
    return dict(totals)

if __name__=='__main__':
    for f in map(Path,sys.argv[1:]):
        try: print(f.name,validate(f.read_bytes()))
        except ValueError as err:
            print(f.name,err)
            if not f.name.endswith('.pre_structural_fix.ha6'): raise

