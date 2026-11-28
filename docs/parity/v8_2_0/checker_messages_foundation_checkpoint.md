# Checker catalog and presentation foundation checkpoint

This qualifies the public catalog/presentation foundation in
`checker_message_runtime_plan.md`. It does not complete the message runtime,
the reopened M5 exit, generated graph Save acceptance or M6/M7.

## Runtime responsibilities

The independent `teaql::checker_messages` namespace provides compiled data-only
templates, immutable message catalogs, passive presentation models, resolved
presentations, shape selection, warning codes and exact portable UInt128
ordinals. Strict configuration parsing reuses the existing ordered JSON node
and shared lexer; duplicate keys reject before a map can overwrite them. It
does not use entity-wire numeric conversion or add a parser dependency.

Template admission retains allowed/required arguments, escaped braces, explicit
shape requirements, custom location patterns and locale-alias collision checks.
Model admission retains canonical fields and explicit aliases, labels,
classifiers, relation target identities, revision and atomic merge. Presentation
retains one/two/deep decisions, relocation, nested selectors, locale fallback,
safe labels and deterministic warnings. No entity graph or implicit database
access is involved.

An extracted immutable program table preserves all 270 original rule templates,
15 location patterns and 60 presentation words. The extraction tool reproduces
the exact locked data and its source hashes. This table alone is excluded from
formatting. Parsed configuration, compiled application templates and paths use
their explicit allocation destination; there is no singleton or allocated global
catalog cache.

## C++ lifetime adaptation

Passive models and catalogs are immutable after construction. Presentation
capture requires a managed model. A presentation wrapper borrows a registered
Context-owned payload and has a trivial destructor: actual Context deletion
invalidates access without making wrapper destruction access reclaimed memory.
Destroying the managed model invalidates dependent presentations independently.

Explicit destination copies retain complete paths, aliases, labels, templates
and nested strings. Shorter-lived model metadata is copied into the destination
when it cannot lend there. Global allocation remains available through the
UserContext proxy. Global reference IDs still require explicit `rebind_global`
in a new UserContext; retaining the payload does not preserve an expired access
reference. Ordinary owning catalog/model/selection values must be destroyed
before their allocation Context closes.

## Executed acceptance

The unchanged-original public corpus contains 253 complete observations:
143 presentations, 27 selections, 37 ordinals, 24 catalog parses and 22 model
parses/merges. Native C++, selected ASan/UBSan and an actual `import teaql_runtime`
consumer each match every observation without normalization. The source covers
all fifteen locales, aliases, malformed configurations and maximum ordinal and
selector positions. The built-in data is separately reproduced byte for byte.

Native and selected sanitizer lifetime workflows exercise actual UserContext
deletion, managed-model destruction, rejected stack-model capture, relocation,
Global/sibling destination copies, complete nested allocator propagation and
explicit Global-reference rebinding. Default PMR allocation is disabled in
these consumers. Leak scanning is disabled. Four rebuilt native legacy
Checker/I18n/generated regressions pass.

The bounded source transition adds five owners and changes only public header
and module registrations among the preceding 489 production inputs. Every
existing production function body remains unchanged. The complete current set
contains 494 inputs. Thirty-six direct/imported source/binding refusals and
sixteen data-extraction refusals pass in each Python mode. Existing current
binding controls retain all 716 acceptance inputs and reject 24 alterations per
mode. The ten active runners select the explicit new source guard; historical
guards stay unchanged. New binding wrappers preserve the four existing source
validation function bodies exactly, verified through their retained preimage.

Formatting applies/checks 2,119 handwritten files. Structural path verification
and the 1,774-name seven-module export/lookup catalog pass independently of the
semantic comparisons. No MIPS or physical-router execution is claimed.

## Diagnostics, artifacts and remaining work

Initial failed attempts remain separate: a new implementation struct was placed
inside an anonymous namespace; the first lifetime fixture omitted explicit
Global-reference rebinding; the binding adapter initially omitted predecessor
helpers and the two new export registrations; and one control fixture looked
for a CMake checksum in the wrong historical manifest. The retained GDB trace
proves the lifetime fixture hit the existing closed-reference check. Corrected
controls use the explicit CMake predecessor and exact new registration wrappers.
None of these failures is waived as a compatibility exception.

Consumed task-owned binaries and the diagnostic executable remove 79,898,120
bytes. Stable native, sanitize and module directories are reused; no extra
generated domain copies, shared-cache cleanup or other-session changes occur.

Next is the replaceable renderer protocol and retained projected rendering state,
Context catalog/model/renderer assembly, direct/graph origin integration, legacy
override ordering, safe repeated rendering and sensitive-value projection. Then
emit current generated passive model metadata and replay all twelve graph Save
records. The previously observed child-bound sentence difference remains open
until that integration passes; this foundation does not redirect the old I18n
entry point by itself. Complete inherited/Business-ID/configuration, E and
installed/module delivery obligations remain on the original migration plan.
