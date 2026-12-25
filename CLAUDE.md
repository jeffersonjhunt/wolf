# One Off Wolfenstein: working here

## What this is

This is One Off Wolfenstein, a port of id Software's Wolfenstein 3D source release to the OO-2 under OODOS 2.x, in C
and 65816 assembly, built with the OO-2 SDK. Like the DOOM port, it is also one of the OO-2's **requirements
engines**: the port runs in software first, then moves onto each new capability of the machine as it lands
([docs/requirements.md](docs/requirements.md)).

The spec is [spec.md](spec.md), and the units are in [PLAN.md](PLAN.md). Start with the spec, then oocs's
`docs/oo2-development.md`, the OODOS 2.x Programmer's Guide (chapters 7, 8 and 9: devices, video, sound), and the
OOGS design (the oocs wiki's "OOGS design" page, or oogs's `docs/design.md` until it moves there). The DOOM port
(`DOOM` on the Gitea server) is the model this repo follows: read its findings and its build before solving a
problem it has already solved.

- **Done** is One Off Wolfenstein 1.0: the game on the OO-2, on the machine's own capabilities (PLAN.md).
- **Out of scope:** publishing the game data or anything made from it; changing an OOCS repository or the DOOM
  port from here.
- **Stage:** open for extension, closed for change, as in oocs. Nothing of One Off Wolfenstein has been published,
  so anything here may still change.
- **Source of truth:** [spec.md](spec.md) for what the port must do, id's reference build and its goldens for what
  the game does (the demos must sync), and the board for what is planned and decided.

## Where things are

- **This repo:** `wolf` on the Gitea server, which is `origin`. It may be mirrored publicly, so nothing private goes
  in it: no host names, home paths, bucket names, personal details or credentials (oocs `AGENTS.md`, "Content").
