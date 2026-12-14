import type { ApiEnvelope, CompileResult } from '../types/compiler';
import type { LangMode } from '../utils/language';

const API_BASE = import.meta.env.VITE_API_URL || '';

async function request<T>(path: string, init?: RequestInit, signal?: AbortSignal): Promise<T> {
  const res = await fetch(`${API_BASE}${path}`, {
    ...init,
    signal,
    headers: {
      ...(init?.body ? { 'Content-Type': 'application/json' } : {}),
      ...(init?.headers || {}),
    },
  });
  const data = await res.json().catch(() => ({}));
  if (!res.ok && data?.error) {
    const err = new Error(data.error.message || res.statusText) as Error & {
      code?: string;
      status?: number;
    };
    err.code = data.error.code;
    err.status = res.status;
    throw err;
  }
  if (!res.ok) {
    throw Object.assign(new Error(`HTTP ${res.status}`), { status: res.status });
  }
  return data as T;
}

export interface ExampleItem {
  id: string;
  title: string;
  file: string;
  tags: string[];
  available: boolean;
  /** Language of the example; older backends omit it (treated as C Minor). */
  lang?: LangMode;
  /** Optional sample standard input for the example. */
  stdin?: string;
}

export interface ExampleDetail {
  id: string;
  title: string;
  source: string;
  lang?: LangMode;
  stdin?: string;
}

function body(source: string, lang: LangMode, stdin?: string): string {
  return JSON.stringify(stdin === undefined ? { source, lang } : { source, lang, stdin });
}

export const api = {
  health: (signal?: AbortSignal) => request('/api/health', undefined, signal),
  capabilities: (signal?: AbortSignal) => request('/api/compiler/capabilities', undefined, signal),
  examples: (signal?: AbortSignal) =>
    request<{ ok: boolean; examples: ExampleItem[] }>('/api/compiler/examples', undefined, signal),
  example: (id: string, signal?: AbortSignal) =>
    request<{ ok: boolean; example: ExampleDetail }>(
      `/api/compiler/examples/${encodeURIComponent(id)}`,
      undefined,
      signal,
    ),
  check: (source: string, lang: LangMode, signal?: AbortSignal) =>
    request<ApiEnvelope<CompileResult>>(
      '/api/compiler/check',
      { method: 'POST', body: body(source, lang) },
      signal,
    ),
  analyze: (source: string, lang: LangMode, signal?: AbortSignal) =>
    request<ApiEnvelope<CompileResult>>(
      '/api/compiler/analyze',
      { method: 'POST', body: body(source, lang) },
      signal,
    ),
  compile: (source: string, lang: LangMode, signal?: AbortSignal) =>
    request<ApiEnvelope<CompileResult>>(
      '/api/compiler/compile',
      { method: 'POST', body: body(source, lang) },
      signal,
    ),
  run: (source: string, lang: LangMode, stdin: string, signal?: AbortSignal) =>
    request<ApiEnvelope<CompileResult>>(
      '/api/compiler/run',
      { method: 'POST', body: body(source, lang, stdin) },
      signal,
    ),
  testsSummary: (signal?: AbortSignal) => request('/api/compiler/tests/summary', undefined, signal),
  artifactUrl: (jobId: string, type: string) =>
    `${API_BASE}/api/compiler/artifacts/${encodeURIComponent(jobId)}/${encodeURIComponent(type)}`,
};
