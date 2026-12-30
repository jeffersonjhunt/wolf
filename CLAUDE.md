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
- **The gate,** once at a branch's end, before claiming a unit: `sh tools/rungate.sh`, which is `make clean`, then
  `make goldens golddump refshots refframes host hostunit hosttest oocheck enumcheck audit16 test`, as a run on the
  fleet's Actions runner (below, "How work is run"). It is what builders have run since W2 (issues 11 to 13), with
  `refshots` from W5's second pull request (issue 14: the plan the owner accepted, "plus `make refshots`") and
  `refframes` from W6's first (issue 15: the owner's decision 4 on its plan, "as recommended on all nine"). `make
  clean test` alone is not the gate: since W4 the demos' check fails without `make goldens`' output
  ([docs/BUILD.md](docs/BUILD.md#the-test)).
  - **Its whole time on the runner** is to be written here from its first runs (issue 72). A job keeps nothing
    from an earlier run, so every run makes the reference's four runs. The time is the run's own clock: the `time
    start` and `time end` lines `tools/rungate.sh` prints, so the wait for a build host and the image's build are
    not in it. **Its budget is 25 minutes** (the owner, 2026-12-27, issue 15): a pull request whose tests would
    take the gate past it stops for the owner.
  - **Earlier times do not compare:** they were taken through the fleet's gate tool, in another image, with the
    reference in a container of its earlier machine. For the record: 18 min 35 s when the reference's four runs were made (782 s
    of it) and 5 min 33 s when they came from the reference cache, both on one host (issue 70, 2026-12-28); 18 min
    35 s for the card test trim (issue 66, 2026-12-28), with `make test`'s cast test at 64 random views (20 min 45 s
    before it, with 250 views; the cast test 171 s of the card's time, against 487 s); 15 min 33 s for W5's first
    pull request, by the clock outside the run (issue 14).
  - **The reference cache is a desk's** (issue 70; [reference/README.md](reference/README.md#the-cache)): there the
    reference's four runs are taken from `~/.cache/wolf-ref` when a run's key, the whole of what the run is given,
    is unchanged, and `make clean` leaves it. Each run's `refcache:` line says which: `refcache: build/<run> cached
    KEY` or `ran KEY`. On the runner all four say `ran`, every run, so a milestone's gate needs nothing more there;
    at a desk `REFCACHE=off` makes them again. Every check against `reference/`'s SHA-256s runs either way.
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
  - `make demoview` is no target of the gate's: it is a by-hand run (above, "Other view sizes").
  - `test/*.test`, the card's compare tools (`tools/cardcheck.py`, `sumcheck.py`, `levelcheck.py`, `democheck.py`),
    `tools/mkvgaexp.py`, `tools/wl6data.py`: `test`. `tools/oo2link.py`: `hostunit test` (its `--fartext` has host
    tests, `test/host/oo2linktest.py`). `tools/omfdata.py` (the palette both builds compile, and SIGNON.BIN): `hosttest
    oocheck test`. The screens' tests (`test/screens.test`, `menu.test`, `help.test`): `refshots hosttest test`;
    `tools/screencheck.py`: `hosttest test`; `tools/framecheck.py`: `hosttest`.
  - `tools/host16.py`: `hosttest enumcheck audit16 test`. `tools/audit16*`: `audit16`. `tools/oocheck*`: `oocheck`.
    `tools/enumcheck.py`: `enumcheck`. `tools/ref/golddiff.py`, `tools/ref/tables.py`: `hosttest`.
  - `reference/Dockerfile`, `tools/builder/` (the gate's image: the reference's machine, the audit's compiler, the
    SDK, the game data's step), `tools/audit16/Dockerfile`, `tools/rungate.sh`, `.gitea/workflows/gate.yaml`,
    `test/test_gate.py`, `Makefile`, or a new SDK: the gate. Documents only: nothing.
  - **These are the names a run takes:** `forge.py gate start ... --args "hosttest oocheck test"`, or at a desk `sh
    tools/rungate.sh hosttest oocheck test`. Besides the eleven targets there are `reference` (the first four) and
    `all` (every target, the same as no name); any other word stops the run before anything is made.
    `tools/rungate.sh` adds what a name needs of the reference's runs, and says so (below). The map is read at a
    desk, where the branch's history is: a job's clone is one commit.
  - `hosttest` runs `hostunit` first; `hostunit`, `hosttest` and `test` need `build/goldens/` and `hosttest`
    `build/golddump/`, `build/refshots/` and `build/refframes/`, and fail if they are missing or older than their
    inputs. So `tools/rungate.sh` adds `goldens` to a run that names `hostunit` or `test`, and all four to one that
    names `hosttest`: at a desk they come from the reference cache, and in a job they are made (about 13 minutes
    for the four, before this image).
- **Other view sizes are by hand, outside the gate:** `make demoview VIEW="N [S N S ...]"` plays demo 0 with `-ooview`
  on the card and the host and compares them (the goldens only at 15), and prints the card's speed line
  ([docs/BUILD.md](docs/BUILD.md#the-test)); W6's speed report is it at 10, 15 and 20, on one runner. It reads
  what `make test` does (`src/`, `test/demos.test`, `tools/democheck.py`).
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
  symlink. A job on the runner has none either: there the Makefile links `private` to the builder image's copy.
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
skill.min_version: 1.14.0
setup.roles: coordinated
setup.model: DOOM
milestone.current: Software baseline
harvest.last: setup to W4 (2026-12-25, issue 47)
setup.accepted: 2026-12-25
<!-- sdlc:end -->

- **The coordinator only coordinates; builders build,** as in DOOM and oocs: `claude-coord` plans, briefs and
  checks the builders and talks to the owner; a unit's code, tests and docs are built by a builder
  (`claude-builder`); reviews are done by read-only reviewers.
- **The gate and the long card runs are jobs on the fleet's Actions runner,** in this repository's own builder
  image (`tools/builder/Dockerfile`), started with the sdlc skill's `forge.py` (the owner, 2026-12-29, issue 72:
  "start on wolf"; of the whole move, 2026-12-28: "nothing should use gate.sh anymore when we are done";
  [docs/BUILD.md](docs/BUILD.md#on-the-runner)). The hosts, the registry and the logins are settings on the forge;
  none is named here.
  - **The gate of record is such a run,** from the worktree at the commit to gate, pushed:

        forge.py gate start wolf --ref BRANCH --sha "$(git rev-parse HEAD)"                     # the whole gate
        forge.py gate start wolf --ref BRANCH --sha "$(git rev-parse HEAD)" --args "NAME..."    # the names' part
        forge.py gate wait wolf RUN --limit 1500     # 0 passed, 1 ended and did not pass, 4 still going
        forge.py gate show wolf RUN --tail 80        # the run, its steps, the log's last lines

    - **Whoever starts the run names what it tests** ("Before the gate, which targets a changed path needs",
      above). With no `--args` it is the whole gate, from clean: once at a branch's end.
    - **The mark `gate` on the commit is the record;** it says the names. There is no other gate: when the
      runner is out of reach, the gate waits for it. A run that waited out the host's lock ran nothing and left
      no mark: start it again.
    - The log has `time start` and `time end` (the gate's time), each reference run's `refcache: build/<run> ran
      KEY`, and make's own output; `gate: exit N` is the command's status.
  - **A timed run or a long card run** (a milestone's every map, four demos or 1,000 views, `make timing`, `make
    atanref`) is a command of its own: `forge.py gate start wolf ... --cmd "..."`, a try, which leaves no mark. A
    job's clone is the commit, so a test file changed for a long run is changed in the command (`--cmd "sed -i
    's/-oodemos 1/-oodemos 4/' test/demos.test && sh tools/rungate.sh test"`). Timings taken before issue 72 do
    not compare.
  - **A gate shares its build host with one other job** (gate scaffold 4, sdlc 1.14.0, issue 77): its command
    holds the host's lock shared, and each job is capped at 12 cores and 14 GB (`nproc` still says 24; nothing
    here sizes itself by it). So **a figure the host's clock gives is taken on a quiet host:** the whole run with
    `forge.py gate start ... --cmd "..." --quiet-host`, or the one timed step inside a command with
    `/gate/gate-quiet CMD` ([tools/builder/README.md](tools/builder/README.md), "A quiet host for a timed step").
    - **The host's clock** gives the gate's own `time start` and `time end` (its record and its budget above,
      taken on a shared host as every gate is), and any wall-clock time of a host tool, DOSBox-X's or a
      container's run. None is timed today but the gate's own.
    - **The emulators' own clocks need no quiet host:** the card's figures are oo2-test's cycles and the
      machine's `tm_ms`, which a busy host doesn't move (the demos' and the speed lines, the cast test's and the
      CRC test's times, the screens' and the levels' times: runs 161 and 176 of issue 15 agree to 0.01%); and
      `make timing`'s log counts DOSBox-X's timer interrupts at fixed cycles (`reference/dosbox.conf`), not the
      host's time. `make atanref` times nothing. A series of the card's figures may still name its runner
      (`--runner`) to keep the record on one machine, and says so.
  - **The image holds everything a job needs,** and a job has no Docker: it is the reference's machine itself
    (`reference/Dockerfile`'s Debian, gcc-ia16 and DOSBox-X), with the audit's compiler, the host toolchain, the
    SDK for x86_64, id's code as imported and the game data. The reference's runs and the audit are made in place
    there. A tool the gate needs is added to that Dockerfile, by a pull request here; a change to it, to
    `reference/REF`, to `tools/data.md5`, `tools/wl6data.py` or `tools/builder/gate-data.sh` makes a new image,
    built by the next run.
  - **The game data is in that image,** fetched when it is built from where the repository's setting says, and
    checked against `tools/data.md5`; the ia16 toolchain's four package files come the same way, each checked
    against its SHA-256 in the Dockerfile ([reference/README.md](reference/README.md#the-image): their archive no
    longer publishes them, and a desk supplies them in `private/ia16/`). The image stays in the fleet's registry
    and is as private as the data.
  - **A job keeps no file.** What a run prints is in its log; the card for `images/` is made at a desk with `make
    card`, at the same commit.
  - **At a desk** a single target, and `sh tools/rungate.sh`, still run, where the machine has the SDK, the game
    data and Docker (the reference's runs and the audit are then in containers of `reference/Dockerfile` and
    `tools/audit16/Dockerfile`); they are not the gate of record.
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
  the gate is `make clean` and one chain of make's targets, named by target on the runner ("What verify means
  here"), not DOOM's `make check` and `make gate` by category; there is no `.sdlc/campaign.json`.
