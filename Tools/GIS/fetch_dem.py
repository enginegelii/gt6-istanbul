"""Downloads the Copernicus DEM GLO-30 tile covering the region (Cloud Optimized GeoTIFF from the AWS open data bucket).

Copernicus DEM GLO-30: free for any use including commercial, with attribution:
"Produced using Copernicus WorldDEM-30 (c) DLR e.V. 2010-2014 and (c) Airbus Defence and Space GmbH 2014-2018
provided under COPERNICUS by the European Union and ESA; all rights reserved."
Raw downloads go to Tools/GIS/data/raw/ (git-ignored).
"""
import json
import pathlib
import sys

import requests

HERE = pathlib.Path(__file__).resolve().parent
RAW = HERE / "data" / "raw"


def main():
    cfg = json.loads((HERE / "galata_config.json").read_text(encoding="utf-8"))
    url = cfg["dem"]["tile_url"]
    RAW.mkdir(parents=True, exist_ok=True)
    out = RAW / url.rsplit("/", 1)[1]
    if out.exists() and "--force" not in sys.argv:
        print(f"exists: {out} ({out.stat().st_size} bytes)")
        return 0
    with requests.get(url, stream=True, timeout=300, headers={"User-Agent": "IstanbulLivingCity-GIS/0.1"}) as r:
        r.raise_for_status()
        tmp = out.with_suffix(".part")
        with open(tmp, "wb") as f:
            for chunk in r.iter_content(1 << 20):
                f.write(chunk)
        tmp.replace(out)
    print(f"saved {out} ({out.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
