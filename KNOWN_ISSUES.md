# KNOWN ISSUES
- MSVC 14.52.37025 is newer than UE 5.8's preferred toolchain; UBT prints "not a preferred version" and engine header `Attribute.h` emits warning C4864. Build succeeds. If problems appear, install the MSVC v14.50 (VS 18.0 LTSC) component via Visual Studio Installer.
- Blender is not installed; Blender-based asset scripts cannot run yet.
- Free disk space on C: is ~51 GB; DerivedDataCache and shader compilation will grow quickly once content exists.
- GitHub repository is public — do not commit licensed third-party assets whose license forbids redistribution.
