# PERFORMANCE REPORT
No profiling performed yet (no playable map). No performance figures are claimed.

## 2026-12-26 — first rough frame times (not a profile)
Measured by the screenshot test (GAverageMS at capture, offscreen 1600x900, Development editor build, RTX 5060 Ti 16 GB) while another copy of the game was running on the same GPU at about 80 % load, so these numbers are pessimistic and noisy. No 1 % lows, CPU/GPU split, draw calls or memory were captured.

| View | Realistic bodies | Mannequins (-ILCNoRealisticBody) |
|---|---|---|
| Start (promenade) | 37 to 45 ms | 29 ms |
| Street | 30 to 37 ms | 24 ms |

Earlier in the same session, with the other game idle, the same views measured 17 to 22 ms with realistic bodies. Conclusion so far: the realistic bodies cost roughly a quarter to a third of the frame; the 60 FPS target at 1080p is NOT confirmed. A clean profile (idle GPU, packaged or -game build, Unreal Insights) is still to do. Profiling switches: -ILCNoRealisticBody, -ILCNoHairVariation.
