# Reference material

Where the ground truth lives; the facts themselves are in [format.md](format.md) and the code. None of these
are dependencies: clone the ones you need beside this repo.

## Format, in precedence order

When these disagree, the one higher in the list wins.

| Source | Where | Authority for |
|---|---|---|
| **TmfLib** | the NuGet package `TmfLib` (see below); `github.com/dlamkins/TmfLib` is 2.x | **Parsing.** Blish HUD's pack reader and writer, cloned separately from Pathing |
| **Pathing** | `github.com/blish-hud/Pathing` | What attributes *do*: defaults, rendering, filtering, behaviors |
| **gw2pathing.com** | `https://gw2pathing.com/docs/marker-dev/attributes/<name>` | The user-facing attribute reference, with value ranges the source does not give |
| **TaimiHUD** | `codeberg.org/TaimiHUD/TaimiHUD` | Partial; only where the above are silent |

**TmfLib 3 has no public source.** Pathing 2.0 (on Pathing's `main`, not yet what Blish HUD's module list
serves) is built on `3.0.0-preview.1`, which `Pathing/packages.config` pins. The `tmflib-3` branch its
`.nuspec` names was never pushed, and the GitHub repository stops at 2.x, which is what Pathing 1.x runs. Read
3.x from the package itself, which is a DLL and its XML docs:

```bash
curl -sSL -o tmp/tmflib3/tmflib.nupkg https://api.nuget.org/v3-flatcontainer/tmflib/<version>/tmflib.<version>.nupkg
# unzip it, then disassemble with the Windows SDK's ildasm (no decompiler needed):
"C:/Program Files (x86)/Microsoft SDKs/Windows/v10.0A/bin/NETFX 4.8 Tools/ildasm.exe" \
  lib/netstandard2.0/TmfLib.dll /out=tmflib.il /linenum /nobar
```

`https://api.nuget.org/v3-flatcontainer/tmflib/index.json` lists the versions. In 3.x, `Loading.XmlPackReader`
and `Xml.TacoXmlReader` read, `Content.PackPath.Normalize` resolves paths, `Model.CategoryIndex` and
`CategoryNames` name categories, `Writing.PackWriter` writes the optimized form (still `_markerCategories.xml`
plus a `map<id>.xml` per map), and `PackSet` merges packs.

Useful files in 2.x:

- `TmfLib/Reader/` — `PackReader`, `TrlFileReader`; `TmfLib/NanoXml/` — the lenient parser;
  `TmfLib/Content/AsyncSafeZipArchive.cs` — path normalization; `TmfLib/Prototype/AttributeCollection.cs` —
  explicit vs aggregated attributes
- `Pathing/State/UserResources/Population/` — defaults, traced to GW2TacO
- `Pathing/Entity/Standard{Marker,Trail}*.cs` — rendering per attribute; `Standard*[attr].cs` names the
  attribute each implements
- `Pathing/ref/hlsl/` — `marker.hlsl`, `trail.hlsl`

## Pathing's behaviour beyond rendering

| What | Where in `Pathing/` |
|---|---|
| The Lua environment and its sandbox | `Scripting/PathingGlobal.cs`, `Scripting/ScriptEngine.cs`, `Scripting/Lib/Std/LuaLibraryOS.cs` |
| The Lua API | `Scripting/Lib/*.cs`, `Scripting/Extensions/*ScriptExtensions.cs` |
| Script resets, pack merging, per-map loading | `PackInitiator.cs` (`LoadMapFromEachPack`, `IndexPacks`), `Scripting/ScriptEngine.cs` (`LoadMapScript`); 1.x merged in `SharedPackCollection.cs` |
| Behaviors | `Behavior/StandardPathableBehavior.cs`, `Behavior/Filter/`, `Behavior/Modifier/` |
| Persisted state | `State/KvStates.cs`, `State/BehaviorStates.cs`, `State/CategoryStates.cs` |
| Opacity, size and fade | `Entity/StandardMarker.World.cs` (`GetOpacity`), `Entity/StandardTrail.World.cs` |
| Minimap and full map | `Entity/MapProjection.cs`, `Entity/Standard{Marker,Trail}.MiniMap.cs`, `UI/Controls/FlatMap.cs`, `State/MapStates.cs`, `ref/fallback/mapDetails.json` |
| Settings | `ModuleSettings.cs` |
| The pack catalog | `MarkerPackRepo/`, `Utility/PackHandlingUtil.cs`, `UI/Views/PackRepoView.cs`, `UI/Controls/MarkerPackHero.cs` |

What else defines the API scripts are written against:

| What | Where | Read for |
|---|---|---|
| **Blish HUD** | `github.com/blish-hud/Blish-HUD` — `Blish HUD/GameServices/Gw2MumbleService.cs`, `Gw2Mumble/` | every `Mumble.*` member: scripts get Blish HUD's service, so its names, units and types are the API, not MumbleLink's. `GraphicsService.cs` (`GetScaleRatio`) for the 0.897 Pathing's map corrects by |
| **NeoLua** | `github.com/neolithos/neolua` | how a .NET object behaves in Lua: call styles, conversions, `Int32`/`Float` arithmetic. Pathing ships the 1.3.20-beta.1 package (its `packages.config`), which has no tag; the repository's default branch already fixes some of its bugs (`select`, #198). **What NeoLua does is settled by running it**: `scripts/neolua_oracle` runs that package, and wins over reading the source ([testing.md](testing.md#the-neolua-oracle)) |
| **Gw2Sharp** | `github.com/Archomeda/Gw2Sharp` — `Gw2Sharp/Models/` | the enum names `Mumble.*` returns as strings, and their numbers |
| **Cronos** | `github.com/HangfireIO/Cronos` — `src/Cronos/CronExpression.cs` | the `schedule` filter's cron expressions |
| **MonoGame 3.8.0.1641** | `github.com/MonoGame/MonoGame` — `Vector3.cs`, `Color.cs`, `GameTime.cs` | the value types scripts hold |
| **GW2 API maps** | `https://api.guildwars2.com/v2/maps?ids=all` | `map_rect` (inches, y up) and `continent_rect` (y down) |

Pathing's Lua API has no documentation (`gw2pathing.com/docs/` is 404); the source is the reference.

## Other

| What | Where |
|---|---|
| Nexus | `github.com/RaidcoreGG/Nexus` — the loader's source, for what Nexus does with what we hand it. **Read the `stable` branch**: it is what players run, and the default branch is a rewrite that loads, unloads and logs differently. Check a claim against `Nexus.log`'s wording before trusting the branch it came from |
| GoodRender | `github.com/HasKha/gw2-good-render` — `include/good_render.h` is the contract; `README.md` and `docs/how_it_works.md` for how a subscriber should behave |
| RTAPI | `github.com/gwdevcommunity/GW2-RealTime-API-Releases` — `RTAPI.hpp` is the contract, `README.md` for unloading and timing. Closed source, and silent on units: `github.com/RaidcoreGG/GW2-RangeIndicators`, by the same author, is where its camera is read as MumbleLink's |
| A hand-authored pack | `github.com/HasKha/gw2-markers` — `scripts/trltools.py` corroborates the TRL layout, `scripts/shared.py` specs the shape tools |
| GW2TacO | `github.com/BoyC/GW2TacO`, `gw2tactical.h` — where the defaults trace back to |

Fetched dependencies land in `build/_deps/<name>-src/` after a configure.
