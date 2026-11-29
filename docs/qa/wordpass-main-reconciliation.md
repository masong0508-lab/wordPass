# WordPass main reconciliation, November 28, 2026

## Source recovery

Remote main started at `4a906f954290f81ad79bdb5e4889442f4c6b0933`. The verified
20-language stack at `1f90b8b4e3e43641a896dbbcdc31c1bb1af0aa2d` contained 36 of
40 open PR heads. The remaining heads were reconciled individually:

| PR | Preserved work | Resolution |
| --- | --- | --- |
| 57 | Handedness-sensitive title instruction | Retained the equivalent newer title rendering and original ancestry. |
| 86 | Urgent-fire word hints in Russian/Ukrainian | Integrated the bounded fire-priority search and its tests. The later stack's 13-language build restored the memory reserve. |
| 95 | Greek vocabulary/UI and 67 unique KO/HI/TR words | Appended Greek at ID 20 and appended supplementary words to the published sequences. Kept Indonesian at ID 18. |
| 30 | Alternative staged Lockdown curve and paired bot study | Retained as `WP_EXPERIMENTAL_LOCKDOWN_RAMP=1`, with unchanged default rules and a current-source comparison workflow. |

The exact 40 reviewed tips and their original PR bases are preserved in
`wordpass-pr-heads-2026-11-28.json`. Branches are retained. Integration uses merge
parents rather than deleting or squashing away history.

The latest recoverable saved ROM was the actual 1f90b8b build. A previous chat
mentioned a 114,996-word expansion, but no corresponding source commit, patch,
saved source bundle or newer ROM was found. This reconciliation does not claim
that expansion. Its counts come from generated and audited assets.

## Preserved identities and vocabulary

| Native pack | Game ID | Records before | Records now |
| --- | ---: | ---: | ---: |
| Simplified Chinese | 13 | 252 | 252 |
| Traditional Chinese | 14 | 252 | 252 |
| Japanese | 15 | 252 | 252 |
| Korean | 16 | 141 | 159 |
| Hindi | 17 | 157 | 176 |
| Indonesian | 18 | 160 | 160 |
| Turkish | 19 | 165 | 195 |
| Greek | 20 | separate branch | 93 |

The combined native packs have 1,539 entries. All original record bytes are
pinned by hashes extracted from the delivered ROM. Existing Hindi syllable IDs
are retained when new syllables are added. Historical Daily dates retain their
original per-locale prefixes, including the original 132-word CJK pool through
November 27. Classic and later Daily games use the expanded packs.

Indonesian continues using WPID records. Greek uses WPEL and migrates the old
Greek candidate's internal record index only when reading WPEL files. It never
reinterprets an Indonesian record as Greek. Alternate authored source text and
glosses are retained unchanged under `experiments/cjk/recovered`.

## Validation

- Original main and the integration baseline passed the full native suite.
- Both default and experimental fire ladders passed independent literal-rule
  fixtures; the paired CLI smoke study retained control shelves 14 and 23.
- Generated packs passed published-record preservation, every recovered word,
  native glyph and distinct-pack tests.
- The expanded native simulation exercised 1,280 deterministic boards with
  address/undefined-behavior sanitizers, covering words, hints, fire-safe reveals,
  and subsequent shelves.
- All ten independent non-Latin careers, torn-write recovery, Greek candidate
  migration, and historical Daily pool boundaries passed native tests.
- Independent review compared the delivered and integrated ROM files directly:
  no NitroFS files were removed, and all seven released vocabulary prefixes
  remained byte-identical.
- Review regressions reproduced and then repaired two failures: incomplete
  native asset sets silently built, and a corrupt native pack remained selected.
  Real Make staging tests now cover all three pack counts and copy failure.
  Corrupt-payload and malformed-record emulator tests verify disabled choices,
  persisted English fallback, and playable English after a power cycle.
- The full native suite passed again after the stricter asset staging change.

Final ROM hashes, exact build identity, packed counts, memory reports and emulator
results belong to the delivered build's manifest. Native tests alone do not
establish hardware performance or complete linguistic review.
