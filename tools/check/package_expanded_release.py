#!/usr/bin/env python3
"""Verify and package the expanded 21-language WordPass release."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import tarfile
import tempfile
import time
from urllib.parse import urlsplit
import zipfile

import audit_rom_languages as audit
from install_cyr_preview import EXTRA_FILE, META_FILES, RESOURCE_MAX, _inspect

ROOT = Path(__file__).resolve().parents[2]
IMPORTED = ROOT / "experiments/cjk/imported"
PRESERVATION = ROOT / "experiments/cjk/released_native_05ac.json"
ROM_LIMIT = 32 * 1024 * 1024
MIN_RESERVE = 64 * 1024
PACK_LIMIT = 4 * 1024 * 1024
EVIDENCE_FILE_LIMIT = 8 * 1024 * 1024
EVIDENCE_TOTAL_LIMIT = 64 * 1024 * 1024
CHUNK = 1024 * 1024
CYRILLIC = ("ru", "uk")
LOCALES = (*audit.LANGS, *CYRILLIC, *audit.EXT)
ROM_MEMBER = "wordPass.nds"
REQUIRED_GATES = {
    "native", "expanded_assets", "expanded_rom", "native_emulator",
    "integrated_emulator", "damaged_emulator", "retail_rom", "retail_emulator",
}
RECORD = struct.Struct("<6HBx31s31s")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def git(*args):
    command = subprocess.run(
        ["git", *args], cwd=ROOT, capture_output=True, text=True, errors="replace"
    )
    require(command.returncode == 0, f"git {args[0]} failed: {command.stderr.strip()}")
    return command.stdout.strip()


def safe_name(name):
    path = PurePosixPath(name)
    require(
        path.parts and not path.is_absolute() and str(path) == name
        and ".." not in path.parts
        and not any(ch in "\\:" or ord(ch) < 32 or ord(ch) == 127 for ch in name),
        f"unsafe release path {name!r}",
    )
    return path


def need_file(root, name, limit=None):
    parts = safe_name(name).parts
    path = root
    require(path.is_dir() and not path.is_symlink(), f"missing or unsafe directory {path}")
    for part in parts[:-1]:
        path /= part
        require(path.is_dir() and not path.is_symlink(), f"missing or unsafe directory {path}")
    path /= parts[-1]
    require(path.is_file() and not path.is_symlink(), f"missing or unsafe file {path}")
    size = path.stat().st_size
    require(0 < size and (limit is None or size <= limit), f"invalid file size for {path}: {size}")
    return path


def tree_files(root):
    require(root.is_dir() and not root.is_symlink(), f"missing or unsafe directory {root}")
    files = {}
    for path in sorted(root.rglob("*")):
        name = path.relative_to(root).as_posix()
        safe_name(name)
        require(not path.is_symlink(), f"symlink in artifact input: {path}")
        if path.is_file():
            files[name] = path
    return files


def read_json(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    require(isinstance(data, dict), f"expected a JSON object in {path}")
    return data


def digest(data):
    return hashlib.sha256(data).hexdigest()


def stream_info(stream, destination=None):
    sha = hashlib.sha256()
    size = 0
    for block in iter(lambda: stream.read(CHUNK), b""):
        size += len(block)
        sha.update(block)
        if destination is not None:
            destination.write(block)
    return {"sha256": sha.hexdigest(), "bytes": size}


def file_info(path):
    with path.open("rb") as stream:
        return stream_info(stream)


def check_checkout(commit, run_url):
    require(
        Path.cwd().resolve() == ROOT and Path(git("rev-parse", "--show-toplevel")) == ROOT,
        "run the packager from the repository root",
    )
    require(bool(re.fullmatch(r"[0-9a-f]{40}", commit)), "--commit must be a full Git SHA")
    require(git("rev-parse", "HEAD") == commit, "checked-out Git HEAD differs from --commit")
    require(not git("status", "--porcelain=v1", "--untracked-files=all"), "Git worktree is dirty")
    require(git("rev-parse", "--is-shallow-repository") == "false", "Git history is shallow")
    url = urlsplit(run_url)
    require(
        url.scheme == "https" and url.hostname and not url.username and not url.password
        and not any(ch.isspace() for ch in run_url)
        and re.search(r"/actions/runs/[0-9]+/?$", url.path),
        "--run-url must be an HTTPS GitHub Actions run URL",
    )


def check_preservation(locale, pack, pin):
    count = pin["count"]
    require(len(pack["records"]) > count, f"{locale}: missing expanded records")
    prefix = bytearray()
    for tiles, reading, meaning in pack["records"][:count]:
        reading = reading.encode("ascii")
        meaning = meaning.encode("ascii")
        require(len(reading) <= 30 and len(meaning) <= 30, f"{locale}: legacy prefix text changed")
        prefix.extend(
            RECORD.pack(*tiles, *([0] * (6 - len(tiles))), len(tiles), reading, meaning)
        )
    require(digest(prefix) == pin["records_sha256"], f"{locale}: published record prefix changed")
    glyphs = b"".join(
        struct.pack("<17H", cp, *pack["glyphs"][cp]) for cp in pin["glyph_codes"]
    )
    require(digest(glyphs) == pin["glyphs_sha256"], f"{locale}: published glyph bits changed")
    labels = pack["labels"]
    require(len(labels) == pin["ui_count"], f"{locale}: published UI count changed")
    label_bits = b"".join(
        struct.pack("<15H", *label, *([0] * (15 - len(label)))) for label in labels
    )
    require(
        digest(label_bits + pack["ascii_font"]) == pin["ui_ascii_sha256"],
        f"{locale}: published UI labels or ASCII font changed",
    )


def check_notices(assets, manifest):
    originals = {name: need_file(IMPORTED, name) for name in ("NOTICES.md", "SOURCES.json")}
    originals.update({
        f"licenses/{name}": path for name, path in tree_files(IMPORTED / "licenses").items()
    })
    notices = tree_files(assets / "source-notices")
    require(notices.keys() == originals.keys(), "bundled native source notice files differ from imported files")
    for name, original in originals.items():
        require(file_info(notices[name]) == file_info(original), f"source notice bytes differ: {name}")
    require(
        file_info(notices["SOURCES.json"])["sha256"] == manifest["source_manifest_sha256"],
        "bundled SOURCES.json digest differs from expanded manifest",
    )
    return notices


def check_native(assets, embedded, language_report, budget):
    manifest_path = need_file(assets, "EXPANDED-MANIFEST.json", EVIDENCE_FILE_LIMIT)
    manifest = read_json(manifest_path)
    entries = audit.expanded_locale_entries(manifest_path)
    pins = read_json(PRESERVATION)["locales"]
    require(
        set(pins) == set(audit.EXT) and sum(pin["count"] for pin in pins.values()) == 1539,
        "published baseline pins do not cover 1,539 records across all eight locales",
    )
    names = [f"{index}.bin" for index in range(len(audit.EXT))]
    require(
        {name for name in embedded if name.startswith("cjk/") and name.endswith(".bin")}
        == {f"cjk/{name}" for name in names},
        "ROM contains an incomplete or unexpected native pack set",
    )
    native_budget = budget["native_packs"]
    by_locale = {entry["language"]: entry for entry in native_budget}
    require(
        len(native_budget) == len(audit.EXT) and set(by_locale) == set(audit.EXT),
        "resource budget must cover all eight native packs",
    )

    paths = {"EXPANDED-MANIFEST.json": manifest_path}
    for name, locale in zip(names, audit.EXT):
        path = need_file(assets, name, PACK_LIMIT)
        data = embedded[f"cjk/{name}"]
        entry = entries[locale]
        sha = digest(data)
        require(
            data[:4] == b"CJK2" and data == path.read_bytes() and sha == entry["sha256"],
            f"{locale}: staged, manifested, and ROM-embedded CJK2 bytes differ",
        )
        pack = audit.decode_pack(data)
        words = len(pack["records"])
        pin = pins[locale]
        require(
            pack["format"] == 2 and type(entry["records"]) is int and words == entry["records"]
            and entry["baseline"] == pin["count"] and entry["added"] == words - pin["count"]
            and entry["pack_bytes"] == len(data) and entry["glyphs"] == len(pack["glyphs"])
            and entry["resident_bytes"] == pack["resident_bytes"],
            f"{locale}: expanded manifest metadata differs from embedded pack",
        )
        audited = language_report[locale]
        require(
            audited["format"] == 2 and audited["words"] == words
            and audited["sha256"] == sha and audited["resident_bytes"] == pack["resident_bytes"],
            f"{locale}: packed-language audit differs from embedded pack",
        )
        measured = by_locale[locale]
        require(
            measured["format"] == 2 and measured["words"] == words
            and measured["payload_bytes"] == len(data)
            and measured["allocation_bytes"] == pack["resident_bytes"],
            f"{locale}: resource budget differs from embedded pack",
        )
        check_preservation(locale, pack, pin)
        del pack
        paths[name] = path
    paths["cjk_ui_ids.h"] = need_file(assets, "cjk_ui_ids.h", EVIDENCE_FILE_LIMIT)
    for name in ("CJK-FONT-NOTICE.txt", "CORE-FONT-NOTICE.txt"):
        if (assets / name).exists():
            paths[name] = need_file(assets, name, EVIDENCE_FILE_LIMIT)
    return paths, check_notices(assets, manifest)


def check_sourced(source, embedded, language_report):
    paths = {}
    for code in CYRILLIC:
        for filename in (*RESOURCE_MAX, *META_FILES):
            name = f"{code}/{filename}"
            paths[name] = need_file(source, name, RESOURCE_MAX.get(filename, EVIDENCE_FILE_LIMIT))
        if (source / code / EXTRA_FILE).exists():
            name = f"{code}/{EXTRA_FILE}"
            paths[name] = need_file(source, name, EVIDENCE_FILE_LIMIT)
        checked, dictionary, pools = _inspect(source, code)
        require(
            all(embedded.get(f"cyrpreview/{code}/{name}") == data for name, data in checked.items()),
            f"{code}: sourced and ROM-embedded assets differ",
        )
        audited = language_report[code]
        require(
            audited["words"] == dictionary["words"] and audited["passwords"] == pools["words"],
            f"{code}: packed-language audit differs from embedded dictionary or pools",
        )
    return paths


def check_elf_stamp(path, stamp):
    with path.open("rb") as stream:
        require(stream.read(4) == b"\x7fELF", f"{path} is not an ELF image")
        tail = b""
        for block in iter(lambda: stream.read(CHUNK), b""):
            data = tail + block
            if stamp in data:
                return
            tail = data[-(len(stamp) - 1):]
    raise ValueError("ELF is missing the expected build revision stamp")


def check_rom(rom_dir, commit):
    rom = need_file(rom_dir, "wordPass.nds", ROM_LIMIT)
    elf = need_file(rom_dir, "wordPass.elf", ROM_LIMIT)
    checksum = need_file(rom_dir, "wordPass.nds.sha256", 1024)
    language_path = need_file(rom_dir, "build/language-packed-audit.json", EVIDENCE_FILE_LIMIT)
    budget_path = need_file(rom_dir, "build/rom-budget-integrated.json", EVIDENCE_FILE_LIMIT)

    raw = rom.read_bytes()
    rom_info = {"bytes": len(raw), "sha256": digest(raw)}
    require(512 <= len(raw) <= ROM_LIMIT, "ROM is outside the 32 MiB expanded budget")
    checksum_fields = checksum.read_text(encoding="ascii").split()
    require(
        checksum_fields in ([rom_info["sha256"], "wordPass.nds"], [rom_info["sha256"], "*wordPass.nds"]),
        "wordPass.nds.sha256 does not match the supplied ROM",
    )
    stamp = f"BUILD {commit[:7]}".encode("ascii") + b"\0"
    offset, _, _, arm_size = struct.unpack_from("<4I", raw, 0x20)
    require(
        0 < offset < offset + arm_size <= len(raw)
        and raw.find(stamp, offset, offset + arm_size) >= 0,
        "ROM ARM9 executable is missing the expected build revision stamp",
    )
    check_elf_stamp(elf, stamp)

    budget = read_json(budget_path)
    reserve = budget["remaining_before_other_allocations_bytes"]
    require(
        budget["status"] == "pass" and budget["mode"] == "expanded" and budget["violations"] == []
        and budget["rom_bytes"] == len(raw) and budget["rom_limit_bytes"] == ROM_LIMIT
        and budget["minimum_static_reserve_bytes"] == MIN_RESERVE
        and type(reserve) is int and reserve >= MIN_RESERVE
        and reserve == budget["linker_heap_span_bytes"] - budget["largest_active_pack_allocation_bytes"],
        "expanded resource budget does not match the ROM or falls below 64 KiB static reserve",
    )
    report = read_json(language_path)
    require(set(report) == set(LOCALES), "packed-language audit must cover all 21 locales")
    for locale, entry in report.items():
        require(
            type(entry["words"]) is int and entry["words"] > 0 and entry["issues"] == {},
            f"{locale}: packed-language audit reported incomplete data or issues",
        )
    embedded = audit.nitro(raw)
    paths = {
        ROM_MEMBER: rom,
        "wordPass.elf": elf,
        "wordPass.nds.sha256": checksum,
        "verification/language-packed-audit.json": language_path,
        "verification/rom-budget-integrated.json": budget_path,
    }
    return paths, embedded, report, budget, rom_info


def check_verification(root, commit, run_url):
    summary_path = need_file(root, "gate-summary.json", EVIDENCE_FILE_LIMIT)
    summary = read_json(summary_path)
    gates = summary.get("gates")
    require(
        type(summary.get("schema_version")) is int and summary["schema_version"] == 1
        and summary.get("commit") == commit and summary.get("run_url") == run_url
        and isinstance(gates, dict) and REQUIRED_GATES <= gates.keys()
        and all(status == "pass" for status in gates.values()),
        "gate summary must match this commit and run with all declared gates passing",
    )
    paths = {}
    total_size = 0
    for name, path in tree_files(root).items():
        if path.suffix.lower() not in {".log", ".json", ".png", ".txt"}:
            continue
        size = path.stat().st_size
        require(size <= EVIDENCE_FILE_LIMIT, f"verification file exceeds size limit: {name}")
        paths[name] = path
        total_size += size
        require(
            len(paths) <= 512 and total_size <= EVIDENCE_TOTAL_LIMIT,
            "verification evidence exceeds the file count or total size limit",
        )
    require(any(path.suffix.lower() in {".log", ".txt"} for path in paths.values()), "no verification logs")
    return paths, gates


def archive_source(staging, commit):
    source = staging / "wordPass-source.tar"
    history = staging / "source-history.bundle"
    git("archive", "--format=tar", "--prefix=source/", f"--output={source}", commit)
    refs = {}
    for line in git("for-each-ref", "--format=%(objecttype) %(objectname) %(refname) %(symref)").splitlines():
        kind, sha, ref, *symbolic = line.split()
        if kind == "commit" and not symbolic:
            refs[ref] = sha
    require(any(ref.startswith("refs/audit/pull/") for ref in refs), "fetch pull request refs before packaging")
    git("bundle", "create", str(history), "--all")
    git("bundle", "verify", str(history))
    heads = {
        ref: sha for sha, ref in (line.split(maxsplit=1)
                                 for line in git("bundle", "list-heads", str(history)).splitlines())
    }
    require(commit in heads.values(), "history bundle omits the checked-out commit")
    require(all(heads.get(ref) == sha for ref, sha in refs.items()), "history bundle omits a local commit ref")
    return source, history, heads


def add_member(members, name, path):
    safe_name(name)
    if name in members:
        require(file_info(members[name]) == file_info(path), f"conflicting ZIP member {name}")
    else:
        members[name] = path


def render_readme(commit, run_url, report, rom_hash):
    lines = [
        "# WordPass 21-language expanded build",
        "",
        f"Verified source commit {commit}",
        f"GitHub Actions run {run_url}",
        f"ROM SHA-256 {rom_hash}",
        "",
        "Use the standalone .nds file or extract wordPass.nds. The matching ELF is wordPass.elf.",
        "The archived checkout is in source/. The Git history is in source-history.bundle.",
        "Native and Russian/Ukrainian dictionaries ship with their attribution and source manifests.",
        "Build and gameplay evidence is in verification/.",
        "",
        "The counts below are the playable records in the eight expanded native-script packs.",
        "",
        "| Locale | Records |",
        "| --- | ---: |",
    ]
    lines.extend(f"| {locale} | {report[locale]['words']:,} |" for locale in audit.EXT)
    return "\n".join(lines) + "\n"


def add_source_tree(archive, source, expected):
    with tarfile.open(source, mode="r|") as tree:
        for item in tree:
            path = safe_name(item.name.rstrip("/") if item.isdir() else item.name)
            require(path.parts[0] == "source", f"unexpected path in Git archive: {item.name}")
            if item.isdir():
                continue
            name = path.as_posix()
            require(name not in expected, f"duplicate Git archive member {name}")
            info = zipfile.ZipInfo(name, time.gmtime(item.mtime)[:6])
            info.create_system = 3
            info.compress_type = zipfile.ZIP_DEFLATED
            if item.issym():
                safe_name(item.linkname)
                data = item.linkname.encode("utf-8")
                info.external_attr = 0o120777 << 16
                archive.writestr(info, data)
                expected[name] = {"sha256": digest(data), "bytes": len(data)}
            else:
                require(item.isfile(), f"unsupported Git archive entry: {name}")
                info.external_attr = (0o100000 | (item.mode & 0o777)) << 16
                info.file_size = item.size
                with tree.extractfile(item) as stream, archive.open(info, "w") as destination:
                    expected[name] = stream_info(stream, destination)
                require(expected[name]["bytes"] == item.size, f"truncated Git archive entry: {name}")


def add_text_member(archive, expected, name, data):
    require(name not in expected, f"duplicate generated ZIP member {name}")
    archive.writestr(name, data)
    expected[name] = {"sha256": digest(data), "bytes": len(data)}


def write_zip(target, members, source, readme, details):
    expected = {name: file_info(path) for name, path in sorted(members.items())}
    require(expected[ROM_MEMBER] == details["rom"], "staged ROM changed before compression")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=6, strict_timestamps=False) as archive:
        for name, path in sorted(members.items()):
            archive.write(path, name)
        add_source_tree(archive, source, expected)
        add_text_member(archive, expected, "README.md", readme.encode("utf-8"))
        manifest = json.dumps({**details, "files": expected}, indent=2, sort_keys=True) + "\n"
        add_text_member(archive, expected, "MANIFEST.json", manifest.encode("utf-8"))
        sums = "".join(
            f"{info['sha256']}  {name}\n" for name, info in sorted(expected.items())
        )
        add_text_member(archive, expected, "SHA256SUMS", sums.encode("utf-8"))
    with zipfile.ZipFile(target) as archive:
        names = archive.namelist()
        require(len(names) == len(expected) and set(names) == set(expected), "ZIP member catalog differs")
        damaged = archive.testzip()
        require(damaged is None, f"ZIP CRC failed for {damaged}")
        for name, info in expected.items():
            with archive.open(name) as stream:
                require(stream_info(stream) == info, f"ZIP member differs from verification: {name}")
    return len(expected)


def package(args):
    check_checkout(args.commit, args.run_url)
    rom_paths, embedded, report, budget, rom_info = check_rom(args.rom_dir, args.commit)
    native_paths, notices = check_native(args.assets, embedded, report, budget)
    cyr_paths = check_sourced(args.sourced, embedded, report)
    del embedded
    evidence, gates = check_verification(args.verification, args.commit, args.run_url)

    args.out.mkdir(parents=True, exist_ok=True)
    args.out = args.out.resolve()
    label = f"WordPass-21-language-expanded-{args.commit[:7]}"
    out_rom = args.out / f"{label}.nds"
    out_zip = args.out / f"{label}.zip"
    with tempfile.TemporaryDirectory(prefix=".wordpass-release-", dir=args.out) as directory:
        staging = Path(directory)
        standalone = staging / out_rom.name
        zipped = staging / out_zip.name
        shutil.copyfile(rom_paths[ROM_MEMBER], standalone)
        require(file_info(standalone) == rom_info, "standalone ROM differs from verified input")
        rom_paths[ROM_MEMBER] = standalone
        source, history, heads = archive_source(staging, args.commit)
        members = {}
        for name, path in rom_paths.items():
            add_member(members, name, path)
        add_member(members, "source-history.bundle", history)
        for prefix, group in (
            ("native-packs", native_paths),
            ("native-packs/source-notices", notices),
            ("source/source-notices", notices),
            ("sourced-preview", cyr_paths),
            ("verification", evidence),
        ):
            for name, path in group.items():
                add_member(members, f"{prefix}/{name}", path)

        readme = render_readme(args.commit, args.run_url, report, rom_info["sha256"])
        details = {
            "source_commit": args.commit,
            "run_url": args.run_url,
            "rom": rom_info,
            "static_reserve_bytes": budget["remaining_before_other_allocations_bytes"],
            "source_manifest_sha256": file_info(notices["SOURCES.json"])["sha256"],
            "expanded_manifest_sha256": file_info(native_paths["EXPANDED-MANIFEST.json"])["sha256"],
            "locale_record_counts": {locale: data["words"] for locale, data in report.items()},
            "history_refs": heads,
            "gates": gates,
        }
        count = write_zip(zipped, members, source, readme, details)
        standalone.replace(out_rom)
        zipped.replace(out_zip)

    print(f"Verified ZIP contents and CRC for {count} members")
    for path in (out_rom, out_zip):
        info = file_info(path)
        print(f"{path.name}  {info['bytes']} bytes  SHA-256 {info['sha256']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("assets", "rom-dir", "sourced", "verification", "out"):
        parser.add_argument(f"--{flag}", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--run-url", required=True)
    args = parser.parse_args()
    try:
        package(args)
    except (OSError, ValueError, KeyError, TypeError, AssertionError, struct.error, tarfile.TarError, zipfile.BadZipFile) as exc:
        parser.exit(1, f"Release package verification failed: {exc}\n")


if __name__ == "__main__":
    main()
