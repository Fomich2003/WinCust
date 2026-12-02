import type { CSSProperties, ReactNode } from 'react';
import type { TextKey } from './model';

export type SkinWidget = 'clock' | 'system' | 'network' | 'disk' | 'battery' | 'music' | 'countdown' | 'calendar';

// What a sample shows; the preview passes the user's own texts.
export interface SkinFacts {
  time: string;
  hours: string;
  minutes: string;
  weekday: string;
  date: string;
  showDate: boolean;
  countdownTitle: string;
  days: number | null;
  locale: string;
  size: number; // font size of the main line, in px
}

const bar = (fraction: number) => (
  <span className="skin-bar">
    <i style={{ width: `${Math.round(fraction * 100)}%` }} />
  </span>
);

function Dial({ hour, minute, size }: { hour: number; minute: number; size: number }) {
  const hand = (degrees: number, length: number, width: number): CSSProperties => ({
    height: `${length}%`,
    width,
    transform: `translateX(-50%) rotate(${degrees}deg)`,
  });
  return (
    <span className="skin-dial" style={{ width: size, height: size }}>
      <i style={hand((hour % 12) * 30 + minute / 2, 25, 3)} />
      <i style={hand(minute * 6, 38, 2)} />
    </span>
  );
}

// Order and count must match engine/core/widget_content.cpp.
export const SKINS: Record<SkinWidget, { name: TextKey; render: (f: SkinFacts) => ReactNode }[]> = {
  clock: [
    {
      name: 'skinClassic',
      render: (f) => (
        <>
          <b className="thin" style={{ fontSize: f.size }}>{f.time}</b>
          {f.showDate && <small>{`${f.weekday}, ${f.date}`}</small>}
        </>
      ),
    },
    {
      name: 'skinDigital',
      render: (f) => (
        <>
          <b className="mono" style={{ fontSize: f.size * 0.85 }}>{f.time}</b>
          {f.showDate && <small className="mono">{`${f.weekday}, ${f.date}`}</small>}
        </>
      ),
    },
    {
      name: 'skinStacked',
      render: (f) => (
        <>
          <b style={{ fontSize: f.size * 1.1, lineHeight: 1 }}>{f.hours}</b>
          <b className="thin" style={{ fontSize: f.size * 1.1, lineHeight: 1 }}>{f.minutes}</b>
          {f.showDate && <small>{`${f.weekday}, ${f.date}`}</small>}
        </>
      ),
    },
    {
      name: 'skinAnalog',
      render: (f) => (
        <>
          <Dial hour={Number(f.hours)} minute={Number(f.minutes)} size={f.size * 1.6} />
          {f.showDate && <small>{`${f.weekday}, ${f.date}`}</small>}
        </>
      ),
    },
    {
      name: 'skinWide',
      render: (f) => (
        <>
          <b className="thin wide" style={{ fontSize: f.size * 0.8 }}>{f.weekday.toLocaleUpperCase(f.locale)}</b>
          {f.showDate && <small>{f.date}</small>}
          <small>{f.time}</small>
        </>
      ),
    },
  ],
  system: [
    { name: 'skinLines', render: () => <>CPU 4%{'\n'}RAM 41%</> },
    {
      name: 'skinBars',
      render: () => (
        <>
          <small>CPU 4%</small>
          {bar(0.04)}
          <small>RAM 41%</small>
          {bar(0.41)}
        </>
      ),
    },
    { name: 'skinOneLine', render: () => <>CPU 4% · RAM 41%</> },
  ],
  network: [
    { name: 'skinLines', render: () => <>↓ 1.2 MB/s{'\n'}↑ 80 KB/s</> },
    { name: 'skinOneLine', render: () => <>↓ 1.2 MB/s ↑ 80 KB/s</> },
  ],
  disk: [
    { name: 'skinLines', render: () => <>C: 120 / 476 GB</> },
    {
      name: 'skinBars',
      render: () => (
        <>
          <small>C: 120 / 476 GB</small>
          {bar(0.75)}
        </>
      ),
    },
  ],
  battery: [
    { name: 'skinLines', render: () => <>BAT 85%</> },
    {
      name: 'skinBars',
      render: () => (
        <>
          <small>BAT 85%</small>
          {bar(0.85)}
        </>
      ),
    },
  ],
  music: [
    { name: 'skinLines', render: () => <>♪ Track{'\n'}Artist</> },
    { name: 'skinOneLine', render: () => <>♪ Track — Artist</> },
  ],
  countdown: [
    {
      name: 'skinLines',
      render: (f) => <>{[f.countdownTitle, f.days === null ? '…' : `${f.days}`].filter(Boolean).join(': ')}</>,
    },
    {
      name: 'skinBigNumber',
      render: (f) => (
        <>
          <b className="thin" style={{ fontSize: f.size * 2 }}>{f.days ?? '…'}</b>
          <small>{f.countdownTitle}</small>
        </>
      ),
    },
  ],
  calendar: [
    { name: 'skinMonth', render: (f) => <>{new Date().toLocaleDateString(f.locale, { month: 'long', year: 'numeric' })}</> },
    {
      name: 'skinToday',
      render: (f) => (
        <>
          <b className="thin" style={{ fontSize: f.size * 2 }}>{new Date().getDate()}</b>
          <small>{`${f.weekday}, ${f.date}`}</small>
        </>
      ),
    },
  ],
};

export function sampleFacts(locale: string, size: number, extra: Partial<SkinFacts> = {}): SkinFacts {
  const now = new Date();
  const two = (n: number) => String(n).padStart(2, '0');
  return {
    time: `${two(now.getHours())}:${two(now.getMinutes())}`,
    hours: two(now.getHours()),
    minutes: two(now.getMinutes()),
    weekday: now.toLocaleDateString(locale, { weekday: 'long' }),
    date: now.toLocaleDateString(locale, { day: 'numeric', month: 'long' }),
    showDate: true,
    countdownTitle: '',
    days: null,
    locale,
    size,
    ...extra,
  };
}
