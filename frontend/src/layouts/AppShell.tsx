import { Link, NavLink } from 'react-router-dom';
import { BookOpen, Cpu, Info, Moon, Sun, TerminalSquare } from 'lucide-react';
import { useTheme } from '../hooks/useTheme';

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

  const linkClass = ({ isActive }: { isActive: boolean }) =>
    `px-3 py-1.5 text-sm ${isActive ? 'text-accent border-b-2 border-accent' : 'text-muted hover:text-ink'}`;

  return (
    <div className="h-full flex flex-col">
      <header className="h-12 border-b border-line bg-surface flex items-center gap-4 px-4 shrink-0">
        <Link to="/" className="flex items-center gap-2 min-w-0">
          <TerminalSquare className="text-accent" size={20} />
          <div className="min-w-0">
            <div className="text-sm font-semibold leading-tight truncate">C Minor Compiler Studio</div>
            <div className="text-[11px] text-muted leading-tight truncate">
              An Interactive Compiler Construction Environment
            </div>
          </div>
        </Link>
        <nav className="flex items-center gap-1 ml-4">
          <NavLink to="/" end className={linkClass}>
            Workspace
          </NavLink>
          <NavLink to="/language" className={linkClass}>
            <span className="inline-flex items-center gap-1">
              <BookOpen size={14} /> Language
            </span>
          </NavLink>
          <NavLink to="/verification" className={linkClass}>
            <span className="inline-flex items-center gap-1">
              <Cpu size={14} /> Verification
            </span>
          </NavLink>
          <NavLink to="/about" className={linkClass}>
            <span className="inline-flex items-center gap-1">
              <Info size={14} /> About
            </span>
          </NavLink>
        </nav>
        <div className="ml-auto flex items-center gap-3 text-xs text-muted">
          <span className="hidden sm:inline">{version || 'cminorcc'}</span>
          <span
            className={`inline-flex items-center gap-1 ${
              healthOk === true ? 'text-[color:var(--ok)]' : healthOk === false ? 'text-[color:var(--err)]' : ''
            }`}
          >
            <span className="w-2 h-2 rounded-full bg-current" />
            {healthOk === true ? 'Toolchain connected' : healthOk === false ? 'Toolchain unavailable' : 'Checking…'}
          </span>
          <button
            type="button"
            onClick={toggle}
            className="p-1.5 border border-line hover:bg-canvas"
            aria-label="Toggle theme"
          >
            {theme === 'dark' ? <Sun size={16} /> : <Moon size={16} />}
          </button>
        </div>
      </header>
      <main className="flex-1 min-h-0">{children}</main>
    </div>
  );
}
