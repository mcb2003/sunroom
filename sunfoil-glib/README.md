# Sunfoil GLib

Sunfoil GLib runs Sunfoil's windows, input and rendering within the GLib main
loop. It provides `Sunfoil::GLib::Application`, a subclass of
`Gio::Application` for applications built with Sunfoil.

## Building

- Sunfoil
- SDL3
- giomm, available through the `giomm-2.68` pkg-config module

Add this directory after Sunfoil in your CMake build and link your application
with `Sunfoil::GLib`.

## Example

The [test application](tests/application.cpp) shows how to subclass
`Sunfoil::GLib::Application` and open a Sunfoil window when it is activated.

## License

Sunfoil GLib is available under the [MIT License](LICENSE).
