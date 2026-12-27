# One Off Wolfenstein

A port of id Software's Wolfenstein 3D to the OO-2, built from id's source release (GPL-2.0), under OODOS 2.x. The
OO-2 is a W65C816S at 10.23 MHz with 16 MB of RAM. The port is written in C, with 65816 assembly for the hot loops,
and built with the OO-2 SDK.

**Status:** where the port stands is on the OOCS board, where each unit of [PLAN.md](PLAN.md) has an issue, and in
[CLAUDE.md](CLAUDE.md)'s `milestone.current`. It is not written here.

It is **OOGS's test bed**: it draws, plays sound, reads input and paces its frames through OOGS (repo `oogs`), and
the two progress in tandem. It is also a **real-world test of the OO-2**, as the DOOM port is. It runs in software
first, on what the machine has today. As the video card, the OO-AP and OODOS gain new features, it moves onto each
one and measures what it gained. Wolfenstein 3D is the first game in the OO-AP's plan (ooap `docs/design.md`, "Game
workloads"): the OO-AP casts the rays, the video card draws the scaled columns, and the 65816 keeps the game.

| Where | What |
| --- | --- |
| [spec.md](spec.md) | what the port is, what "done" means, the platform's rules |
| [PLAN.md](PLAN.md) | the work: Phase A the software port, Phase B the requirements, Phase C the move onto new capabilities |
| [docs/requirements.md](docs/requirements.md) | what the cards and the machine could add, and what each would gain |
| [docs/BUILD.md](docs/BUILD.md) | the build: the SDK, `OO2SDK`, the card, the test, and getting the game data |
| [CLAUDE.md](CLAUDE.md) | how to work here (for people and agents) |

The work is tracked as issues in this repository, on the OOCS board.

Builds with the **OO-2 SDK 0.9.0** (OODOS 2.14.1's card, oocc 1.14.0, kit oo2/0.15), and the OOGS it carries.

## The game data

The port plays the `.WL6` data files of the registered game, all six episodes. They are a commercial
game's data, under its own licence. **They are never committed, never put on a card image that is shared, and never
uploaded anywhere public.** Bring your own copy ([docs/BUILD.md](docs/BUILD.md#the-game-data)).

The same applies to anything made from them: converted graphics, sounds, music and maps. Those are built into
`build/` or `private/` and are never committed.

## Licence

id's Wolfenstein 3D source is GPL-2.0 ([LICENSE](LICENSE), as id released it). The port is a derived work, so the
program as a whole is GPL-2.0. See [THIRD-PARTY.md](THIRD-PARTY.md) and [TRADEMARKS.md](TRADEMARKS.md).
