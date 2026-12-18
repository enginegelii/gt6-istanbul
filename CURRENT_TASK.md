# CURRENT TASK
Phase 2, first pass of Galata finished: geodata pipeline + generated `L_Galata` (Galata Tower -> Karakoy shore, Golden Horn).

Relevant files: `Tools/GIS/*`, `Tools/UnrealPython/create_galata_map.py`, `Source/IstanbulLivingCity/Environment/IstanbulGeoEditorLibrary.*`,
`Tests/IstanbulGalataTests.cpp`, `Tests/IstanbulScreenshotTests.cpp`, `DATA_LICENSES.md`.

Next actionable steps:
1. Decide whether the generated L_Galata map and meshes (contain OSM/Copernicus-derived geometry) go to the public repo.
2. Improve the terrain ground estimate (DSM includes roofs; tower ground ~48 m vs cited 35 m), e.g. with an open DTM or survey points.
3. Replace blockout: Galata Tower hero mesh with accessible interior, facade kits per district, street surfaces with curbs.
