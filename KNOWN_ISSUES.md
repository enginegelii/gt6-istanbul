# KNOWN ISSUES
- MSVC 14.52.37025 is newer than UE 5.8's preferred toolchain; UBT prints "not a preferred version" and engine header `Attribute.h` emits warning C4864. Build succeeds. If problems appear, install the MSVC v14.50 (VS 18.0 LTSC) component via Visual Studio Installer.
- Blender is not installed; Blender-based asset scripts cannot run yet.
- Free disk space on C: is ~47 GB; DerivedDataCache and shader compilation will grow quickly once content exists.
- GitHub repository is public — do not commit licensed third-party assets whose license forbids redistribution.
- Crouch only changes the capsule: ABP_Unarmed has no crouch animations, so the body still stands.
- First-person view hides the full body from the player (no first-person arms rig yet).
- Character body is Epic template content kept locally only (git-ignored while the repo is public). A fresh clone needs `Tools/AssetPipeline/import_epic_mannequin.ps1`, otherwise the character is invisible (capsule only).
- Test map uses engine basic shapes and flat-colour development materials (temporary development geometry).
- Mouse sensitivity / gamepad look rates are first guesses, not tuned by hand.
- No swim animation: ABP_Unarmed has no swim state, so the body keeps the falling/idle pose while swimming.
- Climbing out of water is an instant snap onto the edge (no climb animation / motion warping yet).
- Boat hull is placeholder geometry (boxes); no wake effect, no engine or horn sound (horn only logs).
- Water physics surface is flat: buoyancy uses a fixed surface height, so the boat does not react to waves yet. The Water plugin body is visual only (collision disabled).
- Helm camera hides the driver body.
- Thrust/drag/rudder numbers are first guesses, tuned only against automated measurements.
- **Galata ground height is too high.** Copernicus GLO-30 is a surface model (it includes roofs and trees). The filtered terrain puts the tower ground at 48 m above sea, while TDV İslâm Ansiklopedisi gives ~35 m. The Tünel funicular rise is modelled as ~54 m against the real 61.55 m. A true terrain model (DTM) or survey points are needed.
- Galata buildings are plain extrusions with flat roofs and no entrances. 1634 of 1680 have default heights (3–6 storeys, seeded) because OSM has no height tag for them.
- Galata Tower is a cylinder + cone placeholder: no masonry, no interior, no observation deck.
- Galata roads/stairs are visual ribbons without collision; walking happens on the smoothed terrain, so stairs behave as ramps. No curbs or sidewalks.
- Generated Galata meshes have no LODs/Nanite and default UVs (flat colour dev materials).
- The opposite shore (Eminönü/Sirkeci) is bare flat terrain; Galata Bridge, Eminönü, piers, traffic, NPCs are not built yet.
- OSM extract was fetched with the OSM API fallback because Overpass returned 502 (busy). Checksums of the inputs used are in `Tools/GIS/data_inputs.json`; a fresh download may differ because OSM changes.
- Sun at 17:30 on 15 July is still 32.6° high (sunset ~20:35), so the "low sun" mood of the spec comes later in the evening.
- The generated Galata map (`Content/Maps/L_Galata.umap`) and meshes (`Content/Districts/Galata/Generated/`) are not in the public repo (owner's decision, 2026-12-18): they are git-ignored. A fresh clone must run the Tools/GIS pipeline and `create_galata_map.py` (see BUILD_INSTRUCTIONS.md) before the default map exists. On the owner's PC a snapshot is kept on the local-only branch `local/galata-generated`.

## City map L_Istanbul (2026-12-26)
- New C++ was built and tested in a scratch copy of the project, not yet in the project's own Binaries (the owner's game window was open). `Oyunu_Baslat.bat` builds first.
- Pedestrians, vendors and the player are engine mannequins without clothes or faces (unacceptable as final; needs real character assets).
- Cars are simple original lofted bodies (500-800 triangles), no interiors, no door animation, no damage, no sound. Not Chaos Vehicles.
- Shadowed facades are dark and flat; the sky is dull. Lighting is a fixed sun, no time of day, no weather, no street light sources.
- Screenshot view "GalataStreet" is taken from inside a building (floating window frames visible); the view point needs moving. Facade pieces were not checked street by street.
- Galata ground height still comes from the surface model (tower base about 48 m instead of about 35 m).
- Buildings outside the play zone and the backdrop are plain massing with procedural window shading; no interiors anywhere; doors do not open.
- Traffic: no lane changes, overtaking, parking, turn signals, horns or buses stops; lights have no visible lamp state; junction priority is approximate, so cars can
  cut each other at complex junctions. Cars and people only exist around the player. Stuck cars are removed when out of sight.
- Pedestrians follow lines without navmesh: they can get stuck on street furniture (they turn back after 2.5 s) and do not use crossings deliberately.
- Parked cars stand on the promenade (pedestrian area) so that they are next to the start.
- The map and all generated meshes/textures are local only (OSM/Copernicus derived or third party); a fresh clone must run the pipeline (BUILD_INSTRUCTIONS.md).
- Performance not profiled. Single non-partitioned level with 6.7 M source triangles (Nanite).

## Music, motorcycle, people, props (2026-12-26, second pass)
- Nobody has listened to the generated music or sound effects yet; levels and timbre are unverified by ear.
- All people share one face and body (the only MetaHuman installed locally, male). Variation is clothing colours, hair colour, shaved head or beard, and height. No women, no children.
- Realistic bodies need Content/MetaHumans (Epic sample content, not in the repository). Without it everyone falls back to the mannequin.
- The rider and the bench sitter snap into the seated pose; there is no transition animation. Faces do not animate.
- The motorcycle never falls over (roll is balanced by an invisible rider torque) and has no crash reaction; it can be ridden into water.
- The motorcycle is spawned at run time, so it is not stored in the map and its position is not saved.
- Tree trunks are solid only for the 24 trees nearest to the player; traffic and pedestrians do not need them, distant physics objects would pass through.
- Knocked-over props are limited to 60 at a time; the oldest disappear. Props knocked loose are not restored.
- Frame time with realistic bodies is noticeably higher than with mannequins (see PERFORMANCE_REPORT.md); not profiled on an idle GPU.
- Screenshot runs show smeared parked cars right after they are pushed (temporal upscaling ghost), cosmetic.
