# Third-party code and data

| What | From | Licence | Where here |
| --- | --- | --- | --- |
| Wolfenstein 3D source | id Software's release, `github.com/id-Software/wolf3d` at `05167784` | GPL-2.0 ([LICENSE](LICENSE)); see below | `wolf3d/`, imported in W1's first commit: id's tree at that commit, every file unchanged, less seven left out (below). Changed only in later commits |
| Wolfenstein 3D game data | the owner's copy | id Software's / ZeniMax's licence; **not redistributable** | never in the repo, nor anything made from it: fetched into `private/` (README, "The game data"). Tests may use it locally |

**What the import leaves out of id's tree.** Seven files, none of them source the port needs: `DEICE.EXE`,
`INSTALL.BAT`, `WOLFSRC.1` and `WOLFSRC.DAT`, which are the 1995 package's installer and its archive (the source
again, as installed into `WOLFSRC/`); and `WOLFSRC/WOLF3D.EXE`, `WOLFSRC/WOLF.EXE` and `WOLFSRC/SV.EXE`, programs id
built. Everything else is as id released it, including the two OMF objects (`WOLFSRC/OBJ/GAMEPAL.OBJ`,
`WOLFSRC/OBJ/SIGNON.OBJ`), which the reference build turns into data.

**The licence.** The imported tree's own licence text is the 1995 Limited Use Software License Agreement
(`wolf3d/README.rst` and `wolf3d/WOLFSRC/README/LICENSE.DOC`, as released). The port relies on id's relicensing of
the source under the GPL: John Carmack's statement of 2011, "Yes, we relicensed it under the gpl years ago", as
recorded in Debian's copyright file for wolf4sdl
(<https://tracker.debian.org/media/packages/w/wolf4sdl/copyright-20230117-1>), and id's GPL release of the
Wolfenstein 3D iPhone source, which is built on this code
(<https://mirrors.lug.mtu.edu/idgames/idstuff/wolf3d/wolf3d_iphone_v1.1_src.txt>).

A tool taken in later (for example an OPL emulator on the host to render the AdLib music at build time, used only
at build time and not linked into the game) is listed here when it is taken in.
