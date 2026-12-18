"""Minimal reader for tiled, DEFLATE-compressed float32 GeoTIFFs (e.g. Copernicus DEM COG) using only zlib + numpy.

Supports: little/big endian classic TIFF, tiles, compression 1 (none) / 8 (deflate), predictor 1 / 3 (floating point),
ModelPixelScale + ModelTiepoint georeferencing (EPSG:4326). Reads only the tiles that cover the requested window.
"""
import struct
import zlib

import numpy as np

_TYPE_SIZE = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 11: 4, 12: 8, 16: 8}
_TYPE_FMT = {1: "B", 2: "c", 3: "H", 4: "I", 11: "f", 12: "d", 16: "Q"}


class GeoTiff:
    def __init__(self, path):
        self.f = open(path, "rb")
        head = self.f.read(8)
        self.e = "<" if head[:2] == b"II" else ">"
        if struct.unpack(self.e + "H", head[2:4])[0] != 42:
            raise ValueError("not a classic TIFF")
        ifd = struct.unpack(self.e + "I", head[4:8])[0]
        self.tags = self._read_ifd(ifd)
        t = self.tags
        self.width, self.height = t[256][0], t[257][0]
        self.tile_w, self.tile_h = t[322][0], t[323][0]
        self.compression = t[259][0]
        self.predictor = t.get(317, [1])[0]
        if t[258][0] != 32 or t.get(339, [3])[0] != 3:
            raise ValueError("only float32 rasters are supported")
        self.offsets, self.counts = t[324], t[325]
        sx, sy = t[33550][0], t[33550][1]
        tp = t[33922]
        self.lon0, self.lat0 = tp[3] - tp[0] * sx, tp[4] + tp[1] * sy
        self.dlon, self.dlat = sx, sy
        self.tiles_across = (self.width + self.tile_w - 1) // self.tile_w

    def _read_ifd(self, off):
        self.f.seek(off)
        n = struct.unpack(self.e + "H", self.f.read(2))[0]
        entries = [struct.unpack(self.e + "HHI4s", self.f.read(12)) for _ in range(n)]
        tags = {}
        for tag, typ, cnt, val in entries:
            size = _TYPE_SIZE.get(typ, 1) * cnt
            if size <= 4:
                raw = val[:size]
            else:
                self.f.seek(struct.unpack(self.e + "I", val)[0])
                raw = self.f.read(size)
            fmt = _TYPE_FMT.get(typ, "B")
            tags[tag] = raw if typ == 2 else list(struct.unpack(self.e + fmt * cnt, raw))
        return tags

    def _tile(self, index):
        self.f.seek(self.offsets[index])
        data = self.f.read(self.counts[index])
        if self.compression == 8:
            data = zlib.decompress(data)
        elif self.compression != 1:
            raise ValueError(f"compression {self.compression} not supported")
        w, h = self.tile_w, self.tile_h
        buf = np.frombuffer(data, dtype=np.uint8).reshape(h, 4 * w)
        if self.predictor == 3:
            acc = np.cumsum(buf, axis=1, dtype=np.uint8)  # undo horizontal byte differencing (mod 256)
            planes = acc.reshape(h, 4, w)                 # byte planes, most significant first
            be = np.ascontiguousarray(planes.transpose(0, 2, 1)).reshape(h, w * 4)
            return np.frombuffer(be.tobytes(), dtype=">f4").reshape(h, w).astype(np.float64)
        return np.frombuffer(buf.tobytes(), dtype=self.e + "f4").reshape(h, w).astype(np.float64)

    def read_window(self, row0, row1, col0, col1):
        out = np.zeros((row1 - row0, col1 - col0))
        for tr in range(row0 // self.tile_h, (row1 - 1) // self.tile_h + 1):
            for tc in range(col0 // self.tile_w, (col1 - 1) // self.tile_w + 1):
                tile = self._tile(tr * self.tiles_across + tc)
                r0, c0 = tr * self.tile_h, tc * self.tile_w
                rs, re_ = max(row0, r0), min(row1, r0 + self.tile_h)
                cs, ce = max(col0, c0), min(col1, c0 + self.tile_w)
                out[rs - row0:re_ - row0, cs - col0:ce - col0] = tile[rs - r0:re_ - r0, cs - c0:ce - c0]
        return out

    def pixel_center(self, row, col):
        """Geographic centre (lat, lon) of a pixel (PixelIsArea)."""
        return self.lat0 - (row + 0.5) * self.dlat, self.lon0 + (col + 0.5) * self.dlon

    def window_for_bbox(self, south, west, north, east, margin=2):
        row0 = max(0, int((self.lat0 - north) / self.dlat) - margin)
        row1 = min(self.height, int((self.lat0 - south) / self.dlat) + 1 + margin)
        col0 = max(0, int((west - self.lon0) / self.dlon) - margin)
        col1 = min(self.width, int((east - self.lon0) / self.dlon) + 1 + margin)
        return row0, row1, col0, col1
