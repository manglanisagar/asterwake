# Asterwake

A Mac-first spaceship prototype inspired by the cabin concept in
`Reference/cabin-visual-target.png`.

The Unreal target, source module and app bundle currently retain the internal
name `OrbitalHabitat`.

## Repository and local assets

Git tracks the source, configuration, conversion scripts, small project-owned
Unreal maps and materials, planetary textures, reference image and current
screenshots. The acquired cabin, Earth, character and animation assets,
tools, caches and built applications stay local.
A fresh clone needs those local asset folders restored before it can run the
acquired cabin scene. See [Local asset setup](Docs/LOCAL_ASSETS.md).

## What you can run now

**[Launch Asterwake](Build/UnrealMac/Shipping/OrbitalHabitat.app)** on the Mac
where the game was packaged. This is the Unreal 5.8 Shipping build. The
app is locally signed and stays out of Git.

Choose **New voyage** to see Earth, the ship and your character on the main
deck. Loading a save opens on your current orbit. Press Space, Enter, Esc
or click to skip a camera sequence. You can turn them off in **Controls**.
Departure, arrival and your first moments outside the airlock each have a
separate camera move. The simulation waits for you during these shots.

Look for the spiral of stars above the round table on the bridge.
The amber diamond marks your current system. Press **E** at the table
to open its chart. Drag to rotate the view. Point at a planet and
scroll in, or click its globe or label. Scroll out to see nearby stars,
then out again for the Milky Way and Andromeda. Right-click steps back.
**Home** resets the camera. You can also use the arrow keys to focus,
**Enter** to select, and **+** and **−** to move between levels.

Try Earth → Luna for a short flight, or Mars → Phobos to visit a Martian
moon. To cross galaxies from Sol, zoom out twice and follow Andromeda →
Sable → Orison. At the closest level, select the body again to review
your route. Only **Engage autopilot** starts the trip. You can pause or
save during the transfer. Loading a transfer brings you straight back to
the forward view at the saved point in the flight.

Watch the planet pass beneath the port bow as the engines accelerate.
Local flights show short streaks of passing dust. Longer jumps add a
luminous wake. The progress bar follows distance, so it moves fastest
at cruise and slows as the ship brakes into orbit.

The chart compresses distances and enlarges the bodies so you can pick
them easily. The positions are staged for navigation. All eight planets
in Sol are reachable, along with Luna, Phobos and Deimos.

[Bridge](Docs/voyage-bridge.png) · [Table projection](Docs/voyage-hologram.png) ·
[Galaxies](Docs/voyage-galaxy.png) · [Local cluster](Docs/voyage-cluster.png) ·
[Sol](Docs/voyage-helm.png) · [Earth and Luna](Docs/voyage-planet.png) ·
[Saturn](Docs/voyage-saturn.png)

![The ship in Earth orbit during the opening sequence](Docs/voyage-reveal.png)

[Earth](Docs/voyage-intro.png) · [Boarding](Docs/voyage-crew.png) ·
[Departure](Docs/voyage-departure.png) · [Earth flyby](Docs/voyage-flyby.png) ·
[Mars approach](Docs/voyage-approach.png) · [Arrival](Docs/voyage-arrival.png) ·
[Airlock](Docs/voyage-airlock.png)

[Title screen](Docs/voyage-title.png) · [Controls](Docs/voyage-controls.png) ·
[Main deck](Docs/voyage-deck.png) · [Mars](Docs/voyage-mars.png) ·
[Route confirmation](Docs/voyage-route.png) · [Flight](Docs/voyage-flight.png) ·
[Spacewalk](Docs/voyage-eva.png)

### Command deck

Approach a marked control panel and press **E**. The galley, medical scanner,
harvester and exchange face the central aisle of their rooms from the far
wall. Stay nearby while the progress bar fills. Walking away cancels the
action. To change decks, use the lift at the back of the bunk room.

