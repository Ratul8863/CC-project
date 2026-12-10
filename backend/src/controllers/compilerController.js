import * as compilerService from '../services/compilerService.js';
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

export async function health(_req, res) {
  const health = await compilerService.getToolchainHealth();
  const status = health.ok ? 200 : 503;
  res.status(status).json({ ok: health.ok, ...health });
}

export async function capabilities(_req, res) {
  const caps = await compilerService.getCapabilities();
  res.json({ ok: true, capabilities: caps });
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
  const job = await compilerService.checkSource(source);
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function analyze(req, res) {
  const source = requireSource(req);
  const job = await compilerService.analyzeSource(source);
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function compile(req, res) {
  const source = requireSource(req);
  const job = await compilerService.compileSource(source);
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({ ok: job.status === 'ok', result: compilerService.publicJobView(job) });
}

export async function run(req, res) {
  const source = requireSource(req);
  const job = await compilerService.runSource(source);
  const status = job.status === 'infrastructure_error' ? 503 : 200;
  res.status(status).json({
    ok: job.status === 'ok',
    result: compilerService.publicJobView(job),
  });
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
