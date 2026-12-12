# Protected KSML object JSON

Build with `-DTEAQL_ENABLE_OBJECT_REFERENCE=ON`. Installed consumers select
`find_package(teaql_cpp REQUIRED COMPONENTS object_reference)` and link
`teaql::object_reference`. The default codec uses OpenSSL Crypto and reads
`TEAQL_SECURE_DOC_REF_KEY` once during configuration. Supply 32 random bytes
encoded as canonical padded standard Base64.

```cpp
#include <teaql/object_reference/json.hpp>

namespace ref = teaql::object_reference;
teaql::GlobalContext global;
ref::Configuration(global).enable_default().install();
teaql::UserContext user_context(global);
```

Register the native entity JSON model in the usual runtime module. For each
protected entity, give its definition the exact original KSML element name,
for example `definitions.emplace_back("OrderItem", fields, "order_item")`.
Existing generated models can attach the names before registration with
`ref::with_ksml_types(memory, generated_model, names)`, where each pair is
a runtime lookup name and its source KSML name.

Call `ref::write(user_context, item)` and
`ref::read<OrderItem>(user_context, payload)` for an existing-object operation.
The corresponding list entries are `write_many` and `read_many`. Use their
`_at` forms for a typed member of a larger DTO, passing the member's absolute
`ObjectLocation` and its original JSON text when reading. A server input policy
receives the source KSML type and absolute JSON Pointer and can choose
`ExistingOnly`, `CreateOnly` or `CreateOrExisting` at each location.

Configure an application codec with
`ref::Configuration(global).with_codec<MyCodec>(constructor_args...).install()`.
The global context owns the instance. Each codec call receives the request
context, and restored identities may carry application-specific data. Direct
codec identities use signed 64-bit id and version. Typed model hydration also
applies the native model's field types, including its unsigned ID constraint.
