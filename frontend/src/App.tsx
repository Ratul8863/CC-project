import { useQuery } from '@tanstack/react-query';
import { Route, Routes } from 'react-router-dom';
import { AppShell } from './layouts/AppShell';
import { WorkspacePage } from './pages/WorkspacePage';
import { LanguagePage } from './pages/LanguagePage';
import { VerificationPage } from './pages/VerificationPage';
import { AboutPage } from './pages/AboutPage';
import { api } from './services/api';

export default function App() {
  const health = useQuery({
    queryKey: ['health'],
    queryFn: () => api.health(),
    refetchInterval: 30_000,
  });
  const caps = useQuery({
    queryKey: ['capabilities'],
    queryFn: () => api.capabilities(),
    retry: false,
  });

  const version =
    (caps.data as { capabilities?: { fields?: Record<string, string> } })?.capabilities?.fields?.[
      'compiler'
    ] || undefined;

  return (
    <AppShell version={version} healthOk={health.isError ? false : health.data ? Boolean((health.data as { ok?: boolean }).ok) : null}>
      <Routes>
        <Route path="/" element={<WorkspacePage />} />
        <Route path="/language" element={<LanguagePage />} />
        <Route path="/verification" element={<VerificationPage />} />
        <Route path="/about" element={<AboutPage />} />
      </Routes>
    </AppShell>
  );
}
