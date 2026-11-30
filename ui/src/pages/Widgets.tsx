import { useEffect, useRef, useState } from 'react';
import { Toggle } from '../controls';
import type { Config, Engine } from '../engine';
import type { TextKey, Translate } from '../model';

export const SIMPLE_WIDGETS = ['system', 'network', 'disk', 'battery', 'music'] as const;
export type SimpleWidget = (typeof SIMPLE_WIDGETS)[number];
export type WidgetSettings = Pick<Config, 'clock' | SimpleWidget>;

export function widgetsOf(config: Config): WidgetSettings {
  const { clock, system, network, disk, battery, music } = config;
  return { clock, system, network, disk, battery, music };
}

// The wanted widgets at the places they have now.
export function atPlacesOf(wanted: WidgetSettings, now: Config): WidgetSettings {
  const result = { ...wanted, clock: { ...wanted.clock, x: now.clock.x, y: now.clock.y } };
  for (const id of SIMPLE_WIDGETS) result[id] = { ...wanted[id], x: now[id].x, y: now[id].y };
  return result;
}

const NAMES: Record<SimpleWidget, TextKey> = {
  system: 'system',
  network: 'network',
  disk: 'disk',
  battery: 'battery',
  music: 'music',
};

interface Props {
  engine: Engine;
  value: WidgetSettings;
  onChange: (value: WidgetSettings) => void;
  t: Translate;
}

export function Widgets({ engine, value, onChange, t }: Props) {
  const { clock } = value;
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

  const setClock = (change: Partial<Config['clock']>) => onChange({ ...value, clock: { ...clock, ...change } });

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
      {SIMPLE_WIDGETS.map((id) => (
        <Toggle
          key={id}
          label={t(NAMES[id])}
          checked={value[id].enabled}
          onChange={(enabled) => onChange({ ...value, [id]: { ...value[id], enabled } })}
        />
      ))}
      <p className="hint">{moving ? t('movingHint') : t('moveHint')}</p>
      <button type="button" onClick={() => move(!moving)}>
        {moving ? t('moveDone') : t('move')}
      </button>
    </>
  );
}
