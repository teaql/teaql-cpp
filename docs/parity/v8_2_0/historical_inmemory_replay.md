# Historical memory-query replay during the 8.2.0 migration

This is selected M0/M7 observer routing. It preserves the full M0-M7 migration
scope and does not establish complete M0, M3, M7 or runtime parity.

`inmemory_v5_0_6_checkpoint.lock.json` fixes C++ 0.1.0 at
`77652acb641c07a42546b4d90240b38bafd92e61`, Rust 5.0.6 and its original generator.
The active 8.2.0 engine returns a structured Result and exact SUM carriers; the
old observers expect the original infallible API and floating SUM. Preserve
their sources, inputs, expected results and hash-bound scripts unchanged.

## Routing

The three old native observer targets and their three module counterparts
delegate to a historical execution target. They no longer compile against the
changed 8.2.0 library. Their original CTest names remain discoverable with
`historical_5_0_6` and `historical_native64` labels. One fixture executes the
locked checkpoint; dependent readers verify the complete original result before
accepting an individual historical name.

The current Context ownership tests and separately versioned fallible 8.2.0
tests continue to execute the current runtime. Registration controls reject
missing routes, missing setup, changed commands, false labels and relabeling a
current runtime check as historical evidence. The module binding producer and
manifest remain unchanged; a separate generated CMake output changes one
historical fixture call to the explicit delegation helper.

## Historical execution environment

The header and module suites need separate native builds. Combining both in one
CTest registry violates original checks that require one exact native CLI. The
runner retains every fixture dependency and validates their complete executed
closure; it does not skip guards to make replay pass.

Two original observer assumptions need explicit environment restoration:

- The remaining-corpus source validator indexes an immutable receipt by its
  original absolute workspace paths. Its byte-identical program resolves from
  that retained origin through one temporary, recorded observer symlink. Every
  source input actually read by this validator must hash equally at the origin,
  in the checkpoint and in the captured before/after records. The gate body,
  captured results and expectations are unchanged. The original file mode/body
  are restored before checking and removing the worktree.
- The executed-helper registration receipt fixes three auxiliary native callers'
  working directories. An external CMake top-level include restores precisely
  those recorded directories. Original scripts, commands, expectations and all
  runtime observer executable paths remain at their isolated checkpoint. A
  registration preflight runs before compilation.

These adaptations concern historical observer locations and process working
directories. They change no Rust/C++ business behavior. Earlier failed runs and
their source versions remain separate diagnostics. This replay requires the
retained original input origin; it is not a claim that these old receipts are
portable to arbitrary paths. New 8.2.0 qualification stays independently bound.

## Evidence and cleanup

The runner uses the committed native and module presets and eight original
executables. Both builds are disposable and run sequentially; each build is
removed after consuming its results. Only this task's clean detached worktree
is removed. Shared references, tool installations and other sessions remain.
Unexpected source is preserved for inspection instead of forced away.

Compact evidence includes commands, frontend selections, complete fixture
closures, executable/source hashes, test output and environment adjustments.
The unchanged immutable checkpoint can reuse a fully validated compact receipt;
the cache path explicitly reports that reuse. Current-runtime acceptance still
executes its 8.2.0 checks. Ordinary and optimized Python controls exercise valid
records and corrupted source/selection/error/cleanup fields, including imported
validators.

Wider 5.0.6 aggregate binding ledgers and other migration domains keep their
separate M0/M7 qualification obligations. No complete default-suite or release
claim follows from this selected routing change.

The qualified checkpoint executed 10/10 native and 8/8 module tests including
their original fixture closures. Each frontend observed 6,532 ordinary and
2,200 source cases (8,732 total). Current routing selections passed 26/26 native
and 11/11 module tests; those selections explicitly reused the validated
immutable historical receipt. They also executed the current-runtime cases and
ordinary/optimized registration and corruption controls. See the
[qualification](../../../measurements/migration/2026_11_23_rust_8_2_0/historical_inmemory_routing_qualification.json)
and [artifact lifecycle](../../../measurements/migration/2026_11_23_rust_8_2_0/historical_inmemory_artifact_lifecycle.json).
