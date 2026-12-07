# Credits and notices

larp-presence is GPL-3.0-or-later. It is a new, independent mod, but it stands on work by
others, and some of that work carries terms that travel with it. Those terms are reproduced
here and apply to this mod as well.

## worldsmith by worldsmithh — GPL-3.0-or-later, with a section 7(b) additional term

<https://github.com/worldsmithh/WorldSmithTrainerVI>

The method this mod uses to find the game's command (natives) table, identify the mapped
title image by its CodeView GUID, and run its own reads on the game's script thread through a
trampoline hooked on one command handler is taken from worldsmith's public source (its
`locate.rs`, `scriptthread.rs`, `natives.rs` and `vmhook.rs`), together with the calling shapes
of many of the commands it uses. Our `src/game.cpp` and `src/state.cpp` say so in their
headers.

Per worldsmith's NOTICE (GPL-3.0 section 7(b)):

> **worldsmith by worldsmithh and the worldsmith contributors, GPL-3.0-or-later.**
> <https://github.com/worldsmithh/WorldSmithTrainerVI>
> Every copy, port, translation or re-implementation of code, addresses, signatures, methods
> or texts from that project must keep this notice and visibly credit
> **"worldsmith by worldsmithh"** in its documentation and credits.

The credit above is given in this file, in `README.md`, in the DLL's own embedded notice, and
in the source files that use the method.

## Community hash database — MIT

The command ids, names, namespaces and the area/zone tables this mod is built from come from
the community hash database maintained by NotHGM. It is MIT licensed; the notice that has to
travel with it:

```
MIT License

Copyright (c) 2026 NotHGM

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

`data/natives/natives.tsv` gave the command ids and names; `data/traffic/areas.tsv` and
`data/traffic/zones.tsv` are what `src/area_data.cpp` is generated from
(`tools/gen_area_data.py`). The display names in `src/area_data.cpp` are ours (made by the
generator from the internal names), not the database's.

## Community native database and modding SDK — documentation consulted

Two community projects publish the native call ABI and the handler/name/signature index for
this build: the native database by RAGEngineer, and the modding SDK by liam-mcelhaney122. They
were used to check the 24-byte native call context and the argument/return types of the
commands this mod calls (`docs/VERIFICATION.md`). No code was copied; the signatures and
handler RVAs are published facts about the game. Their project names and links are left out of
this repository on purpose; authorship is credited here by name.

## larp / CNF Larp — GPL-3.0-or-later

<https://github.com/gamingwithhomie/larp>

The mod loader (`mods\`, `.dll`/`.asi`, loaded with `LoadLibrary`) and its log are what this
mod plugs into; `apps/larp/src/mods.rs` is the loader this mod targets.

## openrage — MIT

<https://github.com/ragetools/openrage>

Archive and script tooling behind much of the community's native and area research, and one of
the sources of the hash database used above.

## This mod

* Code: GPL-3.0-or-later (see `LICENSE`).
* Image assets in `assets\` are drawn by `tools/gen_assets.py` for this mod (same licence).
* The mod's embedded notice, returned by the `larp_presence_notice` export, repeats the worldsmith
  credit so that a copy of the DLL carries it too.
