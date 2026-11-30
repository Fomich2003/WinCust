import { useEffect, useRef, useState } from 'react';
import { Toggle } from '../controls';
import type { Config, Engine } from '../engine';
import type { Translate } from '../model';

export type WidgetSettings = Pick<Config, 'clock' | 'system'>;

interface Props {
  engine: Engine;
  value: WidgetSettings;
  onChange: (value: WidgetSettings) => void;
  t: Translate;
}

export function Widgets({ engine, value, onChange, t }: Props) {
  const { clock, system } = value;
  const [moving, setMoving] = useState(false);
  const movingNow = useRef(false);

  const move = (on: boolean) => {
    movingNow.current = on;
    setMoving(on);
    void engine.send('editWidgets', { on }).catch(() => undefined); // the engine ends it anyway when the window closes
  };

  // Leaving the tab must not leave the widgets movable.
  useEffect(
    () => () => {
      if (movingNow.current) void engine.send('editWidgets', { on: false }).catch(() => undefined);
    },
    [engine],
  );

  const setClock = (change: Partial<Config['clock']>) => onChange({ clock: { ...clock, ...change }, system });

  return (
    <>
      <Toggle label={t('clock')} checked={clock.enabled} onChange={(enabled) => setClock({ enabled })} />
      {clock.enabled && (
        <>
          <label className="field range">
            <span>{t('clockSize')}</span>
            <input
              type="range"
              min={28}
              max={96}
              value={clock.size}
              onChange={(e) => setClock({ size: Number(e.target.value) })}
            />
          </label>
          <Toggle label={t('clockDate')} checked={clock.showDate} onChange={(showDate) => setClock({ showDate })} />
          <Toggle
            label={t('clockSeconds')}
            checked={clock.showSeconds}
            onChange={(showSeconds) => setClock({ showSeconds })}
          />
        </>
      )}
      <Toggle
        label={t('system')}
        checked={system.enabled}
        onChange={(enabled) => onChange({ clock, system: { ...system, enabled } })}
      />
      <p className="hint">{moving ? t('movingHint') : t('moveHint')}</p>
      <button type="button" onClick={() => move(!moving)}>
        {moving ? t('moveDone') : t('move')}
      </button>
    </>
  );
}
