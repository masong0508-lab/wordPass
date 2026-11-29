# Recovered sibling vocabulary

`pr95_words.tsv` and `pr95_ui.json` are the unchanged authored sources from
`1fea780174fd8cba7433cf9d5ffbdc1075bf487d` (PR #95). They include alternate
readings and glosses for overlapping entries, which remain available here.

The combined builder keeps every released record from `1f90b8b` first, then
appends the sibling's 18 additional Korean, 19 Hindi, 30 Turkish, and 93 Greek
words. Indonesian retains language ID 18; Greek is appended at ID 20 and pack 7.
Use `gen_extended.py --include-greek --out DIR` for the 21-language build.

`../published_native_prefixes.json` pins the actual record bytes extracted from
the released `WordPass-20-language-1f90b8b.nds`, and `../hindi_tile_ids.json`
preserves its shaped Hindi tile identities. These pins keep earlier Daily boards
stable when additional words and Hindi clusters are introduced.
