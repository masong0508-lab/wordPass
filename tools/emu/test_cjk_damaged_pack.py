#!/usr/bin/env python3
"""A corrupt native payload must leave English playable and persist that choice."""
from pathlib import Path
import struct
import subprocess
import sys

from elf_abi import member_offsets
from fatrig import FatEmu, cfg_fields, make_card, patch_dldi, read_cfg, rom_file_range
from wp import language_pick_xy
from wp import ST_LANGPICK, ST_PLAY, ST_TITLE, symbol


def case(rom, elf, output, kind):
    out = Path(output)
    out.mkdir(parents=True, exist_ok=True)
    damaged = out / "damaged-greek.nds"
    data = bytearray(Path(rom).read_bytes())
    offset, size = rom_file_range(rom, "cjk/7.bin")
    assert size > 92 and data[offset:offset + 4] in (b"CJK1",b"CJK2")
    header=24 if data[offset:offset+4]==b"CJK2" else 16
    # Keep the header and magic valid: the original four-byte boot probe
    # accepts this pack, but its payload checksum correctly fails on launch.
    if kind == "payload":
        data[offset + 90] ^= 1
    else:
        # A correct checksum does not make an invalid word record safe.
        # This gets past the boot probe and exercises the launch fallback.
        data[offset + header + 12] = 0
        checksum = 2166136261
        for byte in data[offset + header:offset + size]:
            checksum = ((checksum ^ byte) * 16777619) & 0xffffffff
        struct.pack_into("<I", data, offset + 12, checksum)
    damaged.write_bytes(data)
    dldi = patch_dldi(str(damaged), str(out / "damaged-greek-dldi.nds"))
    card = str(out / "damaged-greek-card.img")
    make_card(card, [("wordPass.nds", Path(dldi).read_bytes())])
    e = FatEmu(dldi, elf, card, argv=False, dismiss=False)
    assert e.flags()["fatReady"] and e.flags()["fsReady"]
    language = symbol(elf, "S") + member_offsets(elf, "S", ("language",))["language"]

    def selected():
        return int(e.mem.unsigned[language])

    def wait(state):
        for _ in range(3000):
            if e.state()["state"] == state:
                e.run(20)
                return
            e.run(1)
        raise AssertionError((state, e.state()["state"]))

    wait(ST_LANGPICK)
    e.tap(*language_pick_xy(20), settle=20)
    if e.state()["state"] == ST_TITLE:
        assert selected() == 20
        e.tap(52, 147, settle=60)
        wait(ST_TITLE)
        assert selected() == 0, "failed native load kept the corrupt language selected"
    else:
        # A stronger startup probe may reject the pack before selection.
        assert e.state()["state"] == ST_LANGPICK and selected() == 0
        e.tap(*language_pick_xy(0), settle=20)
        wait(ST_TITLE)
    assert cfg_fields(read_cfg(card))["language"] == 0, "fallback was not saved"
    e.tap(55, 14, settle=20)
    wait(ST_LANGPICK)
    e.tap(*language_pick_xy(20), settle=20)
    assert e.state()["state"] == ST_LANGPICK and selected() == 0, "damaged pack remained selectable"
    e.press("B", settle=20)
    wait(ST_TITLE)
    e.power_cycle()
    wait(ST_TITLE)
    assert selected() == 0 and cfg_fields(read_cfg(card))["language"] == 0
    e.tap(52, 147, settle=20)
    wait(ST_PLAY)
    assert e.state()["passLen"] >= 4, "English was not playable after the corrupt native pack"
    e.shot(str(out / "english-after-damaged-native.png"))
    print(f"DAMAGED NATIVE PACK OK ({kind}): disabled choice, persistent English fallback, playable after reboot")


def main(rom, elf, output):
    # DeSmuME has process-global state; each damaged ROM gets its own process.
    for kind in ("payload", "record"):
        subprocess.run([sys.executable, __file__, "--case", rom, elf,
                        str(Path(output) / kind), kind], check=True)


if __name__ == "__main__":
    if sys.argv[1] == "--case":
        case(*sys.argv[2:])
    else:
        main(*sys.argv[1:])
