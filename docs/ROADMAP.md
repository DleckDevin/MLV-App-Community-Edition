# Mlvapp fork testing 404 Experimental Roadmap

This file is the roadmap overview for an experimental, unmaintained fork-testing snapshot. The canonical work items are tracked in the [experimental GitHub issue tracker](https://github.com/DleckDevin/Mlvapp-fork-testing-404/issues). These items describe experiments and possible fixes, not a supported upgrade or a maintenance commitment. Each item is sized for one focused implementation and review cycle.

## Status

- `Complete` means the capability is present in the published CE baseline.
- `Planned` means the item has a defined scope and acceptance criteria.
- `Blocked` means a dependency must be resolved before implementation.

## Completed baseline

- `SNAPSHOT-BASE-01` Qt6 Linux build, packaged AppImage, checksum, release notes, and README artifact workflow.
- `SNAPSHOT-BASE-02` Export, session, cache, audio, metadata, parser, and resource-lifecycle fixes.
- `SNAPSHOT-BASE-03` MLV container bounds, malformed-input checks, sanitizer coverage, and regression runners.
- `SNAPSHOT-BASE-04` Dark theme, export-preset interaction, updater and focus-map dialog changes, accessibility labels, tooltips, and progress feedback.
- `SNAPSHOT-BASE-05` External-tool discovery and diagnostics for bundled tools, raw2mlv, AVFoundation audio, and detached application launches.

## Planned work

### EXPERIMENTAL-001 Real-camera regression corpus

Status: `Planned`

Scope: Build a read-only corpus covering MLV, split MLV, McRAW, Dual ISO, audio, focus-pixel, bad-pixel, correction-map, and CinemaDNG material. Include the real CinemaDNG files referenced by the FSCade EOS M proxy workstream after their paths are confirmed.

Acceptance: Every sample has provenance, a checksum, camera metadata, expected outputs, and a repeatable validation command. Originals remain protected and camera media stays outside Git.

Dependencies: Confirm the shared-machine paths and safe-copy status of the FSCade footage.

### EXPERIMENTAL-002 Workspace shell and media browser

Status: `Planned`

Scope: Add a resizable Qt workspace with a session/media browser, clip grouping, search, import state, selection state, preview, and inspector panels.

Acceptance: Users can browse, select, reorder, and remove clips without losing session state. Existing processing controls and file formats remain compatible. New controls support keyboard navigation and accessible labels.

### EXPERIMENTAL-003 Timeline navigation and markers

Status: `Planned`

Scope: Add a single-track timeline with a playhead, frame stepping, scrubbing, in/out range, markers, and visible timecode connected to current playback and export-range behavior.

Acceptance: Timeline position, frame number, and timecode stay synchronized. In/out selection drives the existing export range. Markers persist with backward-compatible session loading.

Boundary: Multi-track editing, transitions, effects automation, and audio mixing remain separate work.

### EXPERIMENTAL-004 Edit history and shortcut customization

Status: `Planned`

Scope: Add command-based undo and redo for supported session and processing-setting edits. Add configurable shortcuts for navigation, playback, range selection, and export actions.

Acceptance: Supported edits undo and redo safely. Shortcut conflicts are detected before saving. Defaults can be restored.

### EXPERIMENTAL-005 Autosave and crash recovery

Status: `Planned`

Scope: Add opt-in autosave for sessions, receipts, and relevant UI state using atomic writes. Add startup recovery with an explicit restore or discard choice.

Acceptance: Partial writes never replace valid documents. Recovery entries identify their source and timestamp. Cleanup never deletes user media.

### EXPERIMENTAL-006 Scopes and HDR monitoring

Status: `Planned`

Scope: Extend waveform, parade, histogram, vectorscope, and related monitoring with configurable reference levels, HDR-aware scale handling, highlight and shadow warnings, and visible display-transform state.

Acceptance: Scope values match the active frame and processing settings. SDR and HDR modes are explicit. Empty frames, extreme values, and channel changes have focused coverage.

### EXPERIMENTAL-007 OCIO and ACES-compatible color management

Status: `Planned`

Scope: Define a color-management boundary that loads an approved OpenColorIO configuration, identifies input and display transforms, and applies them consistently to preview, scopes, and supported exports.

Acceptance: Active configuration and transforms are visible. Existing behavior remains the default without a selected configuration. Invalid configurations fail with actionable diagnostics.

### EXPERIMENTAL-008 Correct non-default LUT domain scaling

Status: `Planned`

Scope: Correct `.cube` LUT handling when `DOMAIN_MIN` and `DOMAIN_MAX` differ from 0 and 1. Preserve standard-LUT behavior.

Acceptance: 1D and 3D LUTs map non-default domains correctly. Malformed domains are rejected. Identity, offset, narrow, and out-of-range cases are covered.

### EXPERIMENTAL-009 Normalize bad-pixel map coordinates

Status: `Planned`

Scope: Audit coordinate origin, crop, binning, rotation, and sensor-dimension handling for bad-pixel maps across supported camera modes.

Acceptance: Maps land on intended pixels in preview and export. Duplicate, out-of-range, and malformed coordinates fail safely. Crop, binning, and rotation fixtures cover the supported cases.

### EXPERIMENTAL-010 JPEG2000 and CinemaDNG handling

Status: `Planned`

Scope: Resolve JPEG2000-to-CinemaDNG behavior. Implement supported decoding and export paths where practical, or add an early capability check with a precise explanation and safe fallback.

Acceptance: Supported combinations are reported before processing. Output preserves dimensions, bit depth, profile, metadata, and frame order. Unsupported cases create no partial output.

### EXPERIMENTAL-011 CineForm and McRAW metadata validation

Status: `Planned`

Scope: Validate CineForm dimension rounding and McRAW metadata extraction, including timecode and timestamp semantics, against real and synthetic samples.

Acceptance: Metadata is consistent across import, preview, session, and export. Odd dimensions and long-clip timestamps have regression coverage. Failures identify the affected field.

### EXPERIMENTAL-012 Proxy generation

Status: `Planned`

Scope: Add deterministic proxy generation for supported MLV and CinemaDNG workflows with a user-selected format, destination, quality, and naming policy.

Acceptance: Original media remains untouched. Jobs support progress, cancellation, restart, collision handling, and source-to-proxy association. A proxy can be selected for preview without changing export source semantics.

### EXPERIMENTAL-013 Adaptive preview and read-ahead scheduling

Status: `Planned`

Scope: Add adaptive preview resolution and read-ahead scheduling based on playback state, frame cost, storage speed, and available memory.

Acceptance: Playback degrades gracefully under load, recovers quality when capacity returns, and cancels stale work. Scheduling does not starve export or corrupt cached frames.

### EXPERIMENTAL-014 Explicit RAM and VRAM budgets

Status: `Planned`

Scope: Add configurable memory budgets for frame caches, debayer workers, preview buffers, and future GPU resources.

Acceptance: The application reports estimated usage, prevents unbounded growth, and selects a documented fallback when a budget is reached. Budget behavior is covered by stress tests.

### EXPERIMENTAL-015 GPU processing feasibility and boundary

Status: `Planned`

Scope: Profile representative processing stages and evaluate Vulkan, OpenCL, CUDA, and other available backends. Define a backend boundary and a benchmark gate before implementation.

Acceptance: The report identifies eligible stages, transfer costs, supported platforms, fallback behavior, and measurable targets. No backend is enabled without a CPU-equivalent correctness check.

### EXPERIMENTAL-016 Hardware video encoding capability detection

Status: `Planned`

Scope: Detect available H.264, HEVC, and AV1 hardware encoders and expose only valid combinations for the current platform and bundled FFmpeg build.

Acceptance: Unsupported encoders are rejected before export. Selected hardware paths report the encoder and pixel format. Software fallback remains explicit and testable.

### EXPERIMENTAL-017 Fork-testing snapshot feed

Status: `Planned`

Scope: Point update checks at the CE release feed with CE versioning, channels, signed release metadata, and fork-specific download URLs.

Acceptance: Stable and pre-release channels are deterministic. The updater never proposes an upstream binary. Signature, version, network, and malformed-response failures are actionable.

### EXPERIMENTAL-018 Managed FFmpeg export processes

Status: `Planned`

Scope: Replace legacy shell-based FFmpeg frame-export pipelines with managed process execution that captures stderr, reports exit status, supports cancellation and timeouts, and avoids shell quoting hazards.

Acceptance: Arguments are passed without shell interpolation. Cancellation terminates the correct job and preserves existing outputs. Logs identify the command phase and failure reason.

### EXPERIMENTAL-019 Resource ownership and worker shutdown audit

Status: `Planned`

Scope: Finish the remaining ownership review for filters, cache workers, chromatic-aberration row buffers, invalid-clip descriptors, sessions, and receipts.

Acceptance: Sanitizer and stress runs show no new leaks, use-after-free, double close, or unjoined worker. Every owner and shutdown path is documented at the relevant boundary.

### EXPERIMENTAL-020 Safe post-export script execution

Status: `Planned`

Scope: Give every post-export script job a private temporary directory, remove fixed shared filenames, add explicit opt-in warnings, and make cleanup failure-aware.

Acceptance: Concurrent jobs cannot read or overwrite one another's context. Failed scripts retain diagnostics without deleting unrelated files. Existing script compatibility is preserved through documented environment variables.

### EXPERIMENTAL-021 OpenEXR and professional export coverage

Status: `Planned`

Scope: Define the supported OpenEXR and professional export formats, including bit depth, channel layout, color profile, metadata, timecode, and failure behavior.

Acceptance: Each advertised format has a capability check, a representative fixture, metadata expectations, and a documented limitation where the platform or encoder cannot provide it.

### EXPERIMENTAL-022 Windows and Qt5 runtime validation

Status: `Planned`

Scope: Validate the supported Windows package and legacy Qt5 compatibility workflow for launch, bundled tools, focus-map installation, playback, and representative export paths.

Acceptance: A disposable-machine checklist records exact package contents, runtime dependencies, smoke results, and known limitations. Linux Qt6 remains the primary release path.

Boundary: macOS validation is excluded from this roadmap by the current project direction.