- **id's source** is in `wolf3d/`: id's release, imported unchanged in W1's first commit
  ([THIRD-PARTY.md](THIRD-PARTY.md)). The import stays as it was: [reference/REF](reference/REF) names its tree, and
  the goldens are built from that. Every change since is a diff against it, in a later commit.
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
- **The gate,** once at a branch's end, before claiming a unit: `make clean`, then
  `<oocs>/tools/gate.sh LOG make goldens golddump host hostunit hosttest oocheck enumcheck audit16 test`, on one of
  the hosts below, under its lock, judged by LOG's last line, `exit N`. `make test` alone runs only the card's tests. `GATE` stays unset: the one `gate.sh`
  holds the lock for the whole run. The parts ([docs/BUILD.md](docs/BUILD.md)):
  - `goldens`: id's code as imported plays its four demos in DOSBox-X; its checksums must be
    `reference/goldens.sha256`'s, so the reference is unchanged. `golddump`: the same run, keeping each step's bytes
    for `hosttest`.
  - `host`: the host build ([docs/host.md](docs/host.md)).
  - `hostunit`: the host's unit tests, each against its reference; demo 0's step 0 against the golden; the
    buffered golden checksums, the card's way, against the reference's.
  - `hosttest`: the four demos on the host, step by step against the reference.
  - `oocheck`: id's files and the port's under oocc, as the card compiles them: no error, and no warning of lost bits
    that its reviewed list doesn't account for.
  - `enumcheck`: oocc and the host compiler agree on the size and signedness of id's enum types.
  - `audit16`: the 16-bit audit of id's files against its reviewed list ([docs/audit16.md](docs/audit16.md)).
  - `test`: the card's tests in the emulator: start-up and the data sums against the host's, the CRC's 65816
    assembly against its C, E1M1's state at load and a tic later against the host's, and demo 0 against the host's
    and the goldens.
  - **Its time** is written here at its next full run (W5's first gate).
- **Heavy and timed runs go to the hosts the environment sheet names** (house rule 36): the gate, `make goldens`,
  `golddump`, `timing` and `atanref`, and the card runs. A light build or a single host test may run here. They are
  sent with oocs's `tools/gate.sh --host` (oocs `tools/README.md`), from the worktree:
  ```
  G=<oocs's tools/, at origin/main, in a folder under $HOME>
  SDK=~/oo2-sdk/oo2-sdk-<pinned version>-linux-x86_64
  $G/gate.sh --host NAME --sync $SDK --sync <main checkout>/private LOG \
      sh -c "export OO2SDK=$SDK && make clean &&
          make goldens golddump host hostunit hosttest oocheck enumcheck audit16 test"
  ```
  - **NAME** is one of those hosts, as the private hosts file (`~/.config/oocs/hosts.env`) names it. The run takes
    that host's lock, and LOG comes back here.
  - **What is copied:** `gate.sh` copies the worktree, the repository's `.git` and its own `tools/`. The worktree's
    `private` link is copied as a link, so `--sync` its target, the main checkout's `private/`. The hosts are
    x86_64, so `--sync` the pinned SDK built for that, installed beside this machine's as
    [docs/BUILD.md](docs/BUILD.md) says. `OO2SDK` is set in the command: nothing else of this environment goes.
  - **`build/` is not copied,** and the host keeps its own between runs, so `make clean` is in the command.
  - **The image** is the one the hosts file names, with oocs's `tools/gate-host.Dockerfile` on top. `make goldens`'
    and `make audit16`'s containers run on the host's Docker.
- **Long card runs are done by hand, at milestones,** and `make test` keeps the short case (E1M1 at load and a tic,
  and demo 0): every map (`-oolevel all` in `test/level.test`) and all four demos (`-oodemos 4` in
  `test/demos.test`), each a one-word change that is not committed, with its result reported on the milestone
  ([docs/BUILD.md](docs/BUILD.md#the-test) says how). The owner, 2026-12-24, on issue 12, to the builder's
  recommendation to keep E1M1 in `make test` and run every map by hand at milestones: "as recommended". And on
  issue 13, to W4's plan, whose decision 4 is the same for the demos: "as recommended, start W4".
- **Missing game data fails the test.** It never skips. A worktree has no `private/`, so link it with one directory
  symlink.
- **On any test failure: stop,** write down what failed and the fix you propose, and ask before changing code or
  tests.

## How work is run, and how it reaches the owner

The lifecycle is the **`sdlc` skill**. Each unit is tier `undeployed`: it builds files that are verified in the
emulator, and ships nothing to a runtime. A unit's state is `.sdlc-state.json` at its worktree's root
(gitignored). The software baseline and the release go to the owner for acceptance before they are called done.

<!-- sdlc:begin -->
tracker: gitea
roles.coordinator: claude-coord
roles.builder: claude-builder
release.merge_by: host
verify.require_negative: true
skill.min_version: 1.6.1
setup.roles: coordinated
setup.model: DOOM
milestone.current: Software baseline
setup.accepted: 2026-12-25
<!-- sdlc:end -->

- **The coordinator only coordinates; builders build,** as in DOOM and oocs: `claude-coord` plans, briefs and
  checks the builders and talks to the owner; a unit's code, tests and docs are built by a builder
  (`claude-builder`); reviews are done by read-only reviewers. Heavy runs go through oocs's `tools/gate.sh`, to
  the hosts the environment sheet names ("What verify means here").
- **Where it stands** (`milestone.current`): the milestones are **Software baseline** (W5 to W11 to go), then
  Requirements (P1, P2) and One Off Wolfenstein 1.0 (X1 to X6). Move the setting, and harvest (the skill's
  `references/harvest.md`), when a milestone closes.
- **How a build reaches the owner:** a card image in the workspace's `images/` folder for each pull request and
  milestone (above); for a milestone, an acceptance card with a build number and a list of what to try, on the
  unit's issue. The owner merges; that is the acceptance of a pull request.

### What is copied from the model, DOOM

- **Copied:** the shape of the repository and of PLAN.md's units (spikes, then W0 to W11, then the profile and the
  capabilities); tracking in Gitea with an issue for each unit and the owner's decisions quoted; the two agents'
  accounts and the coordinator and builder roles; the owner merging pull requests; the private game data and how
  tests use it; a card in `images/` for each pull request; a C reference for every assembly routine.
- **Different here:** the issues are on the OOCS board, not a board of its own; video and input go through OOGS;
  the gate is `make clean` and one chain of make's targets under `gate.sh` ("What verify means here"), not DOOM's
  `make check` and `make gate` by category; there is no
  `.sdlc/campaign.json`.
