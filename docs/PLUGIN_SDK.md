# Writing a .bsapp plugin

A plugin is a folder, `Applications/<Name>.bsapp`, holding a shared library and a `Manifest.json`.

```bash
./scripts/new_bsapp.sh rust Hello com.example.hello   # c, cpp, rust or swift
./scripts/build_bsapp.sh Hello
./build/bsios_sim                                     # or tap Scan in OpenStore
```

C and C++ plugins are also built by the normal CMake build. Rust needs `rustc`; Swift needs `swiftc`.

## The ABI (version 2)

The library exports one C function, `bsios_plugin_entry`, returning a pointer to a `BsAppDescriptor` that stays valid forever. [`sdk/include/bsapp.h`](../sdk/include/bsapp.h) has the declarations.

| Callback | When |
|---|---|
| `on_launch` | The app is opened and was not already running |
| `on_render` | Every frame while it is on screen |
| `on_terminate` | Its card is closed or drops out of the open apps, or the system shuts down |

Each gets a `BsAppHostContext`: the bundle id, a private folder (`container_path`), the space available, and `ui`, a table of drawing calls (`heading`, `text`, `button`, `checkbox`, `slider`, `separator`, `same_line`). Call them only from `on_render`. C++ plugins can also use Dear ImGui directly after `ImGui::SetCurrentContext(ctx->imgui_context)`.

`abi_version` 1 plugins still load. They must not read `ctx->ui`.

## Manifest.json

```json
{
  "bundle_id": "com.example.hello",
  "display_name": "Hello",
  "version": "1.0.0",
  "entitlements": []
}
```

`bundle_id` must match the one in the descriptor. `entitlements` are shown to the user in OpenStore, but are not enforced.

## Limits

- Plugins run inside the system process with its full rights. Only install ones you trust.
- The ARM64 image is statically linked and cannot load plugins. It includes Calculator and Weather, compiled in.
- A plugin stays loaded until the system exits, so restart the simulator after rebuilding one.
