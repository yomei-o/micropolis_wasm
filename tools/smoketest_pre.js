// Give the headless smoke test somewhere real to write its screenshots.  The
// preloaded tile and city data still live in the virtual filesystem, so the
// node filesystem is mounted alongside it rather than replacing it.
Module.preRun = Module.preRun || [];
Module.preRun.push(function () {
  FS.mkdir('/out');
  FS.mount(NODEFS, { root: '.' }, '/out');
});
