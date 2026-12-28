# .bsapp Dynamic Plugin SDK (v1.0.0)

Third-party applications in **BriansSoftwareiOS** are packaged as `.bsapp` directories containing a shared library (`.dylib` on macOS, `.so` on Linux/ARM64) exporting the C symbol `bsios_plugin_entry`.

## Scaffold a New App
Run the template generator with `c`, `cpp`, `rust`, or `swift`:

```sh
./scripts/new_bsapp.sh cpp WeatherClean com.example.weatherclean
```

## C ABI Contract (`abi_version = 1`)
- `bsios_plugin_entry()` returns a pointer to a static `BsAppDescriptor`.
- `on_launch(ctx)`, `on_render(ctx)`, and `on_terminate(ctx)` receive `BsAppHostContext` containing the app's `bundle_id`, isolated `container_path`, viewport dimensions, and active `ImGuiContext*`.
- Drop compiled `.bsapp` bundles into `Applications/` and tap **Scan Applications/*.bsapp** inside **OpenStore** to hot-load onto the Home Screen.
