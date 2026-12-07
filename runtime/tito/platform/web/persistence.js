Module.preRun = Module.preRun || [];
// Coalesce saves and finish each sync before starting the next one.
(function () {
  var pending = false, dirty = false;
  function flush() {
    dirty = false;
    FS.syncfs(false, function (error) {
      if (error) console.error('Cannot persist progress:', error);
      if (dirty) setTimeout(flush, 0);
      else pending = false;
    });
  }
  Module.titoSyncProgress = function () {
    dirty = true;
    if (!pending) {
      pending = true;
      setTimeout(flush, 0);
    }
  };
})();
Module.preRun.push(function () {
  FS.mkdirTree('/save');
  FS.mount(IDBFS, {}, '/save');
  addRunDependency('tito-progress');
  FS.syncfs(true, function (error) {
    if (error) console.warn('Progress storage is unavailable:', error);
    removeRunDependency('tito-progress');
  });
});
