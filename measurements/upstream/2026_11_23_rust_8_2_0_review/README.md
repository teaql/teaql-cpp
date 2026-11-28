# Rust 8.2.0 source review

Recorded on 2026-11-23. This record supports the
[C++ compatibility assessment](../../../docs/baseline_8_2_0_assessment.md).

The active reference is Rust 5.0.6 at
`fe82a18982415f1746df9a2cf7c42f5e9abdc6d3`. The reviewed target is Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The paired generator release is
4.3.0 at `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`.

[`delta.json`](delta.json) retains:

- all 821 changed paths, modes of change, old/new Git blob identities and line
  counts;
- the 135 source-review candidates under the five core/runtime/SQLite source
  trees plus the procedural macros, including embedded tests and catalog data;
- authoritative remote tag commits and intervening non-merge commit subjects;
- the observed local 8.1.0 tag difference, preserving the local checkout;
- current C++ source hashes for the ID, mutation, formatter and creation-guidance
  spot checks;
- the published Rust runtime crate's registry checksum and matching release asset
  digest, plus the paired generator's release metadata;
- the unchanged active lock identity and the explicit assessment-only scope.

Example reproduction using an existing Rust repository with the exact objects:

```bash
git -C /path/to/teaql-rs diff --numstat --no-renames \
    fe82a18982415f1746df9a2cf7c42f5e9abdc6d3 \
    ebbc6c3ef3f241e4f35f4db997944fe31853cc51
git -C /path/to/teaql-rs show \
    ebbc6c3ef3f241e4f35f4db997944fe31853cc51:releases/8.2.0.md
```

This was source and publication-metadata inspection. No runtime acceptance,
performance measurement or baseline upgrade is claimed. Existing Git objects
were reused; the retained outputs are compact documentation and JSON. The review
created no build tree, dependency checkout or disposable test executable.
