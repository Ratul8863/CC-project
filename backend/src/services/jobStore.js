import fs from 'node:fs/promises';
import path from 'node:path';
import { config } from '../config/index.js';

const jobs = new Map();

export function getJob(jobId) {
  return jobs.get(jobId) || null;
}

export function setJob(jobId, record) {
  jobs.set(jobId, record);
  return record;
}

export function listJobs() {
  return [...jobs.values()];
}

export async function ensureJobsRoot() {
  await fs.mkdir(config.jobsDir, { recursive: true });
}

export function jobDir(jobId) {
  // Prevent path traversal: only allow UUID-like safe ids
  if (!/^[A-Za-z0-9_-]+$/.test(jobId)) {
    throw Object.assign(new Error('Invalid job id'), { status: 400, code: 'INVALID_JOB_ID' });
  }
  return path.join(config.jobsDir, jobId);
}

export async function cleanupExpiredJobs(now = Date.now()) {
  const ttl = config.jobRetentionMs;
  for (const [id, job] of jobs.entries()) {
    const created = job.createdAt || 0;
    if (now - created > ttl) {
      jobs.delete(id);
      try {
        await fs.rm(jobDir(id), { recursive: true, force: true });
      } catch {
        /* ignore */
      }
    }
  }
}

export function startJobJanitor() {
  const handle = setInterval(() => {
    cleanupExpiredJobs().catch(() => {});
  }, Math.min(60_000, Math.max(5_000, Math.floor(config.jobRetentionMs / 2))));
  if (handle.unref) handle.unref();
  return handle;
}
