# How this was checked

Everything here was checked against the real `game_scarlett_master.exe` and the real Discord
desktop client on the build machine; the parts that need the game running are listed as not
exercised at the end.

## 1. The title image is recognised

`tests/scan_test.cpp` maps the game exe the way larp maps it
(`LoadLibraryExW(..., LOAD_LIBRARY_AS_IMAGE_RESOURCE)`) and runs the same code path as the mod:

```
image   base 0x..., size 0xb06d000, .text rva 0x1000 size 0x5f3f966
```

* `SizeOfImage` = `0xb06d000` and the CodeView GUID `2a6912ba-eb4f-427f-4c4c-44205044422e`, age 1,
  match the build the mod accepts, and match the build in larp's `game-dir.txt` (read from disk).
* The prologue of the handler the hook patches is exactly the expected
  `56 57 53 48 83 ec 30 83` — the same bytes worldsmith checks before installing its hook.

## 2. The command (natives) table is complete

The mod's `.pdata` scan found **6,820** hash → handler entries. Community loaders that bind by
64-bit id report 6,820 (`vicehook`), and the hash database lists 6,831 names for this build
(11 are aliases that do not get their own stub). All commands used by the mod are present.

## 3. The command names and signatures are right

The handler address each hash resolves to was compared with two independent databases that
publish handler RVAs for this build. They agree, for every command the mod calls:

| Command | Hash (this build) | Handler RVA | Signature checked |
|---|---|---|---|
| `PLAYER_PED_ID` | `0x6471f11ff69d8a77` | `0x4504480` | `>e` |
| `GET_PLAYER_INDEX` | `0x26a8372bb81c7a4f` | `0x4501320` | `>i` |
| `GET_ENTITY_COORDS` | `0x6c660bb25792a0f9` | `0x3c09d00` | `ebb>w` (x, y packed, z in ret[1]) |
| `GET_ENTITY_SPEED` | `0x5acc207e04945aef` | `0x3c0a900` | `e>f` |
| `GET_VEHICLE_PED_IS_USING` | `0xe5d157829f6b52fe` | `0x4bf5050` | `eq>e` |
| `GET_VEHICLE_CLASS` | `0xb9a1d69f41f0839e` | `0x4a862e0` | `e>i` |
| `GET_CURRENT_PED_WEAPON` | `0x465fe2abc5781bb4` | `0x4a82950` | `eIbib>b` (6 slots) |
| `_IS_WEAPON_A_FISHING_ROD` | `0x1bbef7cf5a536b85` | `0x4a8add0` | `i>b` |
| `IS_PED_ARMED` | `0xf5c1568e3496f097` | `0x4a89230` | `ei>b` |
| `IS_PED_IN_COMBAT` | `0x9959d871b7a60e03` | `0x3cd46a0` | `ee>b` |
| `IS_PED_SWIMMING` | `0xed6a4b3d621cd89c` | `0x4bd1ab0` | `e>b` |
| `_IS_PED_MOBILE_PHONE_ACTIVE` | `0x7030af245d52aa90` | `0x4c18200` | `ei>` |
| `IS_CUTSCENE_PLAYING` | `0x5729033625eda6f2` | `0x4bf56c0` | `>` |
| `IS_PLAYER_SWITCH_IN_PROGRESS` | `0xad6886e212df34e0` | `0x445fe00` | `>b` |
| `GET_PLAYER_WANTED_LEVEL` | `0xf6740262543acd06` | `0x3e885a0` | `e>i` |
| `_GET_PLAYER_CHARACTER_HASH` | `0x6bb683fc651cce47` | `0x4500a90` | `i>i` |
| `_HAS_ROUTE_IN_GPS_SLOT` | `0xa62271c0366ecba9` | `0x3c0d490` | `i>b` |
| `_GET_LAST_END_POINT_OF_ROUTE_IN_GPS_SLOT` | `0x249a764b1f4692db` | `0x3c0b660` | 5 slots |
| `_IS_MISSION_HUD_SECTION_VISIBLE` | `0x606094a750936a9a` | `0x44cc400` | `>b` |
| `FLOW_FLAG` (story flags) | `0xd0d3fdb70a5fee95` | `0x3ccf7c0` | `i>b` |

Sources: the community hash database for the ids, and the community modding SDK's generated
handler/RVA index for the names and signatures (both linked in `NOTICE.md`).

The mod also matches the published native-context ABI: 24 bytes, `{args*, ret*, argc, retc}`,
entity handles as two slots, `Vector3` returns packed into two slots, `Vector3*` out-params
stored 16-byte aligned (the route end point buffer is declared `alignas(16)`).

## 4. The hook trampoline works

`tests/hook_test.cpp` installs the **real** `hook_install_at` on a function the test owns, whose
prologue is the game's (`56 57 53 48 83 ec 30 83`), calls it 1,000 times from a second thread,
and then removes the hook:

```
calls survived: counter=1000 (expected 1000)
tick ran on the game thread: seq=1 valid=0
after the hook is removed: counter=1001 (expected 1001)
hook test ok
```

So the register/xmm save-and-restore, the stack shape, the jump back into the body, and the
restore of the original bytes all hold.

## 5. Discord IPC works against the real client

`tests/discord_test.cpp` with `tools/mock_discord.py`'s C++ twin:

```
op=0 handshake={"v":1,"client_id":"123456789012345678"}
op=1 payload={"cmd":"SET_ACTIVITY","args":{"pid":26008,"activity":{"details":"Jason · Chapter 2",
     "state":"Fishing · Little Cuba, West Vice Dale County","timestamps":{"start":1700000000},
     "assets":{...}}},"nonce":"vp-..."}
op=1 ... (clear)
```

Against the real running Discord desktop client, the handshake with a deliberately fake id got a
real `ERROR` frame back (`{"code":4000,"message":"Invalid Client ID"}`), which shows the framing,
the pipe and the handshake are exactly what the client expects. A valid `app_id` is all that is
needed for the presence to show.

## 6. The place lookup

`tests/area_test.cpp` asks the lookup for every named place's own centre: 178 of 179 answer with
that place (or a place that sits on top of it), and points in the open sea answer with nothing.

## Not exercised here

* **A live game session.** The machine has the game installed, but nothing in this environment
  can play it to a point where the character, a chapter flag, a mission route and a fishing rod
  all appear. The reads are made through commands whose names, handlers and signatures are
  verified above, on the script thread, inside the same process — the same way worldsmith reads
  the game — but the exact values (in particular whether the chapter flow flags are set) should
  be confirmed once in game; `debug = 1` in `larp-presence.ini` writes the sampled state to
  `larp-presence.log`.
* **A game update.** If the build changes, `game_locate` fails on the GUID (fix: add the new
  GUID/SizeOfImage, or rely on `game-dir.txt`), and the natives table may move.
