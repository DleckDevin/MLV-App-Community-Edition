# QA regression tests

This directory contains isolated tests for the low-level changes in the MLVapp fork. The tests use synthetic buffers and temporary files; they do not require camera footage.

Run the available suite from the repository root:

```sh
tests/run_regression_tests.sh
```

Run the C tests with AddressSanitizer and UndefinedBehaviorSanitizer:
The runner disables LeakSanitizer by default because the managed test container runs under tracing; ASan and UBSan remain enabled.

```sh
SANITIZE=1 tests/run_regression_tests.sh
```

The suite covers:

- `atomic_output.h`: successful replacement, failed writes preserving the destination, directory rejection, and symlink rejection.
- `audio_mlv.c`: invalid cut ranges, frame-to-sample alignment, end-of-clip clamping, WAV header sizes, and exported sample boundaries.
- `frame_caching.c`: cache-state invalidation, teardown of allocated cache storage, and repeated disable calls.
- `video_mlv.c`: synthetic valid, truncated, malformed-size, invalid-timebase, and invalid-frame-space MLV streams, plus frame-read and cleanup guards.
- `mcraw.c`: short/random inputs, invalid headers, malformed metadata, truncated metadata, invalid audio packets, and header-byte mutations.
- `SessionModel`: row lifecycle, active-row behavior, metadata export, and refusal to overwrite a symlink target.

The Qt test is built and run only when `qmake6` is installed. The full application build, real MLV decode/export paths, pixel-processing algorithms, and threaded cache worker are outside this harness because they require platform dependencies or real media fixtures.
