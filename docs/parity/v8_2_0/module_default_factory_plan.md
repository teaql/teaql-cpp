# Destination-owned default module resources

The four-factory integration reaches a real ownership gap in
`with_checkers/into_context/en`: generated modules contain Checker borrows from
their creating UserContext. A sibling UserContext cannot accept that borrow.
The same assembly pattern also creates Behavior resources in the source scope.
Keep the original failed observation and the Context lending restriction.

Add allocator-owned default registration factories to RuntimeModule. Each
factory holds only a type-specific function pointer and canonical registry key.
Applying a module constructs its default Checker/typed adapter or Behavior in
the receiving UserContext, then installs it through the existing registry.
Copies retain the portable factory description, not a source Context borrow.
Explicit application registrations retain their existing borrow contract.

Keep last-registration precedence: an explicit registration replaces a default
factory for that entity, and a later default factory replaces the explicit
entry. Preserve source installation order, metadata, JSON/model installation,
schema/bootstrap callbacks and independent Checker/Behavior registries. No
default cache, singleton, implicit Global allocation or extended User lifetime
is introduced. Runtime mechanics qualify before changing generator adapters.

Preserve the preceding 497-owner map and exact four-owner preimages. Qualify
native destination/source deletion, repeat application, override precedence and
actual Checker/Behavior calls before emission changes. Requalify selected
sanitizer and importing consumers for changed ownership/layout. Then regenerate
the four factories through thin calls to these runtime facilities and replay
all 32 original observations and the unchanged twelve-case graph integration.
Retain historical source gates and qualify the new bounded successor and input
controls in ordinary and optimized Python.

The reopened M5 audit and complete M6/M7 remain required. A registration
factory does not make application-supplied borrowed capabilities transferable;
those still require an explicit valid owner and allocation domain.
