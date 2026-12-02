import { useCallback, useEffect, useRef, useState } from 'react';
import type { Config, Engine, EngineState, Reply } from './engine';
import { changedValues, currentValue, type Draft, type Language, pickLanguage, type TextKey, translator } from './model';
import { LOOKS, type Look } from './looks';
import { Pc } from './pages/Pc';
import { Preferences } from './pages/Preferences';
import { Profiles } from './pages/Profiles';
import { Safety } from './pages/Safety';
import { Section } from './pages/Section';
import { MyLooks } from './pages/MyLooks';
import { atPlacesOf, type WidgetSettings, Widgets, widgetsFromLook, widgetsOf } from './pages/Widgets';
import { Music } from './pages/Music';
import { RestoreOffer } from './RestoreOffer';
import { Wallpapers } from './pages/Wallpapers';
import { Wizard } from './pages/Wizard';
import { Preview } from './Preview';
import { SECTIONS, type SectionId } from './sections';

interface Props {
  engine: Engine;
  systemLanguage: string;
  pollMs?: number;
}

type Tab = SectionId | 'looks' | 'widgets' | 'wallpapers' | 'music' | 'pc' | 'safety' | 'preferences';

const TABS: [Tab, TextKey][] = [
  ['looks', 'tabLooks'],
  ['taskbar', 'tabTaskbar'],
  ['start', 'tabStart'],
  ['explorer', 'tabExplorer'],
  ['theme', 'tabTheme'],
  ['animations', 'tabAnimations'],
  ['games', 'tabGames'],
  ['widgets', 'tabWidgets'],
  ['wallpapers', 'tabWallpapers'],
  ['music', 'tabMusic'],
  ['pc', 'tabPc'],
  ['safety', 'tabSafety'],
  ['preferences', 'tabPreferences'],
];

const isSection = (tab: Tab): tab is SectionId => SECTIONS.some((s) => s.id === tab);

