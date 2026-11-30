import { useCallback, useEffect, useRef, useState } from 'react';
import { Choice, Toggle } from './controls';
import type { Config, Engine, EngineState } from './engine';
import { changedValues, currentValue, type Draft, type Language, pickLanguage, translator } from './model';
import { LOOKS, type Look } from './looks';
import { Pc } from './pages/Pc';
import { Preferences } from './pages/Preferences';
import { Safety } from './pages/Safety';
import { type WidgetSettings, Widgets } from './pages/Widgets';
import { Wizard } from './pages/Wizard';
import { Preview } from './Preview';

interface Props {
  engine: Engine;
  systemLanguage: string;
  pollMs?: number;
}

type Tab = 'looks' | 'taskbar' | 'theme' | 'widgets' | 'pc' | 'safety' | 'preferences';

export function App({ engine, systemLanguage, pollMs = 500 }: Props) {
  const [state, setState] = useState<EngineState | null>(null);
  const [config, setConfig] = useState<Config | null>(null);
  const [draft, setDraft] = useState<Draft>({});
  const [widgetDraft, setWidgetDraft] = useState<WidgetSettings | null>(null);
  // Widgets as they were before an Apply that is still waiting for Keep.
  const widgetsBefore = useRef<WidgetSettings | null>(null);
  const [tab, setTab] = useState<Tab>('taskbar');
  const [offline, setOffline] = useState(false);
  const [applyFailed, setApplyFailed] = useState(false);
  const [busy, setBusy] = useState(false);

  const language = pickLanguage(config?.language ?? '', systemLanguage);
  const t = translator(language);

  const refresh = useCallback(async () => {
    try {
      const reply = await engine.send('getState');
      if (!reply.ok) throw new Error(reply.error);
      setState(reply as unknown as EngineState);
      setOffline(false);
    } catch {
      setOffline(true);
    }
  }, [engine]);

  const load = useCallback(async () => {
    try {
      const reply = await engine.send('getConfig');
      if (!reply.ok) throw new Error(reply.error);
      setConfig(reply.config as Config);
      await refresh();
    } catch {
      setOffline(true);
    }
  }, [engine, refresh]);

  useEffect(() => void load(), [load]);

  // Keep trying: the engine may still be starting, or may have been restarted.
  useEffect(() => {
    if (!offline) return;
    const timer = setInterval(() => void load(), pollMs * 4);
    return () => clearInterval(timer);
  }, [offline, pollMs, load]);

  // The engine owns the countdown, so the window only asks for news while one is running.
  const pending = state?.pending ?? false;
  useEffect(() => {
    if (!pending) return;
    const timer = setInterval(() => void refresh(), pollMs);
    return () => clearInterval(timer);
  }, [pending, pollMs, refresh]);

  const run = async (cmd: string, payload?: Record<string, unknown>): Promise<boolean> => {
    setBusy(true);
    try {
      const reply = await engine.send(cmd, payload);
      setApplyFailed(cmd === 'apply' && !reply.ok);
      if (reply.ok) setDraft({});
      if (reply.ok && cmd === 'keep') widgetsBefore.current = null;
      await refresh();
      return reply.ok;
    } catch {
      setOffline(true);
      return false;
    } finally {
      setBusy(false);
    }
  };

  const saveConfig = async (next: Config) => {
    setConfig(next);
    await engine.send('setConfig', { config: next }).catch(() => setOffline(true));
  };

  // Widget places are read again first: the user may have dragged them since this window was opened.
  const saveWidgets = useCallback(
    async (wanted: WidgetSettings): Promise<boolean> => {
      try {
        const latest = await engine.send('getConfig');
        if (!latest.ok) throw new Error(latest.error);
        const base = latest.config as Config;
        const next: Config = {
          ...base,
          clock: { ...wanted.clock, x: base.clock.x, y: base.clock.y },
          system: { ...wanted.system, x: base.system.x, y: base.system.y },
        };
        const saved = await engine.send('setConfig', { config: next });
        if (saved.ok) setConfig(next);
        return saved.ok;
      } catch {
        setOffline(true);
        return false;
      }
    },
    [engine],
  );

  // The countdown ended without Keep: the widgets go back together with the settings.
  const wasPending = useRef(false);
  useEffect(() => {
    const before = widgetsBefore.current;
    if (wasPending.current && !pending && before) {
      widgetsBefore.current = null;
      void saveWidgets(before);
    }
    wasPending.current = pending;
  }, [pending, saveWidgets]);

  const applyAll = async (changes: Draft, current: WidgetSettings) => {
    const wanted = widgetDraft;
    const withSettings = Object.keys(changes).length > 0;
    if (withSettings) {
      widgetsBefore.current = wanted ? current : null;
      if (!(await run('apply', { values: changes }))) {
        widgetsBefore.current = null;
        return;
      }
    }
    if (!wanted) return;
    setBusy(true);
    const saved = await saveWidgets(wanted);
    setBusy(false);
    setApplyFailed(!saved);
    if (saved) setWidgetDraft(null);
  };

  const chooseLook = (look: Look, current: WidgetSettings) => {
    setDraft(look.settings);
    setWidgetDraft({
      clock: { ...current.clock, ...look.clock },
      system: { ...current.system, ...look.system },
    });
  };

  if (offline) return <p role="alert" className="notice">{t('engineError')}</p>;
  if (!state || !config) return null;

  if (!config.wizardDone) {
    return (
      <Wizard
        engine={engine}
        language={language}
        onLanguage={(next: Language) => setConfig({ ...config, language: next })}
        onDone={() => void saveConfig({ ...config, language, wizardDone: true })}
      />
    );
  }

  const get = (id: string) => draft[id] ?? currentValue(state, id);
  const set = (id: string, value: number) => setDraft((d) => ({ ...d, [id]: value }));
  const toggle = (id: string) => ({ checked: get(id) === 1, onChange: (on: boolean) => set(id, on ? 1 : 0) });
  const mode = [
    { value: 1, label: t('light') },
    { value: 0, label: t('dark') },
  ];
  const changes = changedValues(state, draft);
  const widgets: WidgetSettings = widgetDraft ?? { clock: config.clock, system: config.system };
  const widgetsChanged =
    widgetDraft !== null &&
    JSON.stringify(widgetDraft) !== JSON.stringify({ clock: config.clock, system: config.system });
  const count = Object.keys(changes).length + (widgetsChanged ? 1 : 0);

  return (
    <main>
      {state.rollbackProblem && <p role="alert" className="notice">{t('rollbackProblem')}</p>}
      <nav role="tablist" aria-label="WinCust">
        {([['looks', 'tabLooks'], ['taskbar', 'tabTaskbar'], ['theme', 'tabTheme'], ['widgets', 'tabWidgets'], ['pc', 'tabPc'], ['safety', 'tabSafety'], ['preferences', 'tabPreferences']] as const).map(([id, label]) => (
          <button key={id} type="button" role="tab" aria-selected={tab === id} onClick={() => setTab(id)}>
            {t(label)}
          </button>
        ))}
      </nav>

      <div className="settings" role="tabpanel">
        {tab === 'looks' && (
          <section>
            <p>{t('looksNote')}</p>
            <div className="looks">
              {LOOKS.map((look) => (
                <button key={look.id} type="button" onClick={() => chooseLook(look, widgets)}>
                  <i style={{ background: look.swatch }} aria-hidden="true" />
                  {t(look.name)}
                </button>
              ))}
            </div>
          </section>
        )}
        {tab === 'taskbar' && (
          <>
            <Choice
              label={t('alignment')}
              value={get('taskbar.alignment')}
              options={[
                { value: 0, label: t('left') },
                { value: 1, label: t('center') },
              ]}
              onChange={(value) => set('taskbar.alignment', value)}
            />
            <Choice
              label={t('search')}
              value={get('taskbar.search')}
              options={[
                { value: 0, label: t('searchHidden') },
                { value: 1, label: t('searchIcon') },
                { value: 2, label: t('searchBox') },
                { value: 3, label: t('searchIconLabel') },
              ]}
              onChange={(value) => set('taskbar.search', value)}
            />
            <Toggle label={t('seconds')} {...toggle('taskbar.seconds')} />
            <Toggle label={t('taskView')} {...toggle('taskbar.taskView')} />
          </>
        )}
        {tab === 'theme' && (
          <>
            <Choice label={t('appsMode')} value={get('theme.apps')} options={mode} onChange={(v) => set('theme.apps', v)} />
            <Choice label={t('systemMode')} value={get('theme.system')} options={mode} onChange={(v) => set('theme.system', v)} />
            <Toggle label={t('transparency')} {...toggle('theme.transparency')} />
            <Toggle label={t('accent')} {...toggle('theme.accentOnTaskbar')} />
          </>
        )}
        {tab === 'widgets' && <Widgets engine={engine} value={widgets} onChange={setWidgetDraft} t={t} />}
        {tab === 'pc' && <Pc engine={engine} t={t} />}
        {tab === 'preferences' && <Preferences engine={engine} language={language} onConfig={setConfig} t={t} />}
        {tab === 'safety' && <Safety engine={engine} t={t} onChanged={refresh} />}
      </div>

      <Preview get={get} widgets={widgets} t={t} />

      <footer>
        {pending ? (
          <>
            <span role="status">{t('countdown', { seconds: state.secondsLeft })}</span>
            <button type="button" disabled={busy} onClick={() => void run('undo')}>{t('undo')}</button>
            <button type="button" className="primary" disabled={busy} onClick={() => void run('keep')}>{t('keep')}</button>
          </>
        ) : (
          <>
            <span role="status">
              {applyFailed ? t('applyFailed') : count > 0 ? t('changes', { count }) : t('noChanges')}
            </span>
            <button
              type="button"
              className="primary"
              disabled={busy || count === 0}
              onClick={() => void applyAll(changes, { clock: config.clock, system: config.system })}
            >
              {t('apply')}
            </button>
          </>
        )}
      </footer>
    </main>
  );
}