```text
                 FREIGHT ─── CREW LIFT ─── MEDICAL
                    │            │            │
ENGINEERING ════════╪════════════╪════════════╪══════ BRIDGE
                    │            │            │
                  DRONES ───── MESS ──── HYDROPONICS
                    │
                 AIRLOCK
```

| Station | What you can do |
| --- | --- |
| Freight | Trade rations, buy fuel or buy fusion cells. |
| Crew | Rest by the bunks. Choose Operations or Private quarters at the lift. Press E inside the cabin to call the lift. |
| Medical | Heal injuries. The scanner needs two minutes to sterilize. |
| Drones | Take a survey contract for 18 credits every 75 seconds. |
| Airlock | At the back of the drone bay, equip a suit and cycle the lock. |
| Mess | Eat a ration to restore 42 nutrition. |
| Hydroponics | Harvest two rations every 95 seconds. |
| Engineering | Patch the hull, refine rations into fuel or cycle the lights. |

[Medical station](Docs/voyage-triage.png) · [Galley](Docs/voyage-galley.png) ·
[Engineering](Docs/voyage-engineering.png)

### Operations deck

```text
              FABRICATION ─── LIFT ─── LABORATORY
                   │           │           │
HANGAR ════════════╪═══════════╪═══════════╪═════ OBSERVATORY
                   │           │           │
              LIFE SUPPORT ── GYM ─── COMMUNICATIONS
```

The shuttle in the hangar brings back one ore per orbit. Unload it at the
side terminal and take it to fabrication for a fusion cell. For a research
contract, use the telescope terminal at the bow, analyze the spectrum in
the laboratory, then transmit it from communications for 42 credits. Finish
the report before leaving orbit. The gym reduces the stamina cost of
running for three minutes at a cost of eight nutrition. Life support equips
your suit and fills its oxygen tank.

[Operations](Docs/voyage-operations.png) · [Hangar](Docs/voyage-hangar.png) · [Laboratory](Docs/voyage-lab.png) ·
[Observatory](Docs/voyage-observatory.png)

### Finding your way

The bow is on the right of the deck map. Colored ticks mark doorways, and
the white chevron shows where you are looking. The map fades after two
seconds at rest. Hold **M** to bring it back with a [room directory](Docs/voyage-directory.png). Health
and stamina stay in the upper left. Running drains stamina. Hunger and fatigue slow recovery. Starvation damages
health, and sleeping costs 15 nutrition. If you run out of money, the grow
racks and survey drones still work. For a spacewalk, start with at least
80% oxygen. Look aft for an amber supply pod. Approach it and press E to
salvage spares once per orbit. Return to the marked airlock or press R to
retract the tether. Oxygen refills aboard the ship.

### Flight costs from Earth

| Destination | Range | Fuel | Cells | Hull wear | Base pay |
| --- | --- | ---: | ---: | ---: | ---: |
| Luna | Local moon | 2 | 0 | 2 | 12 |
| Mars | Interplanetary | 6 | 0 | 5 | 36 |
| Vesper, Eos system | Interstellar | 8 | 1 | 9 | 112 |
| Orison, Andromeda | Intergalactic | 12 | 3 | 15 | 280 |

The flight director recalculates range from your current orbit. Travel
within a planet’s moon system uses the local rate. Eos, Sable, Vesper and
Orison are fictional. The [planetary texture credits](Docs/ASSET_CREDITS.md)
describe the maps used by the table and orbital views.

[Moon](Docs/orbit-luna.png) · [Mars](Docs/orbit-mars.png) ·
[Vesper](Docs/orbit-vesper.png) · [Orison](Docs/orbit-orison.png)

### Unreal controls

