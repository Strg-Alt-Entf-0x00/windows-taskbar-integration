# Changelog

Notable project changes are recorded here. Entries remain under `Unreleased`
until included in a versioned release.

## [Unreleased]

### Changed

- Standardize the Windows build, test, installation, and CI workflow.
- Add a CTest target for the existing taskbar test.
- Use the PolyForm Noncommercial License 1.0.0 consistently.
- Make the interactive widget demo taskbar-only, opening its single settings
  flyout at startup with explicit close-panel and exit actions.
- Keep the settings flyout visible as a fallback while the taskbar host retries
  an unavailable placement.
- Preserve a visible widget placement when taskbar controls leave no dedicated
  horizontal gap.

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
