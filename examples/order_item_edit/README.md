# Edit an order line

Run this native console application from the repository root with a C++20 compiler,
CMake 4.4 or later, and the SQLite and OpenSSL development libraries installed.

```sh
cmake -S examples/order_item_edit -B build/order_item_edit
cmake --build build/order_item_edit --target order_item_edit
./build/order_item_edit/order_item_edit
```

The demo loads an existing order line with quantity 2. It prints the protected
response, passes the customer's edited quantity and original `_secureDocRef`
back to the order desk, checks the stored ID and version, then prints the saved
line with a fresh reference. The default requested quantity is 5. To order nine
units, run `./build/order_item_edit/order_item_edit 9`.

Each launch starts with a new in-memory order and a random key. Set
`TEAQL_SECURE_DOC_REF_KEY` to a Base64-encoded 32-byte key to supply your own.
