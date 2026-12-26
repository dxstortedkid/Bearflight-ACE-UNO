# Bearflight Flight Core

Before starting or resuming development, read
[the first-flight roadmap](docs/development/flight-roadmap.md), especially
**Current checkpoint** and **Rules for changing scope**. Check the branch
and working tree. The roadmap is the single source of current priorities.
The IRQ study, lab milestones and historical application are references.

Start with the [documentation index](docs/README.md) for experiments,
hardware and historical context. Use the [architecture map](ARCHITECTURE.md), [decision record](docs/decisions/README.md)
and [evidence index](docs/verification/README.md) as needed. When a result
changes, link the tested revision and report from the index. Keep the
README summary consistent with the checkpoint. Rebuild API graphs with
`doxygen Doxyfile` after source changes; keep generated output local.

- If asked to continue, work on the first unmet acceptance criterion of
  the active stage. State the intended result and how to verify it.
  If equipment is missing, follow the roadmap's blocked-work rule.
- Keep the working path in `firmware/flight-core` on `flight-core`.
  Maintain the [two superloops](README.md#firmware-generations) on their own branches.
  Preserve baseline tags, earlier experiments and the vendor SDK.
  Follow [CONTRIBUTING.md](CONTRIBUTING.md). Use Russian for conversation,
  English for documentation and source comments, dxstortedkid and GPL-3.0-only.
- Explain experiments before running them. Separate host, board and
  flight evidence. Keep raw captures local. Never infer authorization
  for powered propulsion or flight from a USB bench test.
- After work that changes progress, update the roadmap checkpoint in
  the same change: evidence, open limitations, next action and blockers.
  Do not advance a stage on implementation alone. Keep optional improvements
  deferred unless the user changes scope or a recorded failure requires one.
