import type { Config } from './engine';
import type { Draft, TextKey } from './model';

export interface Look {
  id: string;
  name: TextKey;
  swatch: string;
  settings: Draft;
  clock: Pick<Config['clock'], 'enabled' | 'size' | 'showDate' | 'showSeconds'>;
  system: Pick<Config['system'], 'enabled'>;
}

// Built only from settings that can be fully undone.
export const LOOKS: Look[] = [
  {
    id: 'night',
    name: 'lookNight',
    swatch: 'linear-gradient(160deg, #101418, #24343c)',
    settings: {
      'theme.apps': 0,
      'theme.system': 0,
      'theme.transparency': 1,
      'theme.accentOnTaskbar': 0,
      'taskbar.alignment': 1,
      'taskbar.search': 0,
      'taskbar.taskView': 0,
      'taskbar.seconds': 0,
    },
    clock: { enabled: true, size: 72, showDate: true, showSeconds: false },
    system: { enabled: false },
  },
  {
    id: 'light',
    name: 'lookLight',
    swatch: 'linear-gradient(160deg, #cfd8dc, #f3eee4)',
    settings: {
      'theme.apps': 1,
      'theme.system': 1,
      'theme.transparency': 1,
      'theme.accentOnTaskbar': 0,
      'taskbar.alignment': 1,
      'taskbar.search': 1,
      'taskbar.taskView': 0,
      'taskbar.seconds': 0,
    },
    clock: { enabled: false, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false },
  },
  {
    id: 'control',
    name: 'lookControl',
    swatch: 'linear-gradient(160deg, #141b33, #35519b)',
    settings: {
      'theme.apps': 0,
      'theme.system': 0,
      'theme.transparency': 1,
      'theme.accentOnTaskbar': 1,
      'taskbar.alignment': 0,
      'taskbar.search': 1,
      'taskbar.taskView': 1,
      'taskbar.seconds': 1,
    },
    clock: { enabled: true, size: 48, showDate: true, showSeconds: true },
    system: { enabled: true },
  },
];
