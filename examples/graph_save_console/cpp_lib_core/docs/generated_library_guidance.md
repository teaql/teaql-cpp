# Generated library boundary

Use AGENTS.md, ASSIST.md and progressive assist/ guidance for application API discovery.
The lib/ directory is regenerable implementation. Do not read it to discover APIs or edit it.
Keep business source in the separate editable cpp_app_console/ workspace.
CMake requires teaql_cpp 0.2.0; local source selection belongs to the consumer.
The public 0.1.0 runtime does not provide this migration's API contract.
Restore lib/.agent-no-read.md after regeneration using context-markers.json.
That manifest uses the local C++ schema; it does not claim universal host enforcement.
