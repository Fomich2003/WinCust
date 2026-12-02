import { useEffect, useState } from 'react';
import { Toggle } from '../controls';
import type { Config, Engine } from '../engine';
import { type Language, LANGUAGES, type Translate } from '../model';

interface Props {
  engine: Engine;
  language: Language;
  onConfig: (config: Config) => void;
  t: Translate;
}

// These are WinCust's own preferences, so they are saved at once.
export function Preferences({ engine, language, onConfig, t }: Props) {
  const [autostart, setAutostart] = useState(false);
  const [failed, setFailed] = useState(false);

  const read = async () => {
    const reply = await engine.send('getConfig');
    if (!reply.ok) throw new Error(reply.error);
    return { config: reply.config as Config, autostart: reply.autostart as boolean };
  };

  useEffect(() => {
    let live = true;
    read()
      .then((current) => live && setAutostart(current.autostart))
      .catch(() => live && setFailed(true));
    return () => {
      live = false;
    };
    // `read` only depends on the engine.
  }, [engine]);

  const save = async (change: Partial<Config>, startWithWindows?: boolean) => {
    setFailed(false);
    try {
      const current = await read();
      const config = { ...current.config, ...change };
      const payload = startWithWindows === undefined ? { config } : { config, autostart: startWithWindows };
      const saved = await engine.send('setConfig', payload);
      setFailed(!saved.ok);
      const now = await read();
      setAutostart(now.autostart);
      onConfig(now.config);
    } catch {
      setFailed(true);
    }
  };

  return (
    <>
      <label className="field">
        <span>{t('language')}</span>
        <select aria-label={t('language')} value={language} onChange={(e) => void save({ language: e.target.value })}>
          {LANGUAGES.map((l) => (
            <option key={l.code} value={l.code}>
              {l.name}
            </option>
          ))}
        </select>
      </label>
      <Toggle label={t('autostart')} checked={autostart} onChange={(on) => void save({}, on)} />
      <p className="hint">{t('autostartHint')}</p>
      {failed && <p role="alert">{t('saveFailed')}</p>}
    </>
  );
}
