# Contributing

Bug reports, measurements and pull requests are welcome.

## Reporting a problem

Open an issue with:

- the version shown at the bottom left of the menu;
- for the PC: Sunshine version, GPU and encoder, and the report of the session (*Sessions*, △, *Report on a phone*);
- for the PS5: its model, the way it was played (home, direct link, PlayStation), and the logs (*Sessions*, △, *Logs on a phone*);
- for a crash, the dump `ux0:data/psp2core-*.psp2dmp` (or its decoding, `tools/dev/crash-dump.sh`).

Measurements comparing settings on the same game and spot are the most useful contribution: the
`.txt` percentiles make two sessions easy to compare.

## Code

- C (gnu99), two-space indentation, as the surrounding code.
- Code, comments, identifiers and log messages in English. Interface strings in English in the
  source (`N_("...")`, `tr("...")`), with their French and Spanish in the table of `src/i18n.c`.
- Comments say why, and name the source of an idea or a measurement (fork, commit, document).
- A performance change states what it was measured against, or that it is not measured yet; add it
  to [docs/design/pc/performance.md](docs/design/pc/performance.md).
- Threads that call moonlight-common-c or the HTTP client are pthreads; streaming threads go
  through `thread_place()` (`src/thread_policy.c`).
- The PS5 engine (`ps5/`) gives facts; words and drawing belong to the app
  ([docs/design/architecture.md](docs/design/architecture.md)).
- Logic that does not need the Vita belongs in a module the PC tests can build (like
  `src/video/pacing.c`), with a test in `tools/tests`.

Before a pull request: the VPK builds, `tools/tests/run.sh` passes, and for interface changes
`tools/ui-preview/run.sh` reports no text that does not fit, in the three languages.

## Commits

One logical change per commit, with a message that says what changed and why. Changes to
moonlight-common-c go into `third_party/patches/moonlight-common-c/` as a numbered patch, applied to
the copy in `third_party/moonlight-common-c`.
