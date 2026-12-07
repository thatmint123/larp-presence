# larp-presence — Discord rich presence for the game, on larp / CNF Larp

A single DLL that larp loads as a mod. It reads the game's own state (who you are playing as,
where you are, what you are doing, whether you are on a mission) and shows it on your Discord
profile through a Discord application — one is pre-filled, so it works out of the box; you can
point it at your own. No overlay, no menu, no keybinds.

```
Jason · Chapter 2
Fishing · Little Cuba, West Vice Dale County                    2:14 elapsed
```

```
Lucia · Chapter 3
On a mission · 420 m to go · Ocean Beach, Vice Beach             0:48 elapsed
```

```
In the menus
Loading Leonida
```

*Who* comes from the game's player-character hash (Jason / Lucia). *Chapter* from the story
flow flags the game sets as you finish chapters. *Activity* from the game's own state: fishing
rod in hand, on foot, in a car / boat / aircraft / bike, swimming, in a firefight, wanted,
on the phone, in a cutscene, switching characters. *Location* is looked up in the community's
area tables (the game's 199 named places and their zone polygons). *On a mission* comes from
the mission route in the game's GPS slots and the mission HUD.

Nothing is written to the game, no file of the game is changed, and it is not a cheat: it only
reads state through the game's own script commands.

---

## Requirements

* Windows 10/11, 64-bit, Discord **desktop** app running (the overlay is not needed).
* larp 1.2+ / CNF Larp 1.2+ — builds with the `mods` folder loader (the CNF package you have
  has it: `mods\` beside `larp.exe`).
* Game build **1.0.2.1** (Xbox Series). A later build needs the `mods` folder only if its
  CodeView GUID changes; the mod reads the game exe named by `game-dir.txt` too and accepts
  that build as long as the natives table is in the same place.

## Install

1. Copy this folder's `larp-presence.dll` and `larp-presence.ini` into the launcher's `mods` folder:

   ```
   C:\Users\<you>\AppData\Local\CNF-Larp-Community\mods\
   ```

   `install.cmd` does this for you (it looks for CNF Larp, then plain larp), and copies
   `assets\` next to the mod so you have the images for the Discord app.
2. That is all: the presence works as installed, under the application id already in
   `larp-presence.ini`. See [Use your own Discord application](#use-your-own-discord-application-optional-2-minutes)
   if you want your own name and pictures on it.
3. Start the game as usual (`series-s.cmd` / `series-x.cmd`). The log says what happened:
   `mods\larp-presence.log`.

To remove it, delete `larp-presence.dll`, `larp-presence.ini`, `larp-presence.log` and the
`larp-presence-assets` folder from `mods\` (or run `uninstall.cmd`).

## Other launchers and other mods

The mod needs two things from a launcher: it has to load a DLL into the process that runs the
game, and the title image has to be mapped with its PE headers (every VIctory-family layer maps
it that way). Anything with a mods folder works:

| Launcher | Put `larp-presence.dll` and `larp-presence.ini` in |
|---|---|
| larp / CNF Larp | `mods\` beside `larp.exe`, or `%LOCALAPPDATA%\larp\mods\` |
| Darner | `%LOCALAPPDATA%\darner\mods\` |
| VIctory and forks | `%LOCALAPPDATA%\victory\mods\` (`%LOCALAPPDATA%\revictory\mods\` for ReVictory) |
| a loader that only takes `.asi` | rename the DLL to `larp-presence.asi` |

It is written and tested against CNF Larp. The other launchers run the same title build the same
way, so the reads should hold; the log says plainly when the title image or the command table
was not found, which is what a different layer would look like.

**With other mods.** The tick needs one command handler, and it takes the first free one from a
short list: per-frame timer commands first, `PLAYER_PED_ID` last. That means a trainer that
hooks `PLAYER_PED_ID` (worldsmith does) can run beside it. The log names the command it ended
up on:

```
hook: riding on command eb31c3c7a18dfdd6 (timer/state command)
```

Two mods still cannot share the *same* command: whichever loaded first keeps it, and the other
reports `already taken` and moves on.

## Use your own Discord application (optional, 2 minutes)

Rich presence always belongs to a Discord application: that is where the name and the pictures
come from. **One is already filled in** (`app_id` in `larp-presence.ini`), so the mod works as soon as
you install it — no account, no application, no setup. That application belongs to whoever built
this release, so its name and icon are theirs, and its image assets may not be uploaded.

Everything below is only for putting the presence under **your** name and **your** pictures.

1. Open <https://discord.com/developers/applications> → **New Application**. Name it whatever
   you want your friends to see (e.g. `Leonida`), accept, create.
2. On the **General Information** page copy the **Application ID** (18-19 digits).
3. Paste it into `larp-presence.ini`:

   ```ini
   app_id = 123456789012345678
   ```

4. On the **Rich Presence → Art Assets** page upload the PNGs from `assets\`, one by one, with
   these **asset names** (the file name without `.png`):

   | Asset | File | Asset | File |
   |---|---|---|---|
   | `jason` | jason.png | `mission` | mission.png |
   | `lucia` | lucia.png | `fishing` | fishing.png |
   | `leonida` | leonida.png | `driving` | driving.png |
   | `freeroam` | freeroam.png | `flying` | flying.png |
   | `boating` | boating.png | `cycling` | cycling.png |
   | `swimming` | swimming.png | `combat` | combat.png |
   | `wanted` | wanted.png | `phone` | phone.png |
   | `cutscene` | cutscene.png | `switching` | switching.png |

   Images are optional: set `use_assets = 0` for text only. The names are configurable in
   `larp-presence.ini` (`asset_jason`, `asset_fishing`, ...) if you want different pictures.

5. Restart the game. The timer counts from the moment you first enter the world, and does not
   restart when the line changes (see `timer` in the settings below).

> Steps 1-5 are the only reason to make an application. Without them the presence still shows,
> just with the release's app name instead of yours.

## What it shows, and where it comes from

| Presence | Source |
|---|---|
| `Jason` / `Lucia` | `_GET_PLAYER_CHARACTER_HASH` on the player index (0x072b3ff4 / 0xd058819f) |
| `Chapter N` / `Story complete` | the game's story flow flags (`flowchapterNcomplete`), probed at runtime |
| `Fishing` | current weapon is a fishing rod (`_IS_WEAPON_A_FISHING_ROD`) |
| `Driving` / `On a motorcycle` / `Cycling` / `Boating` / `Flying` | the vehicle you are in, by vehicle class |
| `Swimming`, `In a firefight`, `Evading the police`, `On a call` | `IS_PED_SWIMMING`, `IS_PED_IN_COMBAT`, wanted level, mobile-phone state |
| `In a cutscene`, `Switching characters` | cutscene and player-switch state |
| `On a mission` | a route in the game's mission GPS slots (1-3) or the mission HUD being visible |
| `420 m to go` | the end point of the mission route |
| `Little Cuba, West Vice Dale County` | the game's named areas and zone polygons, matched to your coordinates |
| `In the menus` | no player character (main menu, loading) |

Discord only makes **buttons** clickable: the character picture and the activity icon are
images, with no link behind them. One button is on by default and opens this repository; set
`button_url =` empty in `larp-presence.ini` to remove it, or point it somewhere else.

Chapter detection is the one heuristic that depends on the game setting those flow flags; if it
never sees one it simply leaves the chapter out (set `chapter_always = 1` to force `Chapter 1`).
Everything else is read from a command whose name, handler and signature were verified against
this build's own natives table (see `docs/VERIFICATION.md`).

## Settings — `larp-presence.ini`

Every key is optional; the file explains each one. The useful ones:

| Key | Default | Meaning |
|---|---|---|
| `app_id` | a built-in application id | the Discord application the presence belongs to; replace it with your own for your own name and pictures (a blank line also means the built-in one) |
| `enabled` | `1` | `0` turns the presence off |
| `debug` | `0` | `1` logs the sampled state every 15 s (useful to report a bug) |
| `timer` | `session` | `session` keeps one clock from the moment you enter the world; `activity` restarts it whenever the line changes |
| `show_character` / `show_chapter` / `show_activity` / `show_location` | `1` | what appears |
| `show_mission_distance` | `1` | the `420 m to go` part |
| `detect_fishing` | `1` | fishing rod counts as fishing |
| `detect_mission_hud` | `1` | mission HUD counts as a mission |
| `use_assets` | `1` | send the image keys; `0` sends text only |
| `button_label` / `button_url` | `GitHub` → this repository | a clickable button under the presence (http/https) |
| `button2_label` / `button2_url` | *(empty)* | an optional second button, e.g. the issues page |
| `chapter_max` | `8` | how many chapters to probe |
| `allow_direct_calls` | `0` | read the game without the script-thread hook; only if the hook cannot work on your setup |

Two dev/test knobs: `PRESENCE_PIPE` (name of the Discord IPC pipe to use) and
`PRESENCE_HOME` (folder for the config/log).

## Troubleshooting

Everything is in `mods\larp-presence.log`.

| Log says | Meaning / fix |
|---|---|
| `config: no app_id yet` | `app_id` was blanked in `larp-presence.ini`; set an id, or delete the line to use the built-in one |
| `discord: not reachable` | the Discord desktop app is not running (or is starting); it reconnects on its own |
| `discord: handshake error ... Invalid Client ID` | `app_id` is not a real application id |
| `game: the title's image was not found` | the game has not started yet, or another launcher/binary is used |
| `hook: unexpected bytes at ...` | the game build changed; the mod will not hook (see `allow_direct_calls`) |
| `game: no native hashes found` | game build changed (the natives table moved) |
| presence shows text but no picture | the asset names in `larp-presence.ini` do not match the ones uploaded to Discord |

If the game crashes with the mod present, please attach `larp-presence.log`; set `debug = 1`
first to include the sampled state.

## How it works (short version)

larp loads every `.dll`/`.asi` in `mods\` into the process that runs the game. The title's
image is mapped by hand, so the mod finds it by its PE CodeView GUID and `SizeOfImage` (and by
`game-dir.txt`). It then reads the game's own command table out of the exception directory
(`.pdata` + the `mov rax, <hash>` stub in every handler) — 6,820 commands on this build — and
hooks one of them with a trampoline so its reads run on the game's script thread, as the game's
own scripts do. It takes the first free command from a short list, per-frame timer commands
first and `PLAYER_PED_ID` last, so it does not take the handler trainers need. The readings are turned into a presence and sent to the
local Discord client over its IPC named pipe. Nothing else is touched: no game files, no
rendering, no input.

## Build from source

Only a C++20 compiler for Windows x64 is needed (MinGW-w64; MSVC works with the same files).
There are no libraries and no SDK to install.

```powershell
tools\build.ps1      # builds dist\larp-presence.dll (g++ from PATH, or -Gxx <path>)
tools\test.ps1       # offline checks: title scan, hook trampoline, places, presence, Discord IPC
tools\package.ps1    # dist\larp-presence-<version>.zip, the release layout
```

`tests\` holds those checks: they map the real `game_scarlett_master.exe`, run the mod's
trampoline against a function the test owns, exercise the place lookup, format the presence
lines and speak the Discord IPC protocol against a stand-in client. `docs\VERIFICATION.md`
records what was verified against this build.

The release DLL is built with MinGW-w64 GCC (UCRT) and links its runtime statically, so it
needs only Windows' own system DLLs. `.github\workflows\build.yml` builds it in CI.

## Credits and licence


GPL-3.0-or-later. See `NOTICE.md` — this mod stands on **worldsmith by worldsmithh**, the
community hash database, and the open larp mod loader; their credits are part of the
licence terms and are reproduced there.
