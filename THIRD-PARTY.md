# Third-party code and data

| What | From | Licence | Where here |
| --- | --- | --- | --- |
| Wolfenstein 3D source | id Software's release, `github.com/id-Software/wolf3d` | GPL-2.0 ([LICENSE](LICENSE)) | **not imported yet.** At the first unit that needs it (W1), copied unchanged into its own folder with id's licence beside it, then changed in later commits; this row then names the commit taken |
| Wolfenstein 3D game data | the owner's copy | id Software's / ZeniMax's licence; **not redistributable** | never in the repo, nor anything made from it: fetched into `private/` (README, "The game data"). Tests may use it locally |

A tool taken in later (for example an OPL emulator on the host to render the AdLib music at build time, used only
at build time and not linked into the game) is listed here when it is taken in.
