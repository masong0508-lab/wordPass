# Preserved staged Lockdown experiment (PR #30)

The alternative ladder is retained in source and can be built with
`make WP_EXPERIMENTAL_LOCKDOWN_RAMP=1`. Ordinary builds keep the published rules.
Run `make clean` before enabling or disabling the switch so every object uses
the selected rules.
The previous two-seed-batch study did not establish a consistent improvement:
the largest adjacent clear-rate drop worsened in 13 of 22 weak-bot comparisons.
The original branch and its commits remain part of main's history.

The staged ladder uses twin-fire shares of 2/8 on shelves 15–16, 3/8 on 17–18,
4/8 on 19–20, and 5/8 on 21. Pulse spacing stays at four turns on shelves 15–17
and returns to three on shelf 18. Shelves before 15 and from 22 onward, as well
as all Daily rules, are unchanged.

`make check-lockdown-ramp` checks both builds against independent tables. The
staged progression workflow and `tools/check/balance_sweep.py --lockdown-ramp`
compare identical current sources, dictionaries, player models and seeds with
only this switch changed. `tools/check/balance_ramp_report.py` retains the
original per-language report and unchanged-control checks at shelves 14 and 23.
These are simulated player outcomes, not human difficulty or frame-rate data.
