import { useEffect, useRef, useState } from 'react';
import { Choice, Toggle } from '../controls';
import type { Config, Engine } from '../engine';
import type { TextKey, Translate } from '../model';
import { sampleFacts, SKINS, type SkinWidget } from '../skins';

export const SIMPLE_WIDGETS = ['system', 'network', 'disk', 'battery', 'music'] as const;
export const PLACED_WIDGETS = [...SIMPLE_WIDGETS, 'notes', 'countdown', 'calendar'] as const;
export type SimpleWidget = (typeof SIMPLE_WIDGETS)[number];
export type PlacedWidget = (typeof PLACED_WIDGETS)[number];
export type WidgetSettings = Pick<
  Config,
  'clock' | PlacedWidget | 'style' | 'skins' | 'notesText' | 'countdownTitle' | 'countdownDate'
>;

export function widgetsOf(config: Config): WidgetSettings {
  const { clock, style, skins, notesText, countdownTitle, countdownDate } = config;
  const result = { clock, style, skins, notesText, countdownTitle, countdownDate } as WidgetSettings;
  for (const id of PLACED_WIDGETS) result[id] = config[id];
  return result;
}

// The wanted widgets at the places they have now.
export function atPlacesOf(wanted: WidgetSettings, now: Config): WidgetSettings {
  const result = { ...wanted, clock: { ...wanted.clock, x: now.clock.x, y: now.clock.y } };
  for (const id of PLACED_WIDGETS) result[id] = { ...wanted[id], x: now[id].x, y: now[id].y };
  return result;
}

// Widgets of a saved look on top of the current ones; anything odd in the look is ignored.
export function widgetsFromLook(saved: Record<string, unknown>, current: WidgetSettings): WidgetSettings {
  const result = { ...current };
  const sameShape = (value: unknown, model: object) =>
    typeof value === 'object' && value !== null && Object.keys(model).every((k) => k in value);
  for (const key of Object.keys(current) as (keyof WidgetSettings)[]) {
    const value = saved[key];
    if (typeof current[key] === 'string' ? typeof value === 'string' : sameShape(value, current[key] as object)) {
      (result as Record<string, unknown>)[key] = value;
    }
  }
  return result;
}

export const COLORS: { name: TextKey; value: string }[] = [
  { name: 'colorWhite', value: '#FFFFFF' },
  { name: 'colorMint', value: '#7FD6BD' },
  { name: 'colorSky', value: '#6DB3F2' },
  { name: 'colorSun', value: '#F0C05A' },
  { name: 'colorRose', value: '#E58F7A' },
  { name: 'colorLilac', value: '#B9A6F2' },
  { name: 'colorGray', value: '#C3C7CD' },
  { name: 'colorBlack', value: '#17191C' },
];
export const FONTS = ['Segoe UI', 'Bahnschrift', 'Cascadia Mono', 'Georgia'];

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

interface PickerProps {
  widget: SkinWidget;
  label: string;
  value: number;
  onPick: (skin: number) => void;
  locale: string;
  t: Translate;
}

// "Just pick a look", like skins in Rainmeter: every card is a small live sample.
function SkinPicker({ widget, label, value, onPick, locale, t }: PickerProps) {
  const facts = sampleFacts(locale, 22, { countdownTitle: t('countdownWidget'), days: 22 });
  return (
    <fieldset className="field skins" role="group" aria-label={t('skinGroup', { name: label })}>
      <legend>{t('skinGroup', { name: label })}</legend>
      <div className="skin-cards">
        {SKINS[widget].map((skin, i) => (
          <button key={skin.name} type="button" aria-label={t(skin.name)} aria-pressed={value === i} onClick={() => onPick(i)}>
            <span className="skin-sample">{skin.render(facts)}</span>
            <span className="skin-name">{t(skin.name)}</span>
          </button>
        ))}
      </div>
    </fieldset>
  );
}

