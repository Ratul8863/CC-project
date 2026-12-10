import { useQuery } from '@tanstack/react-query';
import { api } from '../services/api';

export function VerificationPage() {
  const q = useQuery({ queryKey: ['tests-summary'], queryFn: () => api.testsSummary() });
  const data = q.data as {
    verification?: {
      note?: string;
      summary?: Record<string, number>;
      evidence?: { linux_tail?: string; asan_tail?: string; asan_smoke?: string };
    };
  };

  const summary = data?.verification?.summary;

  return (
    <div className="h-full overflow-auto p-6 max-w-4xl mx-auto space-y-4 text-sm">
      <h1 className="text-xl font-semibold">Test & Verification</h1>
      <p className="text-muted">{data?.verification?.note || 'Loading recorded CLI verification artifacts…'}</p>
      {q.isError && <p className="text-[color:var(--err)]">Unable to load verification artifacts from the API.</p>}
      {summary && (
        <div className="grid grid-cols-2 md:grid-cols-4 gap-3">
          {Object.entries(summary).map(([k, v]) => (
            <div key={k} className="border border-line bg-surface p-3">
              <div className="text-muted text-xs uppercase">{k}</div>
              <div className="text-lg font-semibold font-mono">{v}</div>
            </div>
          ))}
        </div>
      )}
      <section>
        <h2 className="font-semibold mb-2">Linux suite tail</h2>
        <pre className="border border-line bg-surface p-3 text-xs font-mono overflow-auto whitespace-pre-wrap">
          {data?.verification?.evidence?.linux_tail || '—'}
        </pre>
      </section>
      <section>
        <h2 className="font-semibold mb-2">ASan suite tail (optional quality gate)</h2>
        <pre className="border border-line bg-surface p-3 text-xs font-mono overflow-auto whitespace-pre-wrap">
          {data?.verification?.evidence?.asan_smoke || ''}
          {'\n'}
          {data?.verification?.evidence?.asan_tail || '—'}
        </pre>
      </section>
    </div>
  );
}
