# Native streamed gameplay bridge and remaining source intake

Baseline `257970dbfddbb83cb1ba0ef3a2e26267f433623f`: the experimental
Latin growth CI run 46645034347 passed host lookup, ROM audit and emulator
submission for all nine supplements. The 3,639,358-entry candidate is
31.8 MiB (33,342,464 bytes); the normal 32 MiB storage ceiling leaves
211,968 bytes. The previous 11-language growth target is retained. This
pass does not add any verified new real vocabulary to the ROM yet.

## Native gameplay bridge (host-only feature flag)

`WP_NATIVE_GROWTH` connects the CJX1 reader to the actual native frontend
for testing. A base lookup wins before consulting a supplement. The callback
receives only a validated adjacent tile path. Supplemental ordinals are
returned in an int, while the published `CjGame.lastWord` and base IDs remain
16-bit. The frontend keeps the last supplemental ID separately. Normal word
submission, heat, flames, clue publication, scoring and career updates are
shared with the existing implementation. Query and definition cache state
prevents repeat file reads for a settled selection. Each language closes its
stream before freeing the base pack. Classic manual validation alone uses it;
Daily, training, seeded deals, hints and recovery still use the base pack.
Missing, invalid or mismatched supplements fall back to base play.

The new host-only test uses 100,000 synthetic QA records, exercises an ordinal
above 65,535 via actual touch input, verifies score/fire/clue updates, stable
rendering, base submissions, historical mode exclusions, missing/corrupt
fallback and identical seeded openings. The existing 100,000 exact lookup,
corrupt-pack, fire, Daily and eleven input tests passed locally. Reader state
is 384 bytes on the host ABI, excluding stdio state. The synthetic test data
is not a dictionary and must never be staged in a ROM. The new frontend flag
is not wired into normal ROM builds; real source-backed candidates and an
explicit larger-storage audit profile are prerequisites. No physical DS
latency or linked-memory result is claimed for the flag.

## Remaining ten candidate jobs

English uses the pinned dwyl source list and both pinned US/UK Hunspell
spellcheckers; Finnish uses pinned FrequencyWords forms with at least two
occurrences, Voikko spelling and a non-name morphology analysis. The exact
Voikko versions, resource hashes and copyright notices are recorded. The
native intake reuses existing lexical filters, real definitions and source
identifiers; only already-dealt glyphs, existing Hindi tile IDs and renderable
readings qualify. Each acquired snapshot is retained with its exact hash and
license; a changed upstream snapshot is recorded, not silently substituted for
the old release. The candidate generator reports actual counts and shortfalls.
The historical native source selections and base assets remain unchanged.

Run the separate `remaining-growth-candidates.yml` workflow to obtain all ten
candidate reports. No candidate may become a release input merely because its
job succeeded. Review the source counts, provenance and content, then stage
only exact approved packs, allow an explicitly larger ROM storage budget while
retaining the original-DS RAM reserve, and test actual DS submission and I/O.
Longer words and additional glyphs will be needed if existing tile/length
limits prevent reaching 100,000 additions in a language. No abbreviation,
synthetic sequence, duplicate or unsupported spelling should be used as filler.
