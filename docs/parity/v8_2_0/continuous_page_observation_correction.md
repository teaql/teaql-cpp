# Preserve continuous-page fallback observations after cursor warmup

This task-qualified native correction is separate from the 0.2.0 public package
and the completed Rust 8.2.0 migration handoff. It does not republish a runtime,
rewrite the seven accepted historical exceptions, or claim another full native,
module, sanitizer or MIPS qualification.

The unchanged documentation School catalog ran all 34 cases through the public
0.2.0 binary. It matched 33 and failed `continuous-cache-miss`: the first cold
nonzero-offset page reported `OFFSET_FALLBACK:FIRST_PAGE` instead of the required
`OFFSET_FALLBACK:CACHE_MISS`. Its actual rows, exact count and following cursor
seek matched. The original FAIL and expected values are retained in the
[evidence receipt](../../evidence/2026-12-04-page-observation/receipt.json).

The locked Rust source at ebbc6c3 has the same behavior: prepare observes the
cache miss, then successful cursor storage overwrites it with FIRST_PAGE.
Preserving that reference does not require reporting a false canonical PASS.
This correction explicitly goes beyond that one reference observation; it does
not change query membership, ordering, count, SQL slices, cursor boundaries,
expiry, owner binding or store-failure decisions.

`EntityRowsOperation` now retains its own static plan literal and uses it when
successful cursor warmup finishes. An optimized request still reports CURSOR_SEEK;
a write failure still reports STORE_UNAVAILABLE. This also prevents nested work
from erasing the operation's reason. No new Context allocation or shared owner
is introduced.

A new current regression is registered independently of sealed historical
pagination drivers. The identical final regression source fails against the
public package and passes against the corrected native source. It requires the
exact cold row, preserved nonzero SQL offset, cache-miss plan, next row, seek
plan, reset SQL offset and exact boundary predicate. Both requests keep the same
purpose: the locked fingerprint retains purpose, so changing it selects a
different query identity. The initial test's different-purpose failure is kept
in the task's full diagnostics; no expected seek assertion was deleted.

The corrected source was built using the native preset and installed through
CMake into an isolated task-owned prefix. The generated School library remains
unchanged. A second consumer links only that installed source candidate and the
same SQLite 3.53.2 dependency. All **34/34 original cases**, **20 commands** and
**16 read-only database checks** pass, including both entity transactions and
synchronized same/distinct-row process writes. Ordinary and optimized Python
corruption controls remain active. The package's version label is still 0.2.0;
the source identity and install path distinguish this candidate from Conan.

`TEAQL_RUNTIME_MODE=release` in that generated consumer means installed-package
selection. It is not itself proof of public Conan provenance. The documentation
published-binary runner still requires exact remote recipe/package revisions,
ABI and an installed path inside its registered Conan cache, and rejects source
substitution. See `candidate-identity.json` for all six static archive hashes and
the installed runtime header hash; the seven logical packages include a
header-only async target.

Validation retained here: the new direct native regression, 34-case School
consumer, exact installation/source identities, pinned formatter check and
module/source path provenance. Full build diagnostics retain existing Decimal
initializer warnings and the initial missing provider-header target dependency;
the test target now links the same provider interface its fixture includes.
The default historical gates stayed enabled. Their byte-exact evidence tree and
exact old/current reference commits were prepared using the committed tooling.
The ownership check is structural provenance, not a new full semantic parity run.
