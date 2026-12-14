/**
 * Request-scoped native process tracker for safe cancellation.
 * Only kills processes explicitly registered for this tracker.
 */

export function createProcessTracker() {
  const children = new Set();
  const hooks = [];
  let cancelled = false;
  let reason = null;

  return {
    get cancelled() {
      return cancelled;
    },
    get reason() {
      return reason;
    },
    add(child) {
      if (!child) return;
      if (cancelled) {
        try {
          child.kill('SIGKILL');
        } catch {
          /* ignore */
        }
        return;
      }
      children.add(child);
      const cleanup = () => children.delete(child);
      child.once('exit', cleanup);
      child.once('error', cleanup);
    },
    remove(child) {
      children.delete(child);
    },
    /** Run fn on cancel (e.g. remove a sandbox container); runs now if already cancelled. */
    onCancel(fn) {
      if (cancelled) {
        Promise.resolve().then(fn).catch(() => {});
        return;
      }
      hooks.push(fn);
    },
    cancel(why = 'cancelled') {
      cancelled = true;
      reason = why;
      for (const child of [...children]) {
        try {
          child.kill('SIGKILL');
        } catch {
          /* ignore */
        }
      }
      children.clear();
      for (const fn of hooks.splice(0)) {
        Promise.resolve().then(fn).catch(() => {});
      }
    },
  };
}
