import { useState } from 'react';
import { Link, NavLink } from 'react-router-dom';
import { BookOpen, Cpu, Info, Menu, Moon, Sun, TerminalSquare, X } from 'lucide-react';
import { useTheme } from '../hooks/useTheme';

const NAV = [
  { to: '/', label: 'Workspace', end: true as const, icon: TerminalSquare },
  { to: '/language', label: 'Language', icon: BookOpen },
  { to: '/verification', label: 'Verification', icon: Cpu },
  { to: '/about', label: 'About', icon: Info },
];

export function AppShell({
  children,
  version,
  healthOk,
}: {
  children: React.ReactNode;
  version?: string;
  healthOk?: boolean | null;
}) {
  const { theme, toggle } = useTheme();
  const [menuOpen, setMenuOpen] = useState(false);

  const linkClass = ({ isActive }: { isActive: boolean }) =>
    `px-3 py-2 text-[13px] rounded-lg transition ${
      isActive
        ? 'bg-[var(--accent-soft)] text-accent font-semibold'
        : 'text-muted hover:text-ink hover:bg-[var(--surface-2)]'
    }`;

  return (
    <div className="studio-shell">
      <header className="glass-header shrink-0 sticky top-0 z-40">
        <div className="h-14 px-3 sm:px-5 flex items-center gap-3">
          <button
            type="button"
            className="md:hidden toolbar-btn !px-2.5"
            aria-label="Open menu"
            onClick={() => setMenuOpen(true)}
          >
            <Menu size={17} />
          </button>

          <Link to="/" className="flex items-center gap-3 min-w-0 group">
            <span className="brand-mark group-hover:scale-[1.03] transition">
              <TerminalSquare size={17} strokeWidth={2.25} />
            </span>
            <span className="min-w-0">
              <span className="block text-[13px] sm:text-[15px] font-semibold tracking-tight leading-none truncate">
                C Minor Compiler Studio
              </span>
              <span className="hidden sm:block text-[11px] text-muted mt-1 leading-none truncate">
                Interactive compiler construction environment
              </span>
            </span>
          </Link>

          <nav className="hidden md:flex items-center gap-0.5 ml-1 lg:ml-8 p-1 rounded-xl bg-[var(--surface-2)]/70 border border-line">
            {NAV.map((item) => (
              <NavLink key={item.to} to={item.to} end={'end' in item ? item.end : false} className={linkClass}>
                <span className="inline-flex items-center gap-1.5">
                  <item.icon size={14} />
                  <span className="hidden lg:inline">{item.label}</span>
                </span>
              </NavLink>
            ))}
          </nav>

          <div className="ml-auto flex items-center gap-2 sm:gap-3">
            <span className="hidden xl:inline text-[11px] font-mono text-muted border border-line rounded-md px-2 py-1 bg-[var(--surface-2)]">
              {version || 'cminorcc'}
            </span>
            <span
              className={`status-pill ${
                healthOk === true
                  ? 'text-[color:var(--ok)] bg-[var(--ok-soft)] border-transparent'
                  : healthOk === false
                    ? 'text-[color:var(--err)] bg-[var(--err-soft)] border-transparent'
                    : 'bg-[var(--surface-2)] text-muted'
              }`}
            >
              <span className="relative flex h-2 w-2">
                <span
                  className={`absolute inline-flex h-full w-full rounded-full opacity-60 ${
                    healthOk === true ? 'bg-[color:var(--ok)] animate-ping' : 'bg-current'
                  }`}
                />
                <span className="relative inline-flex rounded-full h-2 w-2 bg-current" />
              </span>
              <span className="hidden sm:inline">
                {healthOk === true ? 'Toolchain live' : healthOk === false ? 'Offline' : 'Connecting'}
              </span>
            </span>
            <button type="button" onClick={toggle} className="toolbar-btn !px-2.5" aria-label="Toggle theme">
              {theme === 'dark' ? <Sun size={15} /> : <Moon size={15} />}
            </button>
          </div>
        </div>
      </header>

      {menuOpen && (
        <div className="md:hidden fixed inset-0 z-50">
          <button
            type="button"
            className="absolute inset-0 bg-black/50 backdrop-blur-[2px]"
            aria-label="Close menu"
            onClick={() => setMenuOpen(false)}
          />
          <aside className="absolute left-0 top-0 h-full w-[min(19rem,88vw)] bg-surface border-r border-line p-4 shadow-lift flex flex-col gap-1.5 animate-[slideIn_.2s_ease]">
            <div className="flex items-center justify-between mb-3 px-1">
              <div>
                <div className="text-sm font-semibold">Navigate</div>
                <div className="text-[11px] text-muted">Studio pages</div>
              </div>
              <button type="button" className="toolbar-btn !px-2" onClick={() => setMenuOpen(false)} aria-label="Close">
                <X size={15} />
              </button>
            </div>
            {NAV.map((item) => (
              <NavLink
                key={item.to}
                to={item.to}
                end={'end' in item ? item.end : false}
                className={linkClass}
                onClick={() => setMenuOpen(false)}
              >
                <span className="inline-flex items-center gap-2.5">
                  <item.icon size={16} />
                  {item.label}
                </span>
              </NavLink>
            ))}
          </aside>
        </div>
      )}

      <main className="flex-1 min-h-0">{children}</main>

      <style>{`
        @keyframes slideIn {
          from { transform: translateX(-12px); opacity: 0; }
          to { transform: translateX(0); opacity: 1; }
        }
      `}</style>
    </div>
  );
}
