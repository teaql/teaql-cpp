# Current generated graph Save console

This retained application uses Generator 4.3.0 and Rust 8.2.0 at the exact
`migration_targets.lock.json` commits. Its C++ runtime requirement is the
unpublished 0.2.0 candidate. The generated library remains unchanged from its
formal compiler job; application source and tests are editable.

The two application tests are `teaql_console_smoke` and `teaql_domain_graph`.
The second executes twelve complete graph scenarios: mixed additions, updates
and deletion; Checker/Fix and Policy; stale rejection; rollback; and committed
audit-delivery failures. The intentional failures are expected test outcomes.
Every result, callback, audit and stored row is compared with the retained
original-qualified baseline. Fixture SQL only seeds data and injects provider
failures; business changes use the generated runtime.

The [migration checkpoint](../../docs/parity/v8_2_0/m6_domain_workspace_checkpoint.md)
records successful source and isolated installed-candidate execution. The older
five handwritten examples and their historical SDK remain available alongside
this application.

This starter uses SQLite and the local C++ generation extension. Read AGENTS.md and
cpp_lib_core/ASSIST.md before implementing an operation. src/business.hpp provides
a bounded Q read, explicit E access and callback-based audited update. The smoke test
exercises a no-op Save; it is not a business-rule or authorization acceptance suite.

Models remain readable. cpp_lib_core/lib/ is regenerated; cpp_app_console/ is editable.
Generate cpp-app-console once. Later generate cpp-lib-core into cpp_lib_core/ only,
then restore and check markers. Do not regenerate the starter over application edits.

Use the runtime checkout's qualified toolchain. From this directory in Bash:

```bash
set -e
runtime_root="$(cd ../.. && pwd)"
source "$runtime_root/scripts/toolchains/activate.sh"
python3 tools/context_markers.py --check
cmake -S . -B build -G Ninja -DTEAQL_RUNTIME_MODE=workspace \
  -DTEAQL_RUNTIME_SOURCE="$runtime_root" \
  -DCMAKE_TOOLCHAIN_FILE="$runtime_root/scripts/toolchains/clang_native.cmake" \
  -DSQLite3_INCLUDE_DIR="$runtime_root/.tools/toolchains/sqlite-3.53.2/include" \
  -DSQLite3_LIBRARY="$runtime_root/.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a"
cmake --build build --target teaql_console teaql_console_smoke teaql_domain_graph --parallel 4
ctest --test-dir build --output-on-failure --no-tests=error
./build/cpp_app_console/teaql_console
```

teaql-workspace.yaml uses a JSON subset of YAML and the local C++ schema. CMake
reads it without an additional parser. Cache flags select a different runtime mode;
runtime_selection.json records the actual source commit/dirty state or package directory.
The public Agent Kit resolver has not been extended by generating these files.

For an installed candidate use a fresh build directory and -DTEAQL_RUNTIME_MODE=release
with -Dteaql_cpp_DIR=/prefix/lib/cmake/teaql_cpp. Do not set TEAQL_RUNTIME_SOURCE in
release mode. The required C++ version is 0.2.0, independent of Rust 8.2.0; this source
migration has not published that package. The 0.1.0 release cannot satisfy this contract.

After library regeneration run python3 tools/context_markers.py --restore, then --check.
Marker guidance is a boundary declaration; enforcement depends on the configured agent host.

Tests create fresh in-memory SQLite databases and require no database server or
generator. Source generation remains a development step. This example does not
establish application-specific authorization, public generation-service/Agent
Kit deployment, a published 0.2.0 runtime or physical-router execution.
