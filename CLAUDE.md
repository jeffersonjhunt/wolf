# One Off Wolfenstein: working here

This is One Off Wolfenstein, a port of id Software's Wolfenstein 3D source release to the OO-2 under OODOS 2.x, in C
and 65816 assembly, built with the OO-2 SDK. Like the DOOM port, it is also one of the OO-2's **requirements
engines**: the port runs in software first, then moves onto each new capability of the machine as it lands
([docs/requirements.md](docs/requirements.md)).

The spec is [spec.md](spec.md), and the units are in [PLAN.md](PLAN.md). Start with the spec, then oocs's
`docs/oo2-development.md`, the OODOS 2.x Programmer's Guide (chapters 7, 8 and 9: devices, video, sound), and the
OOGS design (the oocs wiki's "OOGS design" page, or oogs's `docs/design.md` until it moves there). The DOOM port
(`DOOM` on the Gitea server) is the model this repo follows: read its findings and its build before solving a
problem it has already solved.

## Where things are

- **This repo:** `wolf` on the Gitea server, which is `origin`. It may be mirrored publicly, so nothing private goes
  in it: no host names, home paths, bucket names, personal details or credentials (oocs `AGENTS.md`, "Content").
- **id's source** is imported into its own folder unchanged at the first unit that needs it (THIRD-PARTY.md). Every
  change after that is a diff against id's code.
- **The game data is never committed or published, and neither is anything made from it.** It comes from the owner's
  copy in the private assets bucket. Its location is in a private settings file outside the repo
  ([docs/BUILD.md](docs/BUILD.md#the-game-data)).
  - **Testing with it is fine,** as with DOOM's WAD: tests and local cards use it freely, but neither it nor a card
    that carries it goes on a website or into a release.
- **The SDK:** `OO2SDK`, at the version pinned in the README ([docs/BUILD.md](docs/BUILD.md)).
- **The OOCS repos** (`oocs`, `oodos`, `oo-2`, `oocc`, `ooap`, `ooe-6502`, `oogs`, `oogui`) are for reading only, at
  `origin/main`. Never commit to them from here. When the port needs something from them, it goes on this repo's
  issue for the need, with a link to [docs/requirements.md](docs/requirements.md). Then stop for the owner, who files
  it in the other repo.
- **Read the DOOM port, never change it.**

## Where work is tracked

- **In Gitea, not in this repo,** by the process in oocs's `AGENTS.md` ("Where work is tracked"):
  - plans, the owner's decisions (quoted, with the date), reviews and the backlog are issues in this repo, on the
    **OOCS board**. Its columns are Backlog, Next, In progress, Waiting on owner, Ready to merge and Done.
  - An issue names what it waits on (its dependencies) and its milestone.
- **Each unit of [PLAN.md](PLAN.md) has an issue.** PLAN.md says what a unit is; the issue says where it stands.
- A branch names its issue (`feat/5-w0-scaffold`), and its pull request says `Closes #5`. **The owner merges.**
- Agents push and comment as their own Gitea accounts (`claude-coord`, `claude-builder`), never with the owner's
  key. Tokens come from the private env file, never printed.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`.

## How to work

- **One worktree per unit:** `wolf.worktrees/<branch>`, a sibling of this repo, on the issue's branch. Never work on
  `main`.
- **id's code stays recognisable.** Change it in place, as small diffs, and mark each non-obvious change with
  `/* OO-2: why */`. Don't reformat or reorganise id's files.
- **id's x86 assembly is replaced, not translated line by line.** Each replacement keeps a C version as its
  reference, and a test compares the two.
- **Every 65816 assembly routine keeps a C reference,** and a test that compares the two.
- **Generated data is made by `tools/`** from the game data, into `build/`. It is never edited by hand and never
  committed.
- **Python** tools run as `python3 -I`, with the standard library unless `tools/requirements.txt` says otherwise.
- **For each pull request and milestone,** copy the verified card to the workspace's `images/` folder as
  `wolf-<unit>-<pr or name>.img`, so the owner can follow the port on their emulator, as DOOM does. It carries the
  game data: it is private, so never upload or share it.

## What verify means here

- **The emulator is the target.** The host build proves only the C.
- **Prove each new check can fail:** plant a fault, see the test catch it, then take the fault out. Must-fail cases
  and pinned sizes, counts or times are not committed. Speed is reported on the issue and in the pull request, never
  pinned.
- **A pixel test that compares nothing fails.** Check that the sampled points differ in colour.
- **No wall-clock time in a test** (oocs `AGENTS.md`). Compare content, never dates.
- **Build from clean** (`make clean test`) before claiming a unit.
- **Missing game data fails the test.** It never skips. A worktree has no `private/`, so link it with one directory
  symlink.
- **On any test failure: stop,** write down what failed and the fix you propose, and ask before changing code or
  tests.

## SDLC

The lifecycle is the **`sdlc` skill**. Each unit is tier `undeployed`: it builds files that are verified in the
emulator, and ships nothing to a runtime. A unit's state is `.sdlc-state.json` at its worktree's root
(gitignored). The software baseline and the release go to the owner for acceptance before they are called done.

<!-- sdlc:begin -->
tracker: gitea
roles.coordinator: claude-coord
roles.builder: claude-builder
release.merge_by: host
verify.require_negative: true
<!-- sdlc:end -->
