"""Geographic <-> projected (UTM, WGS84) <-> Unreal engine coordinates.

Convention (matches Unreal's GeoReferencing plugin, FlatPlanet mode, ProjectedCRS = EPSG:326xx):
  engine X = (Easting  - E0) * 100   [cm, east]
  engine Y = -(Northing - N0) * 100  [cm, south: Unreal is left-handed]
  engine Z = (Altitude - A0) * 100   [cm, up]; A0 = 0 so Z = 0 is sea level
Transverse Mercator uses the Krueger series (sub-millimetre accuracy within a UTM zone).
"""
import math

A = 6378137.0
F = 1 / 298.257223563
K0 = 0.9996
FE = 500000.0

_n = F / (2 - F)
_A = A / (1 + _n) * (1 + _n ** 2 / 4 + _n ** 4 / 64)
_alpha = (
    _n / 2 - 2 * _n ** 2 / 3 + 5 * _n ** 3 / 16,
    13 * _n ** 2 / 48 - 3 * _n ** 3 / 5,
    61 * _n ** 3 / 240,
)
_beta = (
    _n / 2 - 2 * _n ** 2 / 3 + 37 * _n ** 3 / 96,
    _n ** 2 / 48 + _n ** 3 / 15,
    17 * _n ** 3 / 480,
)
_delta = (
    2 * _n - 2 * _n ** 2 / 3 - 2 * _n ** 3,
    7 * _n ** 2 / 3 - 8 * _n ** 3 / 5,
    56 * _n ** 3 / 15,
)


def central_meridian(zone):
    return math.radians(zone * 6 - 183)


def ll_to_utm(lat, lon, zone):
    phi, lam = math.radians(lat), math.radians(lon) - central_meridian(zone)
    e = math.sqrt(F * (2 - F))
    t = math.sinh(math.atanh(math.sin(phi)) - e * math.atanh(e * math.sin(phi)))
    xi_p = math.atan2(t, math.cos(lam))
    eta_p = math.atanh(math.sin(lam) / math.sqrt(1 + t * t))
    xi, eta = xi_p, eta_p
    for j, a in enumerate(_alpha, start=1):
        xi += a * math.sin(2 * j * xi_p) * math.cosh(2 * j * eta_p)
        eta += a * math.cos(2 * j * xi_p) * math.sinh(2 * j * eta_p)
    return FE + K0 * _A * eta, K0 * _A * xi  # easting, northing (northern hemisphere)


def utm_to_ll(easting, northing, zone):
    xi = northing / (K0 * _A)
    eta = (easting - FE) / (K0 * _A)
    xi_p, eta_p = xi, eta
    for j, b in enumerate(_beta, start=1):
        xi_p -= b * math.sin(2 * j * xi) * math.cosh(2 * j * eta)
        eta_p -= b * math.cos(2 * j * xi) * math.sinh(2 * j * eta)
    chi = math.asin(math.sin(xi_p) / math.cosh(eta_p))
    phi = chi
    for j, d in enumerate(_delta, start=1):
        phi += d * math.sin(2 * j * chi)
    lam = math.atan2(math.sinh(eta_p), math.cos(xi_p))
    return math.degrees(phi), math.degrees(lam + central_meridian(zone))


class GeoFrame:
    """Local engine frame with its origin at (lat0, lon0, alt0)."""

    def __init__(self, lat0, lon0, zone, alt0=0.0):
        self.zone = zone
        self.lat0, self.lon0, self.alt0 = lat0, lon0, alt0
        self.e0, self.n0 = ll_to_utm(lat0, lon0, zone)

    def ll_to_local_m(self, lat, lon):
        """(x east, y south) metres in engine axes."""
        e, n = ll_to_utm(lat, lon, self.zone)
        return e - self.e0, -(n - self.n0)

    def local_m_to_ll(self, x, y):
        return utm_to_ll(x + self.e0, -y + self.n0, self.zone)

    def ll_to_engine_cm(self, lat, lon, alt=0.0):
        x, y = self.ll_to_local_m(lat, lon)
        return x * 100.0, y * 100.0, (alt - self.alt0) * 100.0


if __name__ == "__main__":
    # Self-check against a known UTM value: Galata Tower area ~ (667,9xx E, 4,543,xxx N) in zone 35.
    e, n = ll_to_utm(41.02563, 28.97416, 35)
    lat, lon = utm_to_ll(e, n, 35)
    print(f"E {e:.3f} N {n:.3f} -> back {lat:.8f} {lon:.8f}")
    assert abs(lat - 41.02563) < 1e-8 and abs(lon - 28.97416) < 1e-8
