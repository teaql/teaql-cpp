# Generated C++ application rules

Start with ASSIST.md, then load only `assist/<entity>/<action>.md` for the next operation. Use the model/field index for exact writable field and relation APIs. Do not edit generated headers.
Load assist/<entity>/fields/<field>.md for exact field help; use assist/runtime/ for schema, diagnostics and trusted assembly.
Create auto Q = user_context.queries<query_factory>(); entries take no context argument.
Application Q/E/model methods use lowerCamelCase; runtime protocols keep snake_case.
Allocate through UserContext; call setup(UserContext&) before execution.
Name UserContext variables and parameters user_context; use descriptive variants for multiple contexts. Do not abbreviate them to user.
Queries require nonblank purpose and comment. Saving requires audit_as(reason).
Execution receives only UserContext. Results and expression borrows expire with it.

## Install the C++ dependencies

The published Conan 2.35 package uses Linux x86_64, Clang 23, C++20,
libstdc++11 and Debug. Activate the
[TeaQL C++ 0.2.0 native toolchain](https://github.com/teaql/teaql-cpp/blob/0.2.0/docs/development_toolchain.md)
before configuring the project. The runtime package brings SQLite transitively.

From this directory, configure the Conan remote once and install the published binaries.

```sh
conan remote add teaql https://nexus.teaql.io/repository/conan-hosted/conan
conan install . -r teaql --build=never -pr:h profiles/linux-x86_64-clang23-debug -pr:b profiles/linux-x86_64-clang23-debug -of build/conan
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=conan/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

When the Registry requires authentication, run `conan remote login teaql USERNAME`
and enter the Registry access token at the password prompt.
