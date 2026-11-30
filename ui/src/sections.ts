import type { TextKey } from './model';

export type SectionId = 'taskbar' | 'start' | 'explorer' | 'theme' | 'animations' | 'games';

export type Control = { id: string; label: TextKey } & (
  | { options: { value: number; label: TextKey }[]; on?: never; off?: never }
  | { options?: never; on: number; off: number }
);

const toggle = (id: string, label: TextKey, on = 1, off = 0): Control => ({ id, label, on, off });
const choice = (id: string, label: TextKey, options: [number, TextKey][]): Control => ({
  id,
  label,
  options: options.map(([value, text]) => ({ value, label: text })),
});

// Every setting the engine allows, where the user finds it.
export const SECTIONS: { id: SectionId; controls: Control[] }[] = [
  {
    id: 'taskbar',
    controls: [
      choice('taskbar.alignment', 'alignment', [
        [0, 'left'],
        [1, 'center'],
      ]),
      choice('taskbar.search', 'search', [
        [0, 'searchHidden'],
        [1, 'searchIcon'],
        [2, 'searchBox'],
        [3, 'searchIconLabel'],
      ]),
      choice('taskbar.combine', 'combine', [
        [0, 'combineAlways'],
        [1, 'combineFull'],
        [2, 'combineNever'],
      ]),
      toggle('taskbar.seconds', 'seconds'),
      toggle('taskbar.taskView', 'taskView'),
      toggle('taskbar.badges', 'badges'),
      toggle('taskbar.flashing', 'flashing'),
      toggle('taskbar.desktopCorner', 'desktopCorner'),
    ],
  },
  {
    id: 'start',
    controls: [
      choice('start.layout', 'startLayout', [
        [0, 'startDefault'],
        [1, 'startPins'],
        [2, 'startRecommendations'],
      ]),
      toggle('start.allPins', 'startAllPins'),
      toggle('start.recentApps', 'startRecentApps'),
      toggle('start.recentItems', 'startRecentItems'),
      toggle('start.recommendations', 'startTips'),
    ],
  },
  {
    id: 'explorer',
    controls: [
      toggle('explorer.hideExtensions', 'showExtensions', 0, 1),
      toggle('explorer.hidden', 'showHidden', 1, 2),
      toggle('explorer.compact', 'compact'),
      toggle('explorer.checkBoxes', 'checkBoxes'),
      choice('explorer.openTo', 'openTo', [
        [2, 'openHome'],
        [1, 'openThisPc'],
      ]),
    ],
  },
  {
    id: 'theme',
    controls: [
      choice('theme.apps', 'appsMode', [
        [1, 'light'],
        [0, 'dark'],
      ]),
      choice('theme.system', 'systemMode', [
        [1, 'light'],
        [0, 'dark'],
      ]),
      toggle('theme.transparency', 'transparency'),
      toggle('theme.accentOnTaskbar', 'accent'),
      toggle('theme.accentOnTitles', 'accentTitles'),
    ],
  },
  {
    id: 'animations',
    controls: [
      toggle('anim.client', 'animClient'),
      toggle('anim.minimize', 'animMinimize'),
      toggle('anim.menu', 'animMenu'),
      toggle('visual.shadow', 'shadow'),
      toggle('visual.dragFull', 'dragFull'),
    ],
  },
  {
    id: 'games',
    controls: [
      toggle('game.mode', 'gameMode'),
      choice('power.acMode', 'powerMode', [
        [2, 'powerEfficiency'],
        [0, 'powerBalanced'],
        [1, 'powerPerformance'],
      ]),
    ],
  },
];

const LABELS = new Map(SECTIONS.flatMap((s) => s.controls).map((c) => [c.id, c]));

export function controlOf(id: string): Control | undefined {
  return LABELS.get(id);
}
