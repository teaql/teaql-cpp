# C++ application workspace

Read cpp_lib_core/ASSIST.md and the current entity/action/field help before application coding.
Report MISSING_ASSIST rather than guessing an unavailable operation.
Edit business code under cpp_app_console/; lib/ inside cpp_lib_core/ is regenerable implementation.
Generate this starter once. Regenerate only cpp-lib-core into cpp_lib_core/ to retain application edits.
Name UserContext variables user_context. Bind Q through user_context.queries<query_factory>().
Q/E/model APIs use lowerCamelCase. Execution takes only user_context and requires comment/purpose.
Save requires a business audit reason. Select complete scalar state before modifying persisted objects.
Install trusted capabilities during Context assembly; business functions receive only UserContext.
All Context results expire at close; retention requires an explicit copy to its destination scope.
Restore/check generated boundaries with python3 tools/context_markers.py --restore / --check.
Use the explicit CMake runtime selector. Public Agent Kit C++ deployment is not established by this starter.
