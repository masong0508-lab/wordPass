# PR95 historical source

These files are exact copies from PR95 head
`1fea780174fd8cba7433cf9d5ffbdc1075bf487d`:

| Archived file | Original path | Git blob |
|---|---|---|
| WORDPASS-20-LANGUAGES.md | docs/WORDPASS-20-LANGUAGES.md | f243a39681e4335116b6d1e4dea6ec78418fdecc |
| gen_extra_assets.py | experiments/cjk/gen_extra_assets.py | 2389a36ff4db52a2600daf27c21249615130248b |

They document an older, incompatible language layout: Greek occupied game ID18
and the build had seven native packs. They are retained as historical evidence,
not active build inputs. Current Indonesian remains ID18/pack5; Greek is
ID20/pack7. Use `experiments/cjk/gen_expanded.py` for the current expanded build,
or `gen_extended.py --include-greek` for the preserved CJK1 path.
The original authored vocabulary and UI are retained two directories above.
