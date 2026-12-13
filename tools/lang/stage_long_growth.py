#!/usr/bin/env python3
"""Promote a bounded, source-checked long inventory into the combined edition."""
import argparse
from collections import Counter, defaultdict
import gzip
import hashlib
import json
from pathlib import Path
import re
import struct

from long_inventory import eligible_long
from expand_en_fi_candidates import english_letters
from index_long_words import LANGS

# Immutable inventory digests printed by the successful candidate jobs.
# Latin run 49066617387; English/Finnish run 46983110799.
PINNED = {
    "en": (6, "56ebebc877b10c5bee6b66dee2dc7ab656c68c6f07542b6ef6f33557a984429a"),
    "es": (80, "4e6d35133b838a0ec362465a1e9ea5a049380f92efc14cc037e12a204a145e7f"),
    "fr": (302, "257ee9b078ee0491587e739ae55a3a1e00618b9660de05f196043e103f29a966"),
    "de": (1948, "e078586efde9c8a8b6dfa2e9dd0d226fc01448fea118804aa1a8c0d8fa0c1dfe"),
    "it": (132626, "32547105c5d9237ed07c471090d63b076f663435e5f653e0491a3f140487f98d"),
    "pt": (42212, "ba197abdfe70f67ecdc3a002ff295828165f5edcd459d8a4cd2d6e04cd3457e6"),
    "nl": (4030, "7548cc6f2129cacf974179bdbf631d1461bbe112f8f310e897d19d672a3eb267"),
    "sv": (14288, "6fcf1b48f3d8e8c8c9cab2bf7a3c461232231215a97769ab25b9e95c2a1e225b"),
    "pl": (39057, "a0312d95ad57d6f4e5062d2c77807b9f5ed4f114cefe221e0c9367ed2b916f0e"),
    "da": (21589, "31c0e2f18c098a3a020bd0e35a5a63ad84ef0d12a8b86499b89195281c6432f7"),
    "fi": (8447, "72f9ec5442ef08c1fe7db2eca2b209140bd13ee9fac0b6f1acef6334e80be4dd"),
}
CAP = 64
CODES = tuple(x.lower() for x in LANGS)
def sha(data):
    return hashlib.sha256(data).hexdigest()

def read_inventory(folder, code, letters, excluded):
    count, digest = PINNED[code]
    report = json.loads((folder / "REPORT.json").read_text())
    path = folder / "long-word-inventory.tsv.gz"
    if (report["language"] != code or report["long_word_inventory_count"] != count or
        report["long_word_inventory_sha256"] != digest or path.stat().st_size > 16*1024*1024 or
        sha(path.read_bytes()) != digest):
        raise ValueError(code + ": long inventory identity changed")
    groups = defaultdict(list)
    counts = Counter()
    previous = ""
    with gzip.open(path, "rt", encoding="utf-8") as source:
        for line in source:
            word, tiles, raw = line.rstrip("\n").split("\t")
            tiles = int(tiles)
            if word <= previous or eligible_long(raw, letters) != (word, tiles):
                raise ValueError(code + ": invalid long inventory mapping")
            previous = word
            counts[tiles] += 1
            if word not in excluded:
                groups[tiles].append((word, tiles, raw))
    if sum(counts.values()) != count or dict(counts) != {
            int(k): v for k, v in report["long_word_inventory_by_tiles"].items()}:
        raise ValueError(code + ": inventory count mismatch")
    return choose(code, groups)

def choose(code, groups):
    # Stable hash ordering avoids selecting one alphabetical family, and
    # round-robin tile lengths retain rare maximum-length challenges.
    queues = []
    for tiles in sorted(groups, reverse=True):
        rows = sorted(groups[tiles], key=lambda r: (sha((code+"\0"+r[0]).encode()),r[0]))
        if rows:
            queues.append(iter(rows))
    selected = []
    while queues and len(selected) < CAP:
        active = []
        for q in queues:
            row = next(q, None)
            if row is not None:
                selected.append(row)
                active.append(q)
                if len(selected) == CAP:
                    break
        queues = active
    return sorted(selected)

def pack(groups):
    offsets, positions, strings = [0], [], bytearray()
    count = sum(len(groups[code]) for code in CODES)
    start = 4+2*(len(CODES)+1)+2*count
    for code in CODES:
        words = [row[0] for row in groups[code]]
        if words != sorted(set(words)) or len(words)>CAP:
            raise ValueError("bad selected long inventory")
        for word in words:
            if not re.fullmatch("[a-z]{21,64}",word):
                raise ValueError("bad extended spelling")
            positions.append(start+len(strings))
            strings.extend(word.encode("ascii")+b"\0")
        offsets.append(len(positions))
    if start+len(strings)>65535:
        raise ValueError("long inventory exceeds 16-bit storage")
    return b"WLG1"+struct.pack("<"+"H"*(len(offsets)+len(positions)),*(offsets+positions))+strings

