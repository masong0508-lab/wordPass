#!/usr/bin/env python3
"""Offline, attributable intake of externally sourced Russian/Ukrainian Hunspell.

This does NOT automatically certify or distribute a new playable locale.
Input dictionaries and license notices must be obtained from upstream by
the operator. We keep those resources OUT of the default 11-language ROM.

Example:
  python3 tools/lang/import_cyr_hunspell.py --code ru \
    --dic path/to/ru_RU.dic --aff path/to/ru_RU.aff \
    --notice path/to/README_ru_RU.txt --origin https://... \
    --out build/ru-experiment \
    --extra-themes path/to/ru-extra-themes.json

  Optional theme expansions are editorial candidates only, never auto-added.
  They must occur in the legally sourced spelling dictionary and retain their
  original Ukrainian/Russian orthography. Default imports still use 160
  starter passwords (four per theme).

  python3 tools/lang/import_cyr_hunspell.py --selftest build/cyr-intake
"""
import argparse
import hashlib
import json
import random
from pathlib import Path
import sys
import unicodedata

import dict_v4 as d4
import tiles_v2 as t2
import pools_v2 as p2
from check_cyr_seeds import check_language
from themes import ORDER
from hunspell import expand

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_BUDGET = 1536 * 1024  # practical per-language dictionary RAM budget

# Keyboard, typographic and modifier-letter apostrophes denote the
# same Ukrainian separator. The optional spelling extension preserves the
# actual form in dictionary metadata, not as a 34th gem. The default
# importer remains plain-letter only; flagged pools can use exact spellings.
UK_APOSTROPHES = "'’ʼ"


def canonical_uk_apostrophe(form):
    word = unicodedata.normalize("NFC", form.strip()).upper()
    return word.replace("'", "ʼ").replace("’", "ʼ")



def apostrophe_paths(apostrophized, plain_words):
    """Map unambiguous 33-letter paths to attested canonical spellings.

    If a plain word shares a path it keeps its original spelling. If two
    distinct apostrophe spellings share a path, exclude both rather than
    guessing which source form the player meant. These collisions are
    counted separately in the source manifest.
    """
    candidates = {}
    for spelling in sorted(apostrophized):
        try:
            path, mask, canonical = d4.project_uk(spelling)
        except ValueError:
            continue
        if mask:
            candidates.setdefault(path, set()).add(canonical)
    unique = {path: next(iter(forms)) for path, forms in candidates.items()
              if path not in plain_words and len(forms) == 1}
    ambiguous = sum(len(forms) for path, forms in candidates.items()
                    if path in plain_words or len(forms) != 1)
    return unique, ambiguous


def normalize(token, index):
    word = unicodedata.normalize("NFC", token.strip()).upper()
    if (not d4.MIN_LEN <= len(word) <= d4.MAX_LEN or
        any(ord(ch) not in index for ch in word)):
        return None
    return word


def read_catalog(code):
    check_language(code)
    rows = json.loads((ROOT / "data" / "cyrlex" /
                       (code + "_themes.json")).read_text(encoding="utf-8"))
    themes = {row["title"]: row["words"] for row in rows}
    return themes, {word for row in rows for word in row["words"]}


def expand_themes_from_source(code, path, themes, starters, source_words, spellings=None):
    """Accept explicit language-specific, unreviewed, source-backed additions.

    English theme keys are identifiers, NEVER English/Russian/Ukrainian words
    to put into the playable pack. The original 40 translated titles remain
    fixed. No semantic matching or automatic theming is invented by software.
    """
    if path is None:
        return set()
    raw = json.loads(Path(path).read_text(encoding="utf-8"))
    if (not isinstance(raw, dict) or set(raw) !=
            {"language", "review_status", "themes"} or
            raw["language"] != code or
            raw["review_status"] != "unreviewed-candidates" or
            not isinstance(raw["themes"], dict) or not raw["themes"]):
        raise ValueError(f"{code}: expansion must specify its language, "
                         "unreviewed status and nonempty theme mapping")
    titles = dict(zip(ORDER, themes))
    if len(titles) != 40 or any(key not in titles for key in raw["themes"]):
        raise ValueError(f"{code}: unknown or missing canonical theme identity")
    index = {cp: i for i, cp in enumerate(d4.alphabet(code))}
    spellings = spellings or {}
    added = set()
    for english, entries in raw["themes"].items():
        if not isinstance(entries, list) or not 1 <= len(entries) <= 64:
            raise ValueError(f"{code}/{english}: provide 1..64 editorial candidates")
        for word in entries:
            if (not isinstance(word, str) or
                word != unicodedata.normalize("NFC", word) or not word.isupper()):
                raise ValueError(f"{code}/{english}: invalid spelling: {word!r}")
            if code == "uk" and any(ch in word for ch in UK_APOSTROPHES):
                projected, mask, canonical = d4.project_uk(word)
                if not mask or canonical != word or spellings.get(projected) != word:
                    raise ValueError(f"{code}/{english}: unattested or ambiguous apostrophe {word}")
            else:
                projected = word
                if any(ord(ch) not in index for ch in word) or word not in source_words:
                    raise ValueError(f"{code}/{english}: {word} absent from licensed source dictionary")
            if not 4 <= len(projected) <= 9:
                raise ValueError(f"{code}/{english}: invalid physical letter count: {word!r}")
            if projected in starters or projected in added:
                raise ValueError(f"{code}/{english}: duplicate password path {word}")
            added.add(projected)
            themes[titles[english]].append(word)
    return added


