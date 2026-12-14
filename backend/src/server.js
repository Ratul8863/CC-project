import { createApp } from './app.js';
import { config } from './config/index.js';
import { ensureJobsRoot, startJobJanitor } from './services/jobStore.js';

async function main() {
  await ensureJobsRoot();
  startJobJanitor();

  const app = createApp();
  const server = app.listen(config.port, config.host, () => {
    // eslint-disable-next-line no-console
    console.log(
      `C Minor Compiler Studio API listening on http://${config.host}:${config.port} (trustedLocalOnly=${config.trustedLocalOnly})`,
    );
    // eslint-disable-next-line no-console
    console.log(
      config.executor === 'docker'
        ? `Executor: docker sandbox (image ${config.runnerImage}, ${config.sandbox.memoryMb} MiB, ${config.sandbox.cpus} CPU, ${config.sandbox.pids} PIDs, no network)`
        : config.executor === 'remote'
          ? `Executor: remote runner sidecar (${config.runnerUrl})`
          : `Executor: local (${config.allowUnsandboxedRun ? 'UNSANDBOXED program execution enabled' : 'program execution disabled: Docker unavailable'})`,
    );
  });

  const shutdown = () => {
    server.close(() => process.exit(0));
  };
  process.on('SIGINT', shutdown);
  process.on('SIGTERM', shutdown);
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
