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
    <div className="h-full overflow-auto p-4 sm:p-8">
      <div className="max-w-4xl mx-auto space-y-5 text-sm">
        <div>
          <div className="text-[10px] uppercase tracking-[0.16em] text-accent font-semibold mb-2">Evidence</div>
          <h1 className="text-2xl sm:text-3xl font-semibold tracking-tight">Test & Verification</h1>
          <p className="text-muted mt-2">
            {data?.verification?.note || 'Loading recorded CLI verification artifacts…'}
          </p>
        </div>
        {q.isError && <p className="text-[color:var(--err)]">Unable to load verification artifacts from the API.</p>}
        {summary && (
          <div className="grid grid-cols-2 md:grid-cols-4 gap-3">
            {Object.entries(summary).map(([k, v]) => (
              <div key={k} className="rounded-[var(--radius)] border border-line bg-surface p-4 shadow-panel">
                <div className="text-[10px] uppercase tracking-[0.12em] text-muted font-semibold">{k}</div>
                <div className="text-2xl font-semibold font-mono mt-2 text-accent">{v}</div>
              </div>
            ))}
          </div>
        )}
        <section>
          <h2 className="font-semibold mb-2">Linux suite tail</h2>
          <pre className="rounded-[var(--radius)] border border-line bg-surface p-4 text-xs font-mono overflow-auto whitespace-pre-wrap shadow-panel">
            {data?.verification?.evidence?.linux_tail || '—'}
          </pre>
        </section>
        <section>
          <h2 className="font-semibold mb-2">ASan suite tail</h2>
          <pre className="rounded-[var(--radius)] border border-line bg-surface p-4 text-xs font-mono overflow-auto whitespace-pre-wrap shadow-panel">
            {data?.verification?.evidence?.asan_smoke || ''}
            {'\n'}
            {data?.verification?.evidence?.asan_tail || '—'}
          </pre>
        </section>
      </div>
    </div>
  );
}