def rank_words(path, index):
    if path is None:
        return []
    seen, ranked = set(), []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        fields = line.split()
        if not fields:
            continue
        word = normalize(fields[0], index)
        if word is not None and word not in seen:
            ranked.append(word)
            seen.add(word)
    return ranked


def sample_sourced_forms(code, words, required, limit):
    """Reproducible *unranked* spelling coverage, not a frequency claim.

    The upstream Hunspell dictionary is often too large for DS RAM.
    Draw deterministically within 3-6, 7-9 and 10-20 letter bands, keeping
    every validated themed password. The original source and notice remain
    pinned in the manifest and distributed alongside the opt-in build.
    """
    if limit < len(required):
        raise ValueError("source sampling limit would discard themed passwords")
    if len(words) <= limit:
        return words
    rng = random.Random(0x20161122 if code == "ru" else 0x20261122)
    available = [sorted(w for w in (words - required) if lo <= len(w) <= hi)
                 for lo, hi in ((3, 6), (7, 9), (10, d4.MAX_LEN))]
    left = limit - len(required)
    quotas = [left * 65 // 100, left * 30 // 100, left]
    quotas[2] -= quotas[0] + quotas[1]
    chosen = set(required)
    for group, quota in zip(available, quotas):
        chosen.update(rng.sample(group, min(len(group), quota)))
    if len(chosen) < limit:
        # Redistribute unused quota across bands without creating a false
        # word-frequency ranking or discarding any mandatory password.
        others = sorted(words - chosen)
        chosen.update(rng.sample(others, limit - len(chosen)))
    assert len(chosen) == limit and required <= chosen
    return chosen


def build(code, dic, aff, notice, origin, out,
          rank=None, max_words=0, max_dict_bytes=DEFAULT_BUDGET,
          extra_themes=None, sample_words=0, apostrophe_chains=False):
    if code not in ("ru", "uk"):
        raise ValueError("supported Cyrillic source codes: ru, uk")
    if apostrophe_chains and (code != "uk" or rank or max_words):
        raise ValueError("apostrophe chains are Ukrainian-only and require unranked intake/sampling")
    if not origin or not origin.startswith(("https://", "http://")):
        raise ValueError("a nonblank origin URL is mandatory for attribution")
    notice_bytes = Path(notice).read_bytes()
    if len(notice_bytes) < 12:
        raise ValueError("license/attribution notice missing or implausibly short")
    dic = Path(dic)
    aff = Path(aff)
    if not dic.is_file() or not aff.is_file():
        raise ValueError("both the spelling dictionary and its affix rules are required")
    themes, seeds = read_catalog(code)
    index = {cp: i for i, cp in enumerate(d4.alphabet(code))}

    # Expand Hunspell affix flags rather than pretending the root .dic entries
    # are all playable inflections. Default Hunspell expander drops capitalized
    # proper names and forbids marked ONLYINCOMPOUND / FORBIDDENWORD roots.
    forms = expand(str(dic), str(aff),
                   allow_internal_apostrophes=(code == "uk"))
    apostrophized = set()
    words = set()
    for form in forms:
        if code == "uk" and any(ch in form for ch in UK_APOSTROPHES):
            canonical = canonical_uk_apostrophe(form)
            parts = canonical.split("ʼ")
            if len(parts) > 1 and all(part and part.isalpha() for part in parts):
                apostrophized.add(canonical)
        word = normalize(form, index)
        if word is not None:
            words.add(word)
    if not words:
        raise ValueError("no safe Cyrillic words survived parsing")
    missing = seeds - words
    if missing:
        raise ValueError(f"{len(missing)} candidate passwords absent from source dictionary: "
                         + ", ".join(sorted(missing)[:18])
                         + " (edit/review catalog, do not inject unsupported words)")
    # Check plain candidates against the original unpunctuated source set,
    # and punctuated candidates against the exact unambiguous spelling map.
    spellings, collisions = {}, 0
    if apostrophe_chains:
        spellings, collisions = apostrophe_paths(apostrophized, words)
    extras = expand_themes_from_source(code, extra_themes, themes, seeds, words, spellings)
    required = seeds | extras
    words.update(spellings)
    eligible_count = len(words)
    if max_words and max_words < len(required):
        raise ValueError(f"--max-words={max_words} would discard mandatory "
                         f"themed passwords ({len(required)})")

    if sample_words:
        if rank or max_words:
            raise ValueError("--sample-words is separate from frequency ranking or --max-words")
        # Native board/score regressions exercise a genuine short word in
        # EACH language outside the themed-password subset. Preserve these
        # only when the pinned *actual* Hunspell source contains the spelling.
        # Never inject invented or unsupported vocabulary into a source pack.
        smoke_words = {"ru": {"ЁЖИК"}, "uk": {"ЇЖАК"}}[code]
        if not smoke_words <= words:
            raise ValueError(f"{code}: source does not attest required board "
                             f"playthrough words {sorted(smoke_words - words)}")
        if apostrophe_chains:
            # Keep real everyday orthographic regression words in the
            # sampled source pack, but only when the pinned source attests
            # their exact, unambiguous spelling. Do not invent missing forms.
            expected = {"МЯСО": "МʼЯСО", "ПЯТЬ": "ПʼЯТЬ", "ЗВЯЗОК": "ЗВʼЯЗОК"}
            for path, spelling in expected.items():
                if spellings.get(path) != spelling:
                    raise ValueError(f"pinned Ukrainian source lacks unambiguous {spelling}")
            smoke_words |= set(expected)
        words = sample_sourced_forms(code, words, required | smoke_words, sample_words)
    ranked = rank_words(rank, index)
    if max_words and len(words) > max_words:
        if not ranked:
            raise ValueError("word budget requires an independently sourced frequency ranking; "
                             "lexicographic cutoff would bias the dictionary")
        selected = set(required)
        for word in ranked:
            if len(selected) >= max_words:
                break
            if word in words:
                selected.add(word)
        if len(selected) < max_words:
            # No invented frequency for non-ranked words: remaining source
            # entries are retained only in deterministic codepoint order and
            # remain RARE, not incorrectly promoted to common.
            selected.update(sorted(words - selected)[:max_words - len(selected)])
        words = selected
    common = {word for word in ranked[:15000] if word in words}
    if not common:
        # Preview-only fallback. No assertion that these 160 seed words are
        # statistically common or native-editor-approved.
        common = seeds
    retained_spellings = {path: spelling for path, spelling in spellings.items()
                          if path in words}
    dictionary = d4.build(code, words, common, retained_spellings)
    if len(dictionary) > max_dict_bytes:
        raise ValueError(f"dictionary is {len(dictionary)} bytes > {max_dict_bytes} budget; "
                         "supply a reviewed frequency ranking and --max-words")
    tiles = t2.build(code, words)
    pools = p2.build(code, dictionary, themes, preserve_order=True,
                     allow_apostrophes=apostrophe_chains)
    d4.verify(dictionary)
    t2.verify(tiles, dictionary)
    report = p2.verify(dictionary, pools)
    if report["themes"] != 40 or report["words"] != 160 + len(extras):
        raise ValueError("40-theme source-backed candidate library incomplete")
    if len(pools) > 256 * 1024:
        raise ValueError("expanded 40-theme pool exceeds Nintendo DS preview budget")

    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for filename, payload in (("dict.bin", dictionary), ("tiles.bin", tiles),
                              ("pools.bin", pools)):
        (out / filename).write_bytes(payload)
    (out / "LICENSE-SOURCE.txt").write_bytes(notice_bytes)
    # Preserve longer source spellings separately from the fixed-width WPD4.
    # The raw surface forms have already passed the existing Hunspell expander.
    # Do not silently strip Ukrainian apostrophes or count these as playable.
    long_inventory = set()
    for form in forms:
        spelling = unicodedata.normalize("NFC", form.strip()).upper()
        if code == "uk":
            spelling = canonical_uk_apostrophe(spelling)
            path = spelling.replace("ʼ", "")
            if "ʼ" in spelling and any(not part for part in spelling.split("ʼ")):
                continue
        else:
            path = spelling
        if 21 <= len(path) <= 56 and all(ord(ch) in index for ch in path):
            long_inventory.add(spelling)
    long_path = out / "long-word-inventory.txt"
    long_path.write_text("".join(word + "\n" for word in sorted(long_inventory)), encoding="utf-8")
    extras_copy = out / "THEME-EXTRAS.json"
    if extra_themes is not None:
        extras_copy.write_bytes(Path(extra_themes).read_bytes())
    elif extras_copy.exists():
        extras_copy.unlink()
    sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
    manifest = {
        "status": "EXPERIMENTAL: not certified for release",
        "language": code, "origin": origin,
        "dictionary_source_sha256": sha(dic),
        "affix_source_sha256": sha(aff),
        "license_notice_sha256": hashlib.sha256(notice_bytes).hexdigest(),
        "source_valid_word_count": len(forms),
        "long_word_inventory_count": len(long_inventory),
        "long_word_inventory_sha256": sha(long_path),
        "long_word_inventory_status": "21..56 letters, source candidates only; not packed or playable",
        "source_tile_eligible_word_count": eligible_count,
        "ukrainian_apostrophe_source_forms": len(apostrophized),
        "ukrainian_apostrophe_forms_retained": len(retained_spellings),
        "ukrainian_apostrophe_projection_collisions": collisions,
        "ukrainian_apostrophe_forms_unrepresented": len(apostrophized) - len(retained_spellings),
        "ukrainian_apostrophe_example_forms": sorted(apostrophized)[:12],
        "apostrophe_policy": (
            "Unambiguous source spellings stored with non-tile apostrophe masks; "
            "plain paths preferred, collisions excluded; exact themed spellings supported"
            if apostrophe_chains else "Preserve source spelling; opt-in non-tile separator intake disabled"),
        "retained_word_count": len(words),
        "common_tier_count": len(common),
        "unranked_source_sampling_limit": sample_words if sample_words else None,
        "unranked_source_sampling_policy": (
            "65 percent 3-6 letters, 30 percent 7-9 letters, remainder 10-20; "
            "seeded uniform selection within length bands, mandatory themes kept; "
            "not frequency reviewed" if sample_words else "none"),
        "starter_theme_count": 40, "starter_password_count": 160,
        "extra_password_count": len(extras),
        "total_password_count": report["words"],
        "apostrophe_password_count": report["apostrophe_words"],
        "theme_expansion_status": ("unreviewed-candidates" if extra_themes
                                   else "none"),
        "theme_expansion_sha256": (sha(extra_themes) if extra_themes else None),
        "dictionary_bytes": len(dictionary),
        "tile_bytes": len(tiles), "pool_bytes": len(pools),
        "frequency_source": str(rank) if rank else "NONE: candidate seeds marked common for engineering only",
        "warnings": [
            "Native-speaker review, mature frequency tiers and content filtering still required",
            "The starter 160 passwords and any unreviewed expansions are not release-ready",
            "Theme assignments and extra vocabulary require independent native-speaker review",
            "Verify source and derivative redistribution obligations for all components",
            ("Ukrainian apostrophe words are supported as unambiguous source-backed chains; "
             "and exact themed passwords; excluded forms and native review remain outstanding"
             if apostrophe_chains else "Ukrainian apostrophe spellings excluded in this plain-letter build"),
        ],
    }
    (out / "SOURCE-MANIFEST.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"CYR INTAKE {code}: {len(words)} source words, {len(dictionary)} dictionary bytes, "
          f"40 themes, {report['words']} passwords ({len(extras)} additional), "
          f"{len(pools)} pool bytes; "
          f"apostrophe forms retained={len(retained_spellings)}, "
          f"excluded={len(apostrophized)-len(retained_spellings)}; status EXPERIMENTAL")
    return manifest


def selftest(folder):
    root = Path(folder)
    root.mkdir(parents=True, exist_ok=True)
    notice = root / "NOTICE.synthetic.txt"
    notice.write_text("Synthetic fixtures generated by wordPass for testing only.\n",
                      encoding="utf-8")
    aff = root / "test.aff"
    aff.write_text("SET UTF-8\n", encoding="utf-8")
    for code in ("ru", "uk"):
        themes, seeds = read_catalog(code)
        fixtures, _ = d4.FIXTURES[code]
        # The extra entry is SYNTHETIC (not a real lexical candidate) and
        # appears only in this temporary source-coverage test.
        synthetic = "".join(chr(cp) for cp in d4.alphabet(code)[:4])
        assert synthetic not in seeds
        words = sorted(set(fixtures) | seeds | {synthetic})
        # Deterministic unranked spelling-sampler regression. All these
        # artificial tokens are for tests only; they never enter a ROM.
        cps = [chr(cp) for cp in d4.alphabet(code)]
        samples = set()
        for k in range(1000):
            samples.add("".join(cps[(k // (33 ** j)) % 33] for j in range(4)))
        required = set(seeds)
        inputs = samples | required
        first = sample_sourced_forms(code, inputs, required, 200)
        assert first == sample_sourced_forms(code, inputs, required, 200)
        assert len(first) == 200 and required <= first
        try:
            sample_sourced_forms(code, inputs, required, 159)
        except ValueError:
            pass
        else:
            raise AssertionError("word sampling discarded mandatory themed passwords")
        dic = root / (code + ".dic")
        # Exercise all three real Ukrainian apostrophe encodings, which
        # must be accounted for but NEVER turned into misspelled DS words.
        if code == "uk":
            words += ["п'ять", "м’ясо", "звʼязок"]
        dic.write_text(str(len(words)) + "\n" +
                       "\n".join(word.lower() for word in words) + "\n",
                       encoding="utf-8")
        extras = root / (code + ".extra-themes.json")
        extras.write_text(json.dumps({
            "language": code, "review_status": "unreviewed-candidates",
            "themes": {"BINDERY": [synthetic]},
        }, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        # Default builds remain unchanged even if a larger source has words
        # not explicitly assigned to the 40 original themes.
        baseline = root / (code + "-starter-only")
        base_result = build(code, dic, aff, notice,
                            "https://example.invalid/synthetic",
                            baseline, max_dict_bytes=DEFAULT_BUDGET)
        assert base_result["total_password_count"] == 160
        assert not (baseline / "THEME-EXTRAS.json").exists()
        dest = root / code
        result = build(code, dic, aff, notice, "https://example.invalid/synthetic",
                       dest, max_dict_bytes=DEFAULT_BUDGET,
                       extra_themes=extras)
        assert result["starter_theme_count"] == 40
        assert result["starter_password_count"] == 160
        assert result["extra_password_count"] == 1
        assert result["total_password_count"] == 161
        assert result["theme_expansion_status"] == "unreviewed-candidates"
        assert result["theme_expansion_sha256"] == hashlib.sha256(
            extras.read_bytes()).hexdigest()
        assert (dest / "THEME-EXTRAS.json").read_bytes() == extras.read_bytes()
        try:
            build(code, dic, aff, notice, "https://example.invalid/synthetic",
                  root / "unsafe-budget", max_words=160, rank=extras,
                  extra_themes=extras)
        except ValueError as err:
            assert "mandatory" in str(err)
        else:
            raise AssertionError("truncated source word budget dropped themed passwords")
        # An extra password absent from the licensed dictionary, a repeated
        # original seed, and cross-locale JSON must all be rejected.
        for candidate in (
            {"language": code, "review_status": "unreviewed-candidates",
             "themes": {"BINDERY": ["ЖЖЖЖ"] if code == "ru" else ["ЇЇЇЇ"]}},
            {"language": code, "review_status": "unreviewed-candidates",
             "themes": {"BINDERY": [next(iter(seeds))]}},
            {"language": "uk" if code == "ru" else "ru",
             "review_status": "unreviewed-candidates",
             "themes": {"BINDERY": [synthetic]}},
        ):
            invalid = root / (code + ".invalid-extra.json")
            invalid.write_text(json.dumps(candidate, ensure_ascii=False),
                               encoding="utf-8")
            try:
                expand_themes_from_source(code, invalid, dict(themes), seeds,
                                          set(words))
            except ValueError:
                pass
            else:
                raise AssertionError("invalid source/theme mapping was accepted")
        if code == "uk":
            assert result["ukrainian_apostrophe_forms_unrepresented"] == 3
            assert set(result["ukrainian_apostrophe_example_forms"]) == {
                "ПʼЯТЬ", "МʼЯСО", "ЗВʼЯЗОК"
            }, "all Ukrainian apostrophe variants should normalize identically"
            supported = root / "uk-spelling-enabled"
            extended = build(code, dic, aff, notice, "https://example.invalid/synthetic",
                             supported, extra_themes=extras, apostrophe_chains=True)
            assert extended["ukrainian_apostrophe_forms_retained"] == 3
            assert extended["ukrainian_apostrophe_forms_unrepresented"] == 0
            assert extended["total_password_count"] == 161
            extended_dict = (supported / "dict.bin").read_bytes()
            assert d4.verify(extended_dict)["apostrophe_words"] == 3
            assert p2.verify(extended_dict, (supported / "pools.bin").read_bytes())["words"] == 161
            # A plain source spelling takes precedence over its conflicting
            # projected path. A different separator position is ambiguous.
            paths, conflicts = apostrophe_paths(
                {"МʼЯСО", "ПʼЯТЬ", "ПЯʼЯТЬ", "ПʼЯЯТЬ"}, {"МЯСО"})
            assert paths == {"ПЯТЬ": "ПʼЯТЬ"} and conflicts == 3
            try:
                p2.build("uk", extended_dict, {"ПЕРЕВІРКА": ["МЯСО"]})
            except ValueError:
                pass
            else:
                raise AssertionError("apostrophe-only spelling entered plain WPP2 pool")
            punctuated_extras = root / "uk-apostrophe-extra-themes.json"
            punctuated_extras.write_text(json.dumps({
                "language": "uk", "review_status": "unreviewed-candidates",
                "themes": {"BINDERY": [synthetic], "COOKERY": ["МʼЯСО"]}
            }, ensure_ascii=False), encoding="utf-8")
            punctuated = root / "uk-password-spelling-enabled"
            result2 = build(code, dic, aff, notice, "https://example.invalid/synthetic",
                            punctuated, extra_themes=punctuated_extras, apostrophe_chains=True)
            assert result2["total_password_count"] == 162
            assert result2["apostrophe_password_count"] == 1
            assert p2.verify((punctuated / "dict.bin").read_bytes(),
                             (punctuated / "pools.bin").read_bytes())["apostrophe_words"] == 1
            try:
                build(code, dic, aff, notice, "https://example.invalid/synthetic",
                      root / "uk-no-orthography", extra_themes=punctuated_extras)
            except ValueError:
                pass
            else:
                raise AssertionError("punctuated password accepted without opt-in")
        else:
            assert result["ukrainian_apostrophe_forms_unrepresented"] == 0
        dictionary = (dest / "dict.bin").read_bytes()
        pools = (dest / "pools.bin").read_bytes()
        assert p2.verify(dictionary, pools)["words"] == 161
        assert p2.verify((baseline / "dict.bin").read_bytes(),
                         (baseline / "pools.bin").read_bytes())["words"] == 160
        assert (dest / "LICENSE-SOURCE.txt").read_bytes() == notice.read_bytes()
    print("CYR INTAKE OK: 40 themes, 160 starter vs 161 source-backed "
          "test passwords, attribution and invalid-expansion rejection; "
          "Ukrainian apostrophes preserved in audit")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--selftest", metavar="FOLDER")
    p.add_argument("--code", choices=("ru", "uk"))
    p.add_argument("--dic")
    p.add_argument("--aff")
    p.add_argument("--notice")
    p.add_argument("--origin")
    p.add_argument("--out")
    p.add_argument("--rank")
    p.add_argument("--extra-themes", help="JSON: unreviewed, source-backed themed candidates")
    p.add_argument("--max-words", type=int, default=0)
    p.add_argument("--sample-words", type=int, default=0,
                   help="bounded, deterministic unranked source coverage, NOT frequency")
    p.add_argument("--apostrophe-chains", action="store_true",
                   help="opt-in Ukrainian non-tile spelling metadata (unranked only)")
    p.add_argument("--max-dict-bytes", type=int, default=DEFAULT_BUDGET)
    args = p.parse_args()
    if args.selftest:
        selftest(args.selftest)
    elif all((args.code, args.dic, args.aff, args.notice, args.origin, args.out)):
        if args.max_words < 0 or args.sample_words < 0 or args.max_dict_bytes < 1024:
            p.error("word and byte budgets must be positive")
        build(args.code, args.dic, args.aff, args.notice, args.origin, args.out,
              rank=args.rank, max_words=args.max_words,
              max_dict_bytes=args.max_dict_bytes,
              extra_themes=args.extra_themes, sample_words=args.sample_words,
              apostrophe_chains=args.apostrophe_chains)
    else:
        p.error("provide --selftest or --code, --dic, --aff, --notice, --origin and --out")

if __name__ == "__main__":
    main()
