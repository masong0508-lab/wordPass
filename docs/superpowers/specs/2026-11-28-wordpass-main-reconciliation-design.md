# WordPass main reconciliation

## Intent

Continue the user's existing WordPass work, integrate pending pull requests into
main, improve the game, and retain content from divergent branches. The user has
authorized integration and development; this is a continuation of the existing
Nintendo DS game and language expansion, not a replacement project.

## Evidence and constraints

- Remote main began at `4a906f954290f81ad79bdb5e4889442f4c6b0933`.
- The tested 20-language candidate is `1f90b8b4e3e43641a896dbbcdc31c1bb1af0aa2d`.
  It contains 36 of the 40 open PR heads by ancestry and 182 commits after main.
- Preserve the original 11-language game, integrated Russian/Ukrainian, all
  tutorials, Classic/Daily careers, glyph rendering, music, and save recovery.
- Preserve language IDs 0 through 19. In the delivered candidate, Indonesian is
  ID 18 and Turkish is ID 19. Recover Greek as a new ID 20 and a separate WPEL
  career, rather than replacing Indonesian or reinterpreting an existing save.
- Preserve word ordering and Hindi tile IDs for existing Daily games.
- Keep the minimum 65,536-byte static memory reserve and existing emulator gates.
- Retain branch history. Do not force-push, delete branches, or discard assets.
- An unverified prior chat mentions 114,996 words. No corresponding commit or
  saved source was recovered. Report measured counts from actual generated
  assets rather than treating that statement as delivered code.

## Approach

Use the verified 20-language stack as the integration base. Reconcile the four
outside heads individually: equivalent title hint (#57), urgent-fire hint (#86),
alternate native-language content (#95), and the experimental fire ramp (#30).
Keep the latter opt-in because its recorded bot study did not justify replacing
the default difficulty curve. Incorporate alternate vocabulary additively with
stable published prefixes. Extend CI to run the combined native-script build on
main, so the newest languages are covered after integration.

A wholesale merge of the alternate language branch would replace Indonesian and
remove the stronger pack audit. Retaining both as divergent release branches
would prolong the user's problem. The additive reconciliation is the selected
implementation decision because it preserves both sets of work.

## Verification and delivery

Use the existing native suite as the baseline, then test the changed language
registry, career isolation, vocabulary preservation, native glyph packs, urgent
fire hints, and unchanged default fire curve. Build the matching ROM/ELF pair,
run memory and packed-language audits and relevant emulator suites, then push
the verified integrated commit to main. Record exact commit, checks, PR ancestry,
and remaining limitations in the repository. Deliver the new build when it can
be verified; do not substitute an earlier ROM under a new name.
