# One Off Wolfenstein: working here

## What this is

This is One Off Wolfenstein, a port of id Software's Wolfenstein 3D source release to the OO-2 under OODOS 2.x, in C
and 65816 assembly, built with the OO-2 SDK. Like the DOOM port, it is also one of the OO-2's **requirements
engines**: the port runs in software first, then moves onto each new capability of the machine as it lands
([docs/requirements.md](docs/requirements.md)).

The spec is [spec.md](spec.md), and the units are in [PLAN.md](PLAN.md). Start with the spec, then the SDK's
development guide (oocs's `docs/oo2-development.md`; the SDK's `README.txt` says where it is published), the OODOS
2.x Programmer's Guide (chapters 7, 8 and 9: devices, video, sound), and the OOGS design (the oocs wiki's "OOGS
design" page, or oogs's `docs/design.md` until it moves there). The DOOM port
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
- **id's source** is in `wolf3d/`, imported unchanged in W1's first commit (THIRD-PARTY.md). Every change after
  that is a diff against id's code.
- **The game data is never committed or published, and neither is anything made from it.** It comes from the owner's
  copy in the private assets bucket. Its location is in a private settings file outside the repo
  ([docs/BUILD.md](docs/BUILD.md#the-game-data)).
  - **Testing with it is fine,** as with DOOM's WAD: tests and local cards use it freely, but neither it nor a card
    that carries it goes on a website or into a release.
- **The SDK:** `OO2SDK`, at the version pinned in the README ([docs/BUILD.md](docs/BUILD.md)).
- **The OOCS repos** (`oocs`, `oodos`, `oo-2`, `oocc`, `ooap`, `ooe-6502`, `oogs`, `oogui`) are the platform's own
  projects, and the SDK is all of them this port depends on: it builds and tests with the SDK only, and no clone of
  them is kept beside this repo (the owner, 2026-12-25). What the port needs to know about the platform comes from
  the SDK: its development guide, its headers and its README. When a question needs more, a file of theirs can be
  read on the forge. Never commit to them from here. When the port needs something from them, it goes on this
  repo's issue for the need, with a link to [docs/requirements.md](docs/requirements.md). Then stop for the owner,
  who files it in the other repo.
  - **Write the need ready to file,** as a text the owner can file as it stands: which repository it is for (oocc,
    oogs, oodos, ...), what is asked, what happens today with the evidence, why the port needs it and which unit
    waits. Never name a need by a label alone. Twice the owner could not tell what they were asked to file:
    2026-12-23, "ok what is G1 and G2? I thought that was your reference to milestones."; 2026-12-24, "what exactly
    are you looking for from OOCC, give me a write-up of what you are looking for".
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
- **Every added test says what it guards,** by the sdlc skill's line (`references/testing.md`, "Every added test says
  what it guards"): `test: <name> | guards: <the failure it would catch> | plausible: <yes, and how; or no> | gate:
  <what it adds>`, in the plan, the brief, any review finding that asks for a test, and the pull request, which lists
  the lines with how each test was seen to fail. "plausible: no" is a test that is not written.
- **Plant a fault only where reading the test doesn't show it can fail** (the skill's "Mutants and negative tests:
  rarely"): then plant it, see the test catch it, and take the fault out; where a plant is skipped, say so and why.
  Must-fail cases and pinned sizes, counts or times are not committed. Speed is reported on the issue and in the pull
  request, never pinned. The owner, 2026-12-27, on issue 15: "do all these tests meet the test guidance as described
  by the SDLC? It's starting to look like test creep."; and on issue 66 (comment 10425), 2026-12-28, to the test
  audit's decision 2, which narrowed this rule from a plant for every new check: "as recommended on all four, start
  the card test trim".
- **A pixel test that compares nothing fails.** Check that the sampled points differ in colour.
- **No wall-clock time in a test** (oocs `AGENTS.md`). Compare content, never dates.
- **The gate,** once at a branch's end, before claiming a unit: `make clean`, then
  `make goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test`, under the gate
  script (below, "How work is run"). It is what builders have run since W2 (issues 11 to 13), with `refshots` from
  W5's second pull request (issue 14: the plan the owner accepted, "plus `make refshots`") and `refframes` from
  W6's first (issue 15: the owner's decision 4 on its plan, "as recommended on all nine"). `make clean test` alone is
  not the gate: since W4 the demos' check fails without `make goldens`' output
  ([docs/BUILD.md](docs/BUILD.md#the-test)).
  - **Its whole time:** 5 min 33 s on a gate host when the reference cache hits, and 18 min 35 s when it misses and
    makes the reference's four runs (782 s of it), both on one host for the cache's pull request (issue 70,
    2026-12-28). Before the cache: 18 min 35 s for the card test trim's pull request (issue 66, 2026-12-28),
    with `make test`'s cast test at 64 random views and the in-view compares in the timed views only (20 min 45 s
    before it, with 250 views, the data-bank pull request; the cast test 171 s of the card's time, against 487 s).
    That is the run's own clock, from `date` at the start and the end of the command in the host's container: the
    `time start` and `time end` lines that the command in "How it is sent" (below) prints into LOG. So the copy to
    the host and the wait for a free one are not in it. W5's first pull request took 15 min 33 s by the clock outside
    the run (issue 14), before W6's frames and cast tests. **Its budget is 25 minutes** (the owner, 2026-12-27, issue
    15): a pull request whose tests would take the gate past it stops for the owner.
  - `make clean` removes `build/`, but not the reference cache (issue 70;
    [reference/README.md](reference/README.md#the-cache)): the reference's four runs are taken from
    `~/.cache/wolf-ref` when a run's key, the whole of what the run is given, is unchanged, and are made again, and
    stored, when it isn't. Each run's `refcache:` line in LOG says which: `refcache: build/<run> cached KEY` or `ran
    KEY`. Every check against `reference/`'s SHA-256s runs either way. `REFCACHE=off` makes them again: the gate at
    each milestone, and the pull request that closes issue 52, run with it ("How it is sent", below, has the form),
    and their reports say so.
- **Before the gate, which targets a changed path needs** (the Makefile's prerequisites; issue 8 promised this map):
  - `reference/` (but `README.md`), `tools/ref/goldens.sh`, `inside.sh` and `refkey.sh`, `tools/data.md5`:
    `goldens golddump refshots refframes`, then `hosttest oocheck test`: they compare with the runs, and both builds
    compile `reference/`'s checksums. `refkey.sh` also `hostunit`.
    Nothing else makes the reference's runs again: they are built from the tree `reference/REF` names, never from
    the working tree, and each such change is a new key, so a miss of the cache.
  - `wolf3d/WOLFSRC/` (id's files): `hosttest oocheck enumcheck audit16 test`.
  - `src/port/`: `hosttest oocheck test`; `enumcheck` too for `borland.h`.
  - `src/host/`: `hosttest test`. `src/oo2/`: `oocheck test`.
  - `test/host/`, `tools/mkatan.py`, `tools/mktables.c`, `tools/mkrndtable.py`: `hostunit`.
  - `test/*.test`, the card's compare tools (`tools/cardcheck.py`, `sumcheck.py`, `levelcheck.py`, `democheck.py`),
    `tools/mkvgaexp.py`, `tools/wl6data.py`: `test`. `tools/oo2link.py`: `hostunit test` (its `--fartext` has host
    tests, `test/host/oo2linktest.py`). `tools/omfdata.py` (the palette both builds compile, and SIGNON.BIN): `hosttest
    oocheck test`. The screens' tests (`test/screens.test`, `menu.test`, `help.test`): `refshots hosttest test`;
    `tools/screencheck.py`: `hosttest test`; `tools/framecheck.py`: `hosttest`.
  - `tools/host16.py`: `hosttest enumcheck audit16 test`. `tools/audit16*`: `audit16`. `tools/oocheck*`: `oocheck`.
    `tools/enumcheck.py`: `enumcheck`. `tools/ref/golddiff.py`, `tools/ref/tables.py`: `hosttest`.
  - `Makefile`, or a new SDK: the gate. Documents only: nothing.
  - `hosttest` runs `hostunit` first; `hostunit`, `hosttest` and `test` need `build/goldens/` and `hosttest`
    `build/golddump/`, `build/refshots/` and `build/refframes/`, and fail if they are missing or older than their
    inputs.
- **Long card runs are done by hand, at milestones,** and `make test` keeps the short case (E1M1 at load and a tic,
  demo 0, and the cast test's first 64 random views and its push-wall and door views): every map (`-oolevel all` in
  `test/level.test`), all four demos (`-oodemos 4` in `test/demos.test`) and all 1,000 of the cast test's random
  views (`-oocasttest 1000` in `test/cast.test`), each a small change to the test file that is not committed, with its
  result reported on the milestone ([docs/BUILD.md](docs/BUILD.md#the-test) says how). The owner, 2026-12-24, on
  issue 12, to the builder's recommendation to keep E1M1 in `make test` and run every map by hand at milestones: "as
  recommended". And on issue 13, to W4's plan, whose decision 4 is the same for the demos: "as recommended, start
  W4". And on issue 15, 2026-12-26, to review F3 on W6's second pull request: "as recommended, add the fixed push-wall
  views". And on issue 66, 2026-12-28, to the test audit's decision 1, which took the random views from 250 to 64:
  "as recommended on all four, start the card test trim".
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
harvest.last: setup to W4 (2026-12-25, issue 47)
setup.accepted: 2026-12-25
<!-- sdlc:end -->

- **The coordinator only coordinates; builders build,** as in DOOM and oocs: `claude-coord` plans, briefs and
  checks the builders and talks to the owner; a unit's code, tests and docs are built by a builder
  (`claude-builder`); reviews are done by read-only reviewers.
- **The gate and the long card runs go to a quiet host,** through the fleet's gate tool,
  `~/.config/sdlc/tools/gate.sh --host any` (its `README.md`, beside it: "Running a gate on a host"), not under the
  shared machine's lock. `--host any` queues on every host and takes the first to free. A host is named (`--host
  NAME`) only for a timed series, which must stay on one machine, and the pull request then says so (the gate
  tool's change of 2026-12-27, its `README.md`). The tool is installed on every machine (it was oocs's
  `tools/gate.sh`; the arguments and the lock are the same), so no clone of oocs is needed to run a gate. On W2's
  third pull request "the two plant runs and the gate each waited 30 to 90 minutes for it" (the builder, issue 11,
  2026-12-24). The hosts are the environment sheet's; none is named here.
  - A host run copies the worktree and what `--sync` names, and runs in a container with the host's Docker. So it
    needs the SDK for the host's CPU and the game data, both outside the worktree (`private` is a link), and
    Docker for the reference's runs and the audit. The data is as private there as here.
  - **How it is sent,** from the worktree: `--host` runs only from the project's git worktree, and refuses from
    any other folder before it connects. This form ran W6's `CalcHeight` gate (issue 15, 2026-12-27).
    ```
    SDK=<the pinned SDK built for x86_64, installed as docs/BUILD.md says>
    ~/.config/sdlc/tools/gate.sh --host any --sync $SDK --sync <the target of the worktree's private link> LOG \
        sh -c "echo time start \$(date -u +%T) && export OO2SDK=$SDK && make clean &&
            make goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test;
            e=\$?; echo time end \$(date -u +%T); exit \$e"
    ```
    - **At a milestone** (and in the pull request that closes issue 52), the reference's runs are made again, not
      taken from the cache: the same command, with `REFCACHE=off` exported beside `OO2SDK`, so that every make in it
      sees it (issue 70, review R5):
      ```
          sh -c "echo time start \$(date -u +%T) && export OO2SDK=$SDK REFCACHE=off && make clean &&
              make goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test;
              e=\$?; echo time end \$(date -u +%T); exit \$e"
      ```
      Its LOG must show `ran` on all four `refcache:` lines: `grep -c 'refcache: .* ran ' LOG` gives 4. A `cached`
      line there means the milestone's gate did not make the runs.
    - **LOG** comes back here and ends with `exit N`; its `gate.sh: on ...` line says which host ran it. **`exit 2`
      from the tool means the run did not run** (no host freed within the wait, or a copy failed), not that a test
      failed: read LOG's last lines, and send it again. make's own failure is status 2 as well, so tell them apart
      by LOG: a run that ran has the `gate.sh: on ...` line and make's output. A wait ends after 30 minutes unless
      `--wait S` sets another limit, and LOG then names who holds the hosts. `--max-time S` stops a run that hangs,
      with `exit 124`.
    - **What is synced:** the tool copies the worktree and its repository's `.git` itself. The worktree's `private`
      link is copied as a link, so `--sync` its target. The hosts are x86_64, so `--sync` the pinned SDK built for
      that. `OO2SDK` is set in the command: nothing else of this environment goes to the host.
    - **The host keeps its own `build/`:** it is never copied, so `make clean` is in the command, and the host's card
      stays there. The card for `images/` is made here with `make card`, at the same commit.
    - **The host keeps its reference cache** in `~/.cache/wolf-ref` under the tool's root folder, which the tool
      keeps between runs and never copies over. Never `--sync` it. Each host has its own, so the first gate on each
      host after the reference's inputs change makes the runs. A timed pair that must hit names its host.
    - **The reference's image** is built on the host from `reference/Dockerfile` the first time, which fails when the
      gcc-ia16 PPA no longer carries a pinned package (issue 14). Until issue 52 is done, the built image is copied to
      the host (`docker save | ssh … docker load`), and the reference's scripts then use it instead of building
      (W5's first pull request, issue 14).
- **Where it stands** (`milestone.current`): the milestones are **Software baseline** (W5 to W11 to go), then
  Requirements (P1, P2) and One Off Wolfenstein 1.0 (X1, X3 to X6). Move the setting, and harvest (the skill's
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
  `make check` and `make gate` by category; there is no `.sdlc/campaign.json`.
