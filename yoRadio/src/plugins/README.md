### Directory for placing your plugins.

Create `src/plugins/<MyPlugin>/<MyPlugin>.h` and `<MyPlugin>.cpp`.
The `.cpp` file is compiled automatically and should define one global instance
using `YORADIO_REGISTER_PLUGIN(MyPlugin);`.

See `src/pluginsManager/README.md` and `examples/plugins/HelloPlugin/`.
