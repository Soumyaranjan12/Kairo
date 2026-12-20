# Kairo WASM apps

Kairo apps are authored in **C or C++** and compiled to WebAssembly. Lua is not an app runtime.

## Minimal C++ app

See `examples/hello/main.cpp`. It exports `main` and uses the WASI C library.

Compile with a WASI SDK:

```bash
clang++ --target=wasm32-wasi --sysroot="$WASI_SDK_PATH/share/wasi-sysroot" -O2 -Wl,--strip-all examples/hello/main.cpp -o main.wasm
```

Package the resulting module as:

```text
<app-id>/
  main.wasm
```

Install it under `/apps/<app-id>/main.wasm` on the device. The firmware currently supports a basic WAMR/WASI execution path with bounded file size, stack and runtime heap. The stable Kairo hardware-import SDK, app signing, package manifest validation, installation/update transactions and per-app fuel accounting are still in development; do not assume arbitrary hardware APIs are available yet.
