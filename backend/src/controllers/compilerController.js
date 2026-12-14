import * as compilerService from '../services/compilerService.js';
import { createProcessTracker } from '../compiler/processTracker.js';
import { AppError } from '../utils/errors.js';

function requireSource(req) {
  const source = req.body?.source;
  if (typeof source !== 'string') {
    throw new AppError('JSON body must include string field "source"', {
      status: 400,
      code: 'INVALID_REQUEST',
    });
  }
  return source;
}

function requireLang(req) {
  return compilerService.validateLang(req.body?.lang);
}

/**
 * Cancel only this request's tracked children when the client disconnects
 * before the response is finished. Does not affect other concurrent jobs.
 */
function attachRequestCancel(req, res, tracker) {
  let done = false;
  const onClose = () => {
    if (!done && !res.writableEnded) {
      tracker.cancel('client_aborted');
    }
  };
  // Listen on the response: in current Node, req 'close' fires as soon as the request
  // body has been consumed (before this handler runs), so it never signals a disconnect.
  res.on('close', onClose);
  return () => {
    done = true;
    res.off('close', onClose);
  };
}

export async function health(_req, res) {
  const health = await compilerService.getToolchainHealth();
  const status = health.ok ? 200 : 503;
  res.status(status).json({ ok: health.ok, ...health });
}

export async function capabilities(req, res) {
  const lang = compilerService.validateLang(req.query?.lang);
  const caps = await compilerService.getCapabilities(lang);
  res.json({
    ok: true,
    capabilities: caps,
    languages: compilerService.LANGS,
    executor: caps.executor,
    languageNotes: compilerService.languageNotes(lang),
  });
}

export async function examples(_req, res) {
  const items = await compilerService.listExamples();
  res.json({ ok: true, examples: items });
}

export async function exampleById(req, res) {
  const item = await compilerService.getExample(req.params.id);
  res.json({ ok: true, example: item });
}

export async function check(req, res) {
  const source = requireSource(req);
  const lang = requireLang(req);
  const job = await compilerService.checkSource(source, { lang });
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function analyze(req, res) {
  const source = requireSource(req);
  const lang = requireLang(req);
  const job = await compilerService.analyzeSource(source, { lang });
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function compile(req, res) {
  const source = requireSource(req);
  const lang = requireLang(req);
  const job = await compilerService.compileSource(source, { lang });
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function run(req, res) {
  const source = requireSource(req);
  const lang = requireLang(req);
  const stdin = compilerService.validateStdin(req.body?.stdin);
  const tracker = createProcessTracker();
  const detach = attachRequestCancel(req, res, tracker);
  try {
    const job = await compilerService.runSource(source, { tracker, lang, stdin });
    const status = job.status === 'infrastructure_error' ? 503 : 200;
    // `ok` = compile+link+run pipeline completed without infrastructure failure.
    // Program exit code is independent and lives on result.runtimeExit / execution.
    const pipelineOk = job.status === 'ok';
    res.status(status).json({
      ok: pipelineOk,
      requestCompleted: true,
      cancelled: job.status === 'cancelled',
      result: compilerService.publicJobView(job),
    });
  } finally {
    detach();
  }
}

export async function artifact(req, res) {
  const { jobId, type } = req.params;
  const art = await compilerService.getArtifact(jobId, type);
  const mime =
    type === 'executable'
      ? 'application/octet-stream'
      : type === 'object'
        ? 'application/octet-stream'
        : 'text/plain; charset=utf-8';
  res.setHeader('Content-Type', mime);
  res.setHeader('Content-Disposition', `attachment; filename="${art.filename}"`);
  res.setHeader('X-Job-Id', art.jobId);
  res.send(art.data);
}

export async function testsSummary(_req, res) {
  const summary = await compilerService.getTestsSummary();
  res.json({ ok: true, verification: summary });
}
