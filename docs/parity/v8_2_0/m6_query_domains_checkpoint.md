# Query allocation-domain preservation

This M6 component precedes live publication integration. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_query_domains_checkpoint.json`.
It preserves the two explicit C++ allocation lifetimes; it introduces no Rust
compatibility exception and does not close M6/M7.

An actual generated request workflow first reproduces nine failed conditions:
Global ordinary copies, copy assignment, lvalue result-marker adaptation and
lvalue purpose staging allocate their new descriptions in User memory. A typed
family wrapper consequently admits mixed User/Global composition and refuses
valid Global composition. Those copies also lose explicit Global rebinding
after deletion of their original User Context.

The runtime now routes its copy constructor, lvalue `returnType` and lvalue
`purpose` through one private `copy_description` helper. It allocates through
the bound User Context in the source's already-selected User or Global domain.
Copy assignment reuses the constructor. Move paths and explicit `copyTo`,
`copyToGlobal` and `rebindGlobal` retain their existing responsibilities.
No generated artifact is edited.

The same workflow passes native and selected ASan/UBSan with leak scanning off.
It checks independent copy state, the generated family wrapper, mixed-domain
rejection, valid Global composition, explicit destination copies, actual Context
deletion and explicit Global rebinding. A Global payload does not prolong its
User binding. Both User arenas are reclaimed. The affected native EntityQuery
CTest passes, and all 2,071 handwritten C++ files are formatted and checked.

The exact preceding 481-file source state and complete runtime header preimage
are retained. A separate active successor admits only the three copy paths and
their common helper, preserving the other 480 production inputs and the preceding
request-state fixes. Direct/imported corruption controls and existing active
source/registration bindings pass under ordinary and optimized Python. Their
counts and owned-output cleanup are recorded in the evidence index. Earlier
receipts remain predecessor evidence and are not relabeled.

Live publication/resolution, complete generated roll-up adapters, modules and
installed delivery remain independent requirements under the
[runtime adapter plan](m6_runtime_adapter_plan.md).
