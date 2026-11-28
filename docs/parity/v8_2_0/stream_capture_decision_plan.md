# Stream capture decision qualification

Continue the full M0-M7 migration against the locked Rust 8.2.0 and Generator
4.3.0 references. Resolve the changing-capability finding recorded by the
metadata statement-factory checkpoint without changing unrelated query helpers.

1. Exercise the public EntityDataService::fetch_stream entry in both runtimes.
   Use a scripted SDK diagnostics capability, independent select-log flags,
   ordinary and dynamic-field streams, and explicit stream consumption/close
   cases. Observe request debug/capture flags, provider observer presence,
   capability reads, delivered chunks and provider close counts.
2. Build the original probe as a new example in an owned copy of the exact
   locked workspace. Preserve every original Rust production/test source and
   the lockfile. Record the additive example/manifest change separately. Use
   existing dependencies, offline locked compilation and exit cleanup.
3. Run an identical, hash-bound corpus against the unmodified C++ candidate
   before changing production. Retain concrete mismatches and candidate hashes.
   A source difference alone is not behavioral qualification.
4. Preserve the stream's saved capture decision when constructing its provider
   observer. Keep ordinary query helpers' live capability checks. Reuse the
   existing observer callback and Context/privacy ownership rather than
   introducing a second logging implementation or mutable Context flag.
   Also qualify the diagnostic-source adapter's capture timing: an empty
   aggregate list must not read the capability, and nonempty diagnostic
   augmentation belongs at first execution poll, as in the locked source.
5. Re-run the shared corpus and relevant native/lifetime regressions. Qualify
   ordinary/optimized Python acceptance and imported validation helpers against
   valid and corrupt corpus/receipt/result inputs. Keep exact source replay,
   input/binary hashes, scope limits and compact cleanup evidence.

The scripted provider verifies the runtime/provider boundary; it does not
replace SQLite integration, actual dynamic-value storage, complete extension
and privacy qualification, standalone logging, HTTP/storage, generator or M7
delivery. Those requirements remain on the active migration plan.