def stage(latin, remaining, root, out, curated):
    raw = curated.read_text(encoding="utf-8")
    existing = defaultdict(set)
    for code, word in re.findall(r'\{\s*LANG_(\w+),\s*"([a-z]+)"', raw):
        existing[code.lower()].add(word)
    groups = {}
    for code in CODES:
        if code in ("en","fi"):
            folder=remaining/code
            if not folder.is_dir():
                folder=remaining/f"wordPass-{code}-remaining-growth-candidate"
        else:
            folder=latin/code
            if not folder.is_dir():
                folder=latin/f"wordPass-{code}-growth-candidate"
        letters=english_letters() if code=="en" else (root/code/"letters.bin").read_bytes()
        groups[code]=read_inventory(folder,code,letters,existing[code])
    payload=pack(groups)
    out.mkdir(parents=True,exist_ok=True)
    (out/"long-growth.bin").write_bytes(payload)
    # Keep the complete inventory as a build/audit artifact, not linked
    # ARM9 data. Each locale gets its own compact WLG1 image in NitroFS.
    # Only the small expected-size/checksum table is linked into RAM.
    files = {}
    meta = []
    for code in CODES:
        if not groups[code]:
            meta.append((0,0))
            continue
        subset = {c:groups[c] if c==code else [] for c in CODES}
        image = pack(subset)
        rel = "en-long-growth.bin" if code=="en" else f"{code}/long-growth.bin"
        (root/rel).write_bytes(image)
        checksum = 2166136261
        for byte in image:
            checksum = ((checksum ^ byte)*16777619)&0xffffffff
        meta.append((len(image),checksum))
        files["lang/"+rel]={"bytes":len(image),"sha256":sha(image)}
    with (out/"long_growth.h").open("w",encoding="ascii") as f:
        f.write("/* Generated NitroFS long vocabulary identity table. */\n")
        f.write("static const unsigned wpLongGrowthMeta[11][2] = {\n")
        for size,checksum in meta:
            f.write(f"    {{ {size}u, 0x{checksum:08x}u }},\n")
        f.write("};\n")
    with (out/"long-growth-selected.tsv").open("w",encoding="utf-8") as f:
        for code in CODES:
            for word,tiles,raw in groups[code]:
                f.write(f"{code}\t{word}\t{tiles}\t{raw}\n")
    report={"counts":{c:len(groups[c]) for c in CODES},
            "new_words":sum(map(len,groups.values())),
            "curated_words":sum(map(len,existing.values())),
            "inventory_sources":{c:{"count":PINNED[c][0],"sha256":PINNED[c][1]} for c in CODES},
            "bytes":len(payload),"sha256":sha(payload),"files":files,
            "status":"selected source-checked long forms; not additional WPD3 packed records"}
    (out/"long-growth-report.json").write_text(json.dumps(report,indent=2)+"\n")
    print("LONG GROWTH:",json.dumps(report["counts"]),report["new_words"],"new paths;",len(payload),"bytes")

def selftest():
    a="antidisestablishmentarianism"
    b="pneumonoultramicroscopicsilicovolcanoconiosis"
    groups={c:[] for c in CODES}
    groups["en"]=choose("en",{len(a):[(a,len(a),a)],len(b):[(b,len(b),b)]})
    data=pack(groups)
    assert data[:4]==b"WLG1" and struct.unpack_from("<H",data,6)[0]==2
    for i,w in enumerate(sorted((a,b))):
        pos=struct.unpack_from("<H",data,28+2*i)[0]
        assert data[pos:].split(b"\0",1)[0]==w.encode()
    assert data==pack(groups)
    print("LONG GROWTH QA: source order, locale ranges and packed offsets")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--selftest",action="store_true")
    p.add_argument("--latin",type=Path);p.add_argument("--remaining",type=Path)
    p.add_argument("--root",type=Path);p.add_argument("--out",type=Path)
    p.add_argument("--curated",type=Path,default=Path("source/long_words.h"))
    a=p.parse_args()
    if a.selftest:
        selftest()
    elif all((a.latin,a.remaining,a.root,a.out)):
        stage(a.latin,a.remaining,a.root,a.out,a.curated)
    else:
        p.error("provide both candidate roots, language root and output")
