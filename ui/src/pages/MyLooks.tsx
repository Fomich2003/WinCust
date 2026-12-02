import { useState } from 'react';
import type { Config, Engine, SavedLook } from '../engine';
import type { Translate } from '../model';
import type { WidgetSettings } from './Widgets';

interface Props {
  engine: Engine;
  looks: SavedLook[];
  current: () => { settings: Record<string, number>; widgets: WidgetSettings };
  onUse: (look: SavedLook) => void;
  onSaved: (config: Config) => void;
  t: Translate;
}

const MAX_LOOKS = 20;

// Saved looks are WinCust's own preferences: saving one changes nothing in Windows.
export function MyLooks({ engine, looks, current, onUse, onSaved, t }: Props) {
  const [name, setName] = useState('');
  const [pasted, setPasted] = useState('');
  const [message, setMessage] = useState('');

  const save = async (change: (looks: SavedLook[]) => SavedLook[]) => {
    try {
      const latest = await engine.send('getConfig');
      if (!latest.ok) throw new Error(latest.error);
      const config = latest.config as Config;
      const next = { ...config, myLooks: change(config.myLooks).slice(0, MAX_LOOKS) };
      const saved = await engine.send('setConfig', { config: next });
      if (!saved.ok) throw new Error(saved.error);
      onSaved(next);
      return true;
    } catch {
      setMessage(t('saveFailed'));
      return false;
    }
  };
  const replaceByName = (list: SavedLook[], added: SavedLook[]) => [
    ...list.filter((l) => !added.some((a) => a.name === l.name)),
    ...added,
  ];

  const saveCurrent = async () => {
    const clean = name.trim();
    if (!clean) return;
    const { settings, widgets } = current();
    if (await save((list) => replaceByName(list, [{ name: clean, settings, widgets: { ...widgets } }]))) {
      setName('');
      setMessage(t('lookSaved', { name: clean }));
    }
  };

  const add = async () => {
    let parsed: unknown;
    try {
      parsed = JSON.parse(pasted);
    } catch {
      parsed = null;
    }
    const valid =
      Array.isArray(parsed) &&
      parsed.length > 0 &&
      parsed.every((l) => typeof l === 'object' && l !== null && typeof (l as SavedLook).name === 'string');
    if (!valid) {
      setMessage(t('looksBad'));
      return;
    }
    // The engine checks every value again and drops what it does not allow.
    if (await save((list) => replaceByName(list, parsed as SavedLook[]))) {
      setPasted('');
      setMessage(t('looksAdded'));
    }
  };

  return (
    <section className="my-looks">
      <h2>{t('myLooks')}</h2>
      <div className="row">
        <input
          type="text"
          aria-label={t('lookName')}
          placeholder={t('lookName')}
          maxLength={40}
          value={name}
          onChange={(e) => setName(e.target.value)}
        />
        <button type="button" disabled={!name.trim()} onClick={() => void saveCurrent()}>
          {t('saveLook')}
        </button>
      </div>
      {looks.map((look) => (
        <div key={look.name} className="row saved-look">
          <span>{look.name}</span>
          <button type="button" aria-label={t('useLook', { name: look.name })} onClick={() => onUse(look)}>
            {t('use')}
          </button>
          <button
            type="button"
            aria-label={t('deleteLook', { name: look.name })}
            onClick={() => void save((list) => list.filter((l) => l.name !== look.name))}
          >
            {t('delete')}
          </button>
        </div>
      ))}
      {looks.length > 0 && (
        <label className="field">
          <span>{t('shareLooks')}</span>
          <textarea aria-label={t('shareLooks')} readOnly rows={3} value={JSON.stringify(looks)} onFocus={(e) => e.target.select()} />
        </label>
      )}
      <label className="field">
        <span>{t('pasteLooks')}</span>
        <textarea aria-label={t('pasteLooks')} rows={3} value={pasted} onChange={(e) => setPasted(e.target.value)} />
      </label>
      <button type="button" disabled={!pasted.trim()} onClick={() => void add()}>
        {t('addLooks')}
      </button>
      {message && <p role="status">{message}</p>}
    </section>
  );
}
