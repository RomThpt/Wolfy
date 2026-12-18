# Wolfy

Wolfy is a pocket multitool for the Arduino Nesso N1. Keep the product
specification in English. In `SPEC.md`, distinguish confirmed decisions from
proposals and measured results from targets.

## Project status

The firmware prototype includes portable C++17 logic. Run `make check`
with GNU Make and a C++17 compiler. This runs `make lint` and `make typecheck`
as one warnings-as-errors syntax pass, then builds and runs each
`tests/*.cpp` as a standalone host test in a temporary directory.
Run `node --test tools/theme/*.test.js tools/update/*.test.js` for Studio
and the signed updater. Run `python3 -B -m unittest discover -s tools/home`
for the USB bridge and private Home profiles. Run
`python3 -B -m unittest discover -s tools/pair` for local USB radio pairing.
Cross-compile the sketch with
`arduino-cli compile -b esp32:esp32:arduino_nesso_n1 firmware/Wolfy`.
See [README.md](README.md) for the tested versions. Keep board validation
separate from host results. The shared Wire bus must stay active when leaving
Level. Avoid the battery initialization helper when reading charge status
because it changes charger settings. Poll radio shutdown retries even while
the display is blank. Keep wireless modes mutually exclusive through teardown.
LoRa Chat and Mesh share endpoint nonce and replay state. Keep Mesh relay
keys separate from endpoint pair keys. Before any SX1262 packet TX, require
Radio Settings authorization and a durable shared airtime reservation. Keep
receive-only measurements and local demos free of transmit commands.

Append new apps to the [registry](firmware/Wolfy/NativeApps.h). Their order
defines persistent IDs for settings, favorites and backups. Add each app
to one category in `Menu.h` and mirror its route in Studio. Keep the
Walkie favorite mapped to Messages and local demos under Settings →
Developer. See the [SDK guide](sdk/README.md) for shutdown and input.

Load themes once at startup and keep the mapped flash valid while rendering.
Reserve the two slots at `0xfd0000` and plan FFat migration before changing
layouts. Never erase unrecognized slots. A committed Wi-Fi transfer remains
successful if the final browser response is lost. See the [theme guide](themes/README.md).

## Agile development

Use GitHub Issues as the backlog and GitHub pull requests for review.
Use `gh` for GitHub operations. Keep the primary checkout on `main`.

1. **Refine the backlog.** Each issue describes a user outcome, scope,
   acceptance criteria, dependencies and a test plan. Reference relevant
   checks from [SPEC.md](SPEC.md) by ID. Split work that cannot be reviewed
   in one small PR into linked issues.
2. **Plan the iteration.** Agree on a goal, prioritize ready issues and
   identify blockers. Only start work selected for the iteration.
3. **Assign ownership.** The coordinator assigns one subagent to each
   active issue. Use `gpt-6.2-sol` with reasoning effort `high` for every
   subagent, including reviewers. Pass the issue, allowed files, acceptance
   criteria and worktree path in the handoff. Run independent issues in
   parallel and sequence changes that overlap.
4. **Develop and review.** Each issue has one branch, one dedicated Git
   worktree and one PR targeting `main`. The owner works only in the
   assigned worktree. A reviewer checks the diff against the issue and
   reports findings without modifying the owner's files.
5. **Close the iteration.** Review completed work against the goal, return
   unfinished issues to the backlog and record follow-up improvements.

## Worktree and PR lifecycle

Create the worktree from the latest `origin/main` before assigning work.
Use `feature/`, `fix/` or `refactor/` followed by the issue number and a short
slug. For example, issue #42 would use the following commands from the
primary checkout.

```sh
git fetch origin main
git worktree add --no-track -b feature/42-level ../Wolfy-42-level origin/main
```

- Track the issue number, branch, local path and PR number together in the
  coordinator's task list. Keep local paths out of public GitHub content.
- After the first tested commit, push the branch with `git push -u origin HEAD`
  from its worktree and open a draft PR with `gh pr create --draft --base main`.
  Include `Closes #42` for this example. Keep the same worktree and PR through
  all review rounds. Report blockers on the issue.
- Rebase onto the latest `origin/main` before final review and rerun checks.
  Never overwrite another contributor's changes.
- After merge, confirm the worktree is clean and no subagent is using it.
  Remove only that worktree with `git worktree remove ../Wolfy-42-level`
  from the primary checkout. Preserve unmerged work and investigate any
  cleanup refusal. Never force removal.

## Definition of done

- Before each commit, run `git diff --cached --check`. For documentation,
  verify links, tables and consistency with the spec. For code, run lint
  and type checks followed by the existing tests and relevant board checks.
- Use atomic Conventional Commits with an imperative subject under 72
  characters, such as `docs(spec): clarify level calibration`. Reference
  the issue in the commit body. Keep authorship trailers out of commits.
- The PR explains the user-visible change, maps acceptance criteria to
  evidence, lists commands and results, and identifies untested hardware
  behavior. Update the spec when agreed product behavior changes.
- Mark the PR ready once checks pass. Resolve review findings and obtain
  approval before merge. Confirm the linked issue closed after merge.

## Hardware checks

- Ask before writing to the device. A USB serial port and an Espressif
  identifier alone do not establish that the board is a Nesso N1.
- Before replacing firmware, verify a private backup of the original flash.
  Keep device dumps and local tool installations out of version control.
- The onboard IR LED transmits only. Validate appliance behavior separately
  from local confirmation that a command was sent.
- Test short presses, long presses and wake gestures on the board. A release
  event must never trigger an action on a newly opened screen.