Move with WASD and look with the mouse. Hold Shift to sprint at 3.8 m/s
while stamina lasts. Press V to change cameras. E uses the nearby station.
In space, aim with the mouse, use WASD to thrust and Space or left Ctrl
to rise or descend. L toggles
lights, N changes the lighting preset and R returns you to safety.
Press Esc to pause or go back. Click a menu item or use the arrow keys and
Enter. Scroll to move through a menu and right-click to go back.
**Controls** adjusts mouse sensitivity from 5% to 100% in five-point steps.
The default is 35%. This setting and your cinematic preference carry over
between voyages.

Save to one of three local slots while aboard, in transit or on EVA.
The game asks before replacing a slot. Each arrival also updates a separate
autosave. Visit Earth, Luna, Mars, Vesper and Orison for an extra 250 credits. Quit from the menu or with Cmd-Q.

Run `Scripts/package_unreal.sh Development` and then `Scripts/check_voyage.sh` to test the development app.
The decks are built at runtime in `Source/OrbitalHabitat/ShipDeck.cpp`.
Run with `-CheckDeck` for collision sweeps and floor checks. Use
`-CheckVoyage` in a separate test session for crew systems, flight, EVA
and save round trips. That mode isolates test saves from player slots.
The script also checks keyboard navigation and sends synthetic pointer events
through the Slate hit grid for paused menus, rotation, zoom and selection. The deck
checks sweep a character capsule through both decks and verify a clear
approach at each station. The voyage checks include walking away mid-cycle,
the lift, research, fabrication, route cancellation and automatic arrival
at each destination reachable from Earth. They sample all four flight
profiles at 60 Hz to check acceleration, planet clearance and arrival.

### Ship materials

The game loads the three checked-in `Content/Materials/*Panels*.uasset`
files directly. To edit the surfaces on macOS, install Pillow and NumPy
in a Python environment and run `python3 Scripts/author_panels.py`.
It writes color with roughness in the alpha channel and a matching normal
map to `Saved`. Run `Scripts/import_panels_unreal.py` in the Unreal Python
environment to rebuild both textures and their material. Keep the tile order
in sync with `Finish` in `ShipDeck.cpp`.

### Native preview

**NativePreview/Build/Orbital Habitat.app** is a native Apple Silicon app using
SceneKit over Metal. It is an independently playable visual and movement
prototype, not the final Unreal build. No full Xcode installation is needed
to rebuild it with the installed Swift command-line tools.

The current preview uses MASSX-RZ's existing **Endless Journey** cabin: a bed,
workstation, storage, sink, detailed fittings and Earth-facing window. It uses
the supplied **Earth 16k** asset's maps, prepared at 8K/4K runtime sizes.
This acquired-art scene currently contains one walkable room. The earlier
procedural layout remains available in the source and `OrbitalCabin` map.
The female protagonist is a free Microsoft
Rocketbox-derived rigged avatar. It remains a temporary production asset.

### Controls

| Input | Action |
| --- | --- |
| WASD or arrow keys | Walk |
| Shift | Walk faster |
| Click | Capture the mouse for looking |
| Drag or right drag | Look without locking the cursor |
| Escape | Release the cursor |
| V | First person / third person |
| E | Door interaction in the earlier procedural layout |
| L | Dim cabin lights |
| O | Window shutter in the earlier procedural layout |
| N | Day / night lighting preset |
| Q | High / balanced rendering |
| P | Actual SceneKit renderer statistics |
| R | Reset position and view |
| H | Hide or show overlay |
| Mouse wheel | Adjust third person camera distance |
| Cmd-Q | Quit |

To see the sky: use N for night, L to dim the cabin, then look away from Earth
toward dark space. The star field fades in rather than appearing at full
brightness over daylight Earth.

Rebuild from the project folder:

```sh
NativePreview/build.sh
```

The texture preparation script needs Pillow. It was run using the bundled
Codex Python runtime. Prepared assets are included, so it need not run to
rebuild the app. `Scripts/make_layout.py` regenerates the shared layout.

## Unreal project