export function Widgets({ engine, value, onChange, t }: Props) {
  const { clock, style } = value;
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

  const change = (part: Partial<WidgetSettings>) => onChange({ ...value, ...part });
  const setClock = (part: Partial<Config['clock']>) => change({ clock: { ...clock, ...part } });
  const setStyle = (part: Partial<Config['style']>) => change({ style: { ...style, ...part } });
  const picker = (widget: SkinWidget, label: TextKey) => (
    <SkinPicker
      widget={widget}
      label={t(label)}
      value={value.skins[widget]}
      onPick={(skin) => change({ skins: { ...value.skins, [widget]: skin } })}
      locale={t('locale')}
      t={t}
    />
  );
  const toggle = (id: PlacedWidget, label: TextKey) => (
    <Toggle label={t(label)} checked={value[id].enabled} onChange={(enabled) => change({ [id]: { ...value[id], enabled } })} />
  );

  return (
    <>
      <Toggle label={t('clock')} checked={clock.enabled} onChange={(enabled) => setClock({ enabled })} />
      {clock.enabled && (
        <>
          {picker('clock', 'clock')}
          <label className="field range">
            <span>{t('clockSize')}</span>
            <input type="range" min={28} max={96} value={clock.size} onChange={(e) => setClock({ size: Number(e.target.value) })} />
          </label>
          <Toggle label={t('clockDate')} checked={clock.showDate} onChange={(showDate) => setClock({ showDate })} />
          <Toggle label={t('clockSeconds')} checked={clock.showSeconds} onChange={(showSeconds) => setClock({ showSeconds })} />
        </>
      )}
      {SIMPLE_WIDGETS.map((id) => (
        <div key={id}>
          {toggle(id, NAMES[id])}
          {value[id].enabled && id !== 'battery' && SKINS[id].length > 1 && picker(id, NAMES[id])}
          {value[id].enabled && id === 'battery' && picker('battery', NAMES[id])}
        </div>
      ))}

      {toggle('notes', 'notes')}
      {value.notes.enabled && (
        <label className="field">
          <span>{t('notesText')}</span>
          <textarea
            aria-label={t('notesText')}
            rows={4}
            maxLength={300}
            value={value.notesText}
            onChange={(e) => change({ notesText: e.target.value })}
          />
        </label>
      )}
      {toggle('countdown', 'countdownWidget')}
      {value.countdown.enabled && (
        <>
          {picker('countdown', 'countdownWidget')}
          <label className="field">
            <span>{t('countdownTitle')}</span>
            <input
              type="text"
              aria-label={t('countdownTitle')}
              maxLength={40}
              value={value.countdownTitle}
              onChange={(e) => change({ countdownTitle: e.target.value })}
            />
          </label>
          <label className="field">
            <span>{t('countdownDate')}</span>
            <input
              type="date"
              aria-label={t('countdownDate')}
              value={value.countdownDate}
              onChange={(e) => change({ countdownDate: e.target.value })}
            />
          </label>
        </>
      )}
      {toggle('calendar', 'calendar')}
      {value.calendar.enabled && picker('calendar', 'calendar')}

      <h2 className="group">{t('widgetLook')}</h2>
      <fieldset className="field">
        <legend>{t('widgetColor')}</legend>
        <div className="swatches">
          {COLORS.map((c) => (
            <button
              key={c.value}
              type="button"
              aria-label={t('colorButton', { name: t(c.name) })}
              aria-pressed={style.color === c.value}
              style={{ background: c.value }}
              onClick={() => setStyle({ color: c.value })}
            />
          ))}
        </div>
      </fieldset>
      <Choice
        label={t('widgetPanel')}
        value={style.background}
        options={[
          { value: 0, label: t('panelNone') },
          { value: 1, label: t('panelDark') },
          { value: 2, label: t('panelLight') },
        ]}
        onChange={(background) => setStyle({ background })}
      />
      {style.background !== 0 && (
        <label className="field range">
          <span>{t('panelOpacity')}</span>
          <input type="range" min={0} max={100} value={style.opacity} onChange={(e) => setStyle({ opacity: Number(e.target.value) })} />
        </label>
      )}
      <Choice
        label={t('widgetFont')}
        value={style.font}
        options={FONTS.map((name, i) => ({ value: i, label: name }))}
        onChange={(font) => setStyle({ font })}
      />
      <label className="field range">
        <span>{t('widgetSize')}</span>
        <input type="range" min={70} max={160} value={style.scale} onChange={(e) => setStyle({ scale: Number(e.target.value) })} />
      </label>

      <p className="hint">{moving ? t('movingHint') : t('moveHint')}</p>
      <button type="button" onClick={() => move(!moving)}>
        {moving ? t('moveDone') : t('move')}
      </button>
    </>
  );
}