export function App({ engine, systemLanguage, pollMs = 500 }: Props) {
  const [state, setState] = useState<EngineState | null>(null);
  const [config, setConfig] = useState<Config | null>(null);
  const [draft, setDraft] = useState<Draft>({});
  const [widgetDraft, setWidgetDraft] = useState<WidgetSettings | null>(null);
  const [tab, setTab] = useState<Tab>('taskbar');
  const [offline, setOffline] = useState(false);
  // Folder of another running WinCust whose engine this window may not use, or null.
  const [otherCopy, setOtherCopy] = useState<string | null>(null);
  const [applyFailed, setApplyFailed] = useState(false);
  const [busy, setBusy] = useState(false);
  const [desktop, setDesktop] = useState<number | null>(null);
  // The first change to Windows waits here while the restore point is offered.
  const [offerFor, setOfferFor] = useState<(() => Promise<void>) | null>(null);

  const language = pickLanguage(config?.language ?? '', systemLanguage);
  const t = translator(language);

  const noteOtherCopy = (reply: Reply) => {
    const path = typeof reply.path === 'string' ? reply.path : '';
    setOtherCopy(reply.error === 'otherCopy' ? path.replace(/[\\/][^\\/]*$/, '') || '?' : null);
  };

  const refresh = useCallback(async () => {
    try {
      const reply = await engine.send('getState');
      noteOtherCopy(reply);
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
      noteOtherCopy(reply);
      if (!reply.ok) throw new Error(reply.error);
      setConfig(reply.config as Config);
      await refresh();
      // A small copy of the real wallpaper, for the preview. Without one the preview keeps its painted desktop.
      const picture = await engine.send('desktopPreview').catch(() => null);
      setDesktop(picture?.ok ? (picture.version as number) : null);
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
      setApplyFailed((cmd === 'apply' || cmd === 'applyProfile') && !reply.ok);
      if (reply.ok) setDraft({});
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
        const next: Config = { ...base, ...atPlacesOf(wanted, base) };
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

  // The engine takes widgets back together with the settings, so read them again when a countdown ends.
  const wasPending = useRef(false);
  useEffect(() => {
    if (wasPending.current && !pending) void load();
    wasPending.current = pending;
  }, [pending, load]);

  // Before the very first change to Windows, offer a restore point once. Widgets alone change nothing in Windows.
  const firstChange = (action: () => Promise<void>) => {
    if (config && !config.restoreOffered) setOfferFor(() => action);
    else void action();
  };

  const answerOffer = async (create: boolean) => {
    const action = offerFor;
    setOfferFor(null);
    if (config) await saveConfig({ ...config, restoreOffered: true });
    if (create) {
      await engine.send('restorePoint').catch(() => setOffline(true));
      setTab('safety'); // its progress and result are shown there
    } else if (action) {
      await action();
    }
  };

  const applyAll = async (changes: Draft) => {
    if (Object.keys(changes).length === 0) {
      if (!widgetDraft) return;
      setBusy(true);
      const saved = await saveWidgets(widgetDraft);
      setBusy(false);
      setApplyFailed(!saved);
      if (saved) setWidgetDraft(null);
      return;
    }
    let payload: Record<string, unknown> = { values: changes };
    if (widgetDraft) {
      const latest = await engine.send('getConfig').catch(() => null);
      if (!latest?.ok) {
        setOffline(true);
        return;
      }
      const base = latest.config as Config;
      payload = { values: changes, config: { ...base, ...atPlacesOf(widgetDraft, base) } };
    }
    if (!(await run('apply', payload))) return;
    if (payload.config) setConfig(payload.config as Config);
    setWidgetDraft(null);
  };

  const chooseLook = (look: Look, current: WidgetSettings) => {
    setDraft(look.settings);
    setWidgetDraft({
      ...current,
      clock: { ...current.clock, ...look.clock },
      system: { ...current.system, ...look.system },
    });
  };

  if (offline) {
    return (
      <p role="alert" className="notice">
        {otherCopy ? t('otherCopy', { folder: otherCopy }) : t('engineError')}
      </p>
    );
  }
  if (!state || !config) {
    return (
      <p role="status" className="notice">
        {t('starting')}
      </p>
    );
  }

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
  const changes = changedValues(state, draft);
  const widgets: WidgetSettings = widgetDraft ?? widgetsOf(config);
  const widgetsChanged =
    widgetDraft !== null &&
    JSON.stringify(atPlacesOf(widgetDraft, config)) !== JSON.stringify(atPlacesOf(widgetsOf(config), config));
  const count = Object.keys(changes).length + (widgetsChanged ? 1 : 0);

  return (
    <main>
      {state.rollbackProblem && <p role="alert" className="notice">{t('rollbackProblem')}</p>}
      <nav role="tablist" aria-label="WinCust">
        {TABS.map(([id, label]) => (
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
            <MyLooks
              engine={engine}
              looks={config.myLooks}
              current={() => ({
                settings: Object.fromEntries(
                  Object.entries(state.settings)
                    .filter(([, s]) => s.available !== false)
                    .map(([id]) => [id, get(id)]),
                ),
                widgets,
              })}
              onUse={(look) => {
                setDraft(Object.fromEntries(Object.entries(look.settings).filter(([id]) => id in state.settings)));
                setWidgetDraft(widgetsFromLook(look.widgets, widgets));
              }}
              onSaved={setConfig}
              t={t}
            />
          </section>
        )}
        {isSection(tab) && <Section section={tab} state={state} get={get} set={set} t={t} />}
        {tab === 'animations' && <p className="hint">{t('animationsNote')}</p>}
        {tab === 'games' && (
          <Profiles
            engine={engine}
            pending={pending}
            busy={busy}
            onApply={async (profile) => firstChange(async () => void (await run('applyProfile', { profile })))}
            t={t}
          />
        )}
        {tab === 'widgets' && <Widgets engine={engine} value={widgets} onChange={setWidgetDraft} t={t} />}
        {tab === 'wallpapers' && <Wallpapers engine={engine} onPicked={load} t={t} />}
        {tab === 'music' && <Music engine={engine} config={config} onConfig={setConfig} t={t} />}
        {tab === 'pc' && <Pc engine={engine} t={t} />}
        {tab === 'preferences' && <Preferences engine={engine} language={language} onConfig={setConfig} t={t} />}
        {tab === 'safety' && <Safety engine={engine} pollMs={pollMs} t={t} onChanged={refresh} />}
      </div>

      <Preview get={get} widgets={widgets} tab={tab} desktop={desktop} t={t} />

      {offerFor && (
        <RestoreOffer onCreate={() => void answerOffer(true)} onSkip={() => void answerOffer(false)} t={t} />
      )}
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
              onClick={() => (count > 0 && Object.keys(changes).length > 0 ? firstChange(() => applyAll(changes)) : void applyAll(changes))}
            >
              {t('apply')}
            </button>
          </>
        )}
      </footer>
    </main>
  );
}