`OrbitalHabitat.uproject` targets UE 5.8. The default map builds both decks
in C++. The older `OrbitalCabin` map uses the shared JSON layout. **The C++ editor module builds successfully with the
installed UE 5.8 and Xcode 27.0.** The bootstrap script has run successfully,
creating the startup map and Earth/material assets. The acquired cabin and
supplied Earth maps are imported into `/Game/Maps/EndlessJourneyCabin`, which is
the new default map. The Unreal renderer starts with the installed Metal
toolchain. Packaging uses local Mac signing without a developer account.

1. Run `Scripts/build_unreal.sh` after editing C++.
2. Open the `.uproject` in Unreal Editor. The map and materials are already
   generated. To regenerate missing assets, run `Scripts/bootstrap_unreal.py`
   from the editor Python console.
3. The woman and locomotion clips are already imported. If regenerating them,
   run `Scripts/import_crew_unreal.py` after preparing `Crew-Unreal.fbx` and
   copying Epic's standard Mannequin content. `Scripts/repair_visual_assets_unreal.py`
   creates the aligned mesh and restores its original embedded color maps.
   This retargets Epic's existing idle, walk and run clips to
   `/Game/Characters/Animations`. `Scripts/relax_crew_idle_unreal.py` adapts
   the upright standing posture, lowers the arms and builds a locomotion blend
   space. Run `Scripts/bake_stride_unreal.py` last for the closed walk and run
   cycles. Third-person movement turns the woman toward her travel direction.
4. The existing artwork is already imported. `Scripts/prepare_cabin.py` exports
   a separate optimized copy; `Scripts/import_cabin_unreal.py` assembles its
   Unreal map; `Scripts/import_earth_unreal.py` applies the supplied Earth maps.
   `Scripts/prepare_earth_mesh.py` exports the supplied planet's smoother geometry.
   See `Docs/EXISTING_ASSETS.md` for provenance and other candidates.
5. `Scripts/finish_cabin_unreal.py` applies material slot corrections and the
   starting camera position to the existing map. Press Play to open the title menu.

The deck finish, atlas textures and transit materials are checked in. To regenerate
the finish, run `Scripts/bake_finish_unreal.py` in Unreal. See the
[planet map instructions](Docs/LOCAL_ASSETS.md#planet-maps) for the separate
Python generation and Unreal import steps. To rebuild the flight effects,
run `Scripts/import_transit_unreal.py` in the Unreal Python commandlet.

Rebuild the standalone app with `Scripts/package_unreal.sh Shipping`. The script builds
the C++ modules, finalizes the local app with Xcode, cooks the assets, and copies
the complete staged bundle into `Build/UnrealMac/Shipping`. Original FBX/Blender
source files are excluded from that Unreal bundle.

`Tools/Blender.app` is the official Apple Silicon Blender 5.2.2 LTS build,
downloaded for inspecting and converting existing artwork. Its Blender
Foundation code signature is valid, and its background Python runtime starts.

Mac and iPad rendering profiles are included, but the iPad profile is a starting
configuration only. No iPad build or M1 performance claim has been validated.

## Current limits

- The cabin now uses existing detailed artwork with converted PBR materials.
  Lighting, material fidelity, equipment interactions and the final character remain
  production work. It does not yet match the generated concept's photorealism.
- The native avatar has a simple procedural gait. Foot planting, interactions,
  custom clothing, hair and facial animation need production animation work.
- Earth is staged at a scaled distance for the cabin composition. The day/night
  controls are visual presets, not an orbital mechanics simulation. The
  interior currently uses a fixed gravity direction.
- Stars are an artistic sky texture; they are not a calibrated star catalogue.
- The native preview and Unreal project share assets/layout, not rendering or
  movement source. Future feature work belongs in Unreal after setup completes.
- There is no crew AI, planetary landing, or colony simulation in this slice.

See `Docs/ASSET_CREDITS.md` for asset provenance and licenses.
