# Data licences and attribution

This project uses third-party geographic data to build its districts. Raw downloads and processed
intermediate files live in `Tools/GIS/data/` and are **not** committed (see `.gitignore`); the scripts
in `Tools/GIS/` download and rebuild them.

## OpenStreetMap

- **Used for:** roads, footways, stairs, building footprints and heights, coastline, landmark location
  (Galata Tower footprint), walking route.
- **Licence:** Open Database License (ODbL) 1.0 — https://opendatacommons.org/licenses/odbl/1-0/
- **Required attribution:** "© OpenStreetMap contributors" — https://www.openstreetmap.org/copyright
- **Retrieved with:** `Tools/GIS/fetch_osm.py`. It tries the Overpass API first and falls back to the
  OpenStreetMap API `/api/0.6/map` in small tiles.
- **Commercial use:** allowed. A game level built from the data is a "Produced Work": it must carry the
  attribution. If a derived *database* (for example the processed JSON) is published, it must be shared
  under ODbL.

## Copernicus DEM GLO-30

- **Used for:** terrain elevation (Landscape heightmap).
- **Product:** Copernicus DEM GLO-30, tile `Copernicus_DSM_COG_10_N41_00_E028_00_DEM`, taken from the
  public AWS open-data bucket `copernicus-dem-30m`.
- **Licence:** Copernicus DEM licence for GLO-30 Public: worldwide, free of charge, commercial use allowed,
  with a source notice when the data (or data derived from it) is distributed.
  Licence text: https://documentation.dataspace.copernicus.eu/APIs/SentinelHub/Data/DEM/resources/license/License-COPDEM-30.pdf
  Dataset registry: https://registry.opendata.aws/copernicus-dem/
- **Required attribution:** "Produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus
  Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved."
- **Retrieved with:** `Tools/GIS/fetch_dem.py`.
- **Caveat:** GLO-30 is a *surface* model, so it includes roofs. The pipeline filters it (grey opening,
  then smoothing) to approximate bare ground. Around dense buildings, ground heights may still read several
  metres too high. See KNOWN_ISSUES.md.

## Reference facts (not data imports)

| Fact | Value | Source |
|---|---|---|
| Galata Tower height | 62.59 m (66.9 m with finial) | T.C. Kültür ve Turizm Bakanlığı; Wikipedia "Galata Tower" |
| Galata Tower outer diameter | 16.45 m | Wikipedia "Galata Tower" |
| Galata Tower site elevation | 35 m above sea level | TDV İslâm Ansiklopedisi "Galata Kulesi" (other sources give other values) |
