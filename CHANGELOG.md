# Changelog

Notable project changes are recorded here. Entries remain under `Unreleased`
until included in a versioned release.

## [Unreleased]

### Added

- Add x86, x64, and ARM64 build targets with architecture-specific build,
  installation, and ZIP package directories.
- Export a CMake package configuration for installed consumers.

### Changed

- Standardize the Windows build, test, installation, and CI workflow.
- Build and test examples by default.
- Run CI across x86, x64, and ARM64 targets.
- Group automated tests under `tests/unit`.
- Add a CTest target for the existing taskbar test.
- Verify the installed CMake package with a standalone consumer build and test.
- Export the library's C++20 requirement to installed consumers.
- Use the PolyForm Noncommercial License 1.0.0 consistently.
- Make the interactive widget demo taskbar-only, opening its single settings
  flyout at startup with explicit close-panel and exit actions.
- Keep the settings flyout visible as a fallback while the taskbar host retries
  an unavailable placement.
- Preserve a visible widget placement when taskbar controls leave no dedicated
  horizontal gap.

### Fixed

- Track successful COM initialization when `CoInitializeEx` returns `S_FALSE`.
- Return `nullptr` rather than terminating if taskbar integration allocation fails.
- Compare cached Windows build paths without case sensitivity.

## [0.8.0]

### Changed

- Improve demo readability with larger text, controls, and per-monitor DPI scaling.
- Render the demo widget immediately so its taskbar surface and input hit target
  are active from startup.
- Expose a settings entry point and live host/frame diagnostics in the demo window.

### Added

- Add a reusable, app-rendered Windows taskbar widget host with BGRA
  presentation, pointer callbacks, DPI-aware placement, and a floating fallback.
- Add platform-independent placement geometry and focused geometry/lifecycle tests.

## [0.7.0]

### Added

- C++20 taskbar integration with playback buttons, progress states, and
  thumbnail toolbar controls.
- An installable CMake target and a Windows usage example.
