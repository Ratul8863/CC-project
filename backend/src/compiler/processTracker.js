/**
 * Request-scoped native process tracker for safe cancellation.
 * Only kills processes explicitly registered for this tracker.
 */

export function createProcessTracker() {
  const children = new Set();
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
    },
  };
}
