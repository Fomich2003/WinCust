import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { SECTIONS } from './sections';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

// Every id the engine allows, with its range.
const RANGES: Record<string, [number, number]> = {
  'theme.apps': [0, 1],
  'theme.system': [0, 1],
  'theme.transparency': [0, 1],
  'theme.accentOnTaskbar': [0, 1],
  'theme.accentOnTitles': [0, 1],
  'taskbar.alignment': [0, 1],
  'taskbar.seconds': [0, 1],
  'taskbar.taskView': [0, 1],
  'taskbar.search': [0, 3],
  'taskbar.combine': [0, 2],
  'taskbar.badges': [0, 1],
  'taskbar.flashing': [0, 1],
  'taskbar.desktopCorner': [0, 1],
  'start.layout': [0, 2],
  'start.recommendations': [0, 1],
  'start.recentItems': [0, 1],
  'start.recentApps': [0, 1],
  'start.allPins': [0, 1],
  'explorer.hideExtensions': [0, 1],
  'explorer.hidden': [1, 2],
  'explorer.openTo': [1, 2],
  'explorer.compact': [0, 1],
  'explorer.checkBoxes': [0, 1],
  'game.mode': [0, 1],
  'power.acMode': [0, 2],
  'anim.client': [0, 1],
  'anim.minimize': [0, 1],
  'anim.menu': [0, 1],
  'visual.shadow': [0, 1],
  'visual.dragFull': [0, 1],
};

test('every allowed setting has exactly one control, with values inside its range', () => {
  const controls = SECTIONS.flatMap((s) => s.controls);
  expect(controls.map((c) => c.id).sort()).toEqual(Object.keys(RANGES).sort());
  for (const c of controls) {
    const [min, max] = RANGES[c.id]!;
    const values = c.options ? c.options.map((o) => o.value) : [c.on, c.off];
    expect(new Set(values).size).toBe(values.length);
    for (const v of values) expect(v >= min && v <= max).toBe(true);
  }
});

function setup() {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  const values: Record<string, number | null> = { ...Object.fromEntries(Object.keys(RANGES).map((id) => [id, null])), 'explorer.hideExtensions': 1 };
  const missing = new Set<string>(['power.acMode']);
  let pending = false;
  let active = 'standard';
  let next = '';
  const config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 0, y: 0 },
    ...OTHER_WIDGETS,
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      switch (cmd) {
        case 'getState':
          return {
            ok: true,
            settings: Object.fromEntries(
              Object.entries(values).map(([id, value]) => [id, { value, min: 0, max: 3, available: !missing.has(id) }]),
            ),
            pending,
            secondsLeft: pending ? 15 : 0,
            rollbackProblem: false,
          };
        case 'getConfig':
          return { ok: true, config, autostart: false };
        case 'profiles':
          return {
            ok: true,
            active,
            profiles: [
              { id: 'standard', changes: {} },
              { id: 'games', changes: { 'game.mode': { from: null, to: 1 }, 'anim.client': { from: 1, to: 0 } } },
              { id: 'work', changes: {} },
            ],
          };
        case 'pcInfo':
          return {
            ok: true,
            pc: {
              manufacturer: 'A',
              model: 'B',
              board: null,
              biosVersion: null,
              biosDate: null,
              cpu: null,
              uefi: true,
              secureBoot: true,
              refreshRate: 60,
              memory: null,
              gpus: [],
            },
          };
        case 'advice':
          return { ok: true, advice: [] };
        case 'applyProfile':
          next = payload.profile as string;
          pending = true;
          return { ok: true, secondsLeft: 15 };
        case 'keep':
          pending = false;
          active = next;
          return { ok: true };
        case 'undo':
          pending = false;
          return { ok: true };
        default:
          return { ok: true };
      }
    },
  };
  return { engine, sent, count: (cmd: string) => sent.filter((m) => m.cmd === cmd).length };
}

const open = async (engine: Engine, tab: string) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: tab }));
  return user;
};

test('every tab opens and shows something to use', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  const tabs = screen.getAllByRole('tab');
  expect(tabs).toHaveLength(11);
  for (const tab of tabs) {
    await user.click(tab);
    await waitFor(() => expect(screen.getByRole('tabpanel').textContent!.trim().length).toBeGreaterThan(0));
  }
});

test('file extensions: the switch says "show", the value says "hide"', async () => {
  const s = setup();
  const user = await open(s.engine, 'Explorer');
  const box = screen.getByRole('checkbox', { name: 'Show file extensions' }) as HTMLInputElement;
  expect(box.checked).toBe(false);
  await user.click(box);
  expect(screen.getByTestId('preview').textContent).toContain('photo.png');
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  expect(s.sent.find((m) => m.cmd === 'apply')!.payload).toEqual({ values: { 'explorer.hideExtensions': 0 } });
});

test('a setting this PC does not have is shown as not available', async () => {
  const s = setup();
  await open(s.engine, 'Games and work');
  const group = screen.getByRole('group', { name: 'Power mode when plugged in' });
  for (const radio of group.querySelectorAll('input')) expect((radio as HTMLInputElement).disabled).toBe(true);
  expect(screen.getByText('Not available on this PC')).toBeTruthy();
});

test('a profile shows what it changes before it is applied', async () => {
  const s = setup();
  await open(s.engine, 'Games and work');
  const card = await screen.findByTestId('profile-games');
  expect(card.textContent).toContain('Game Mode');
  expect(card.textContent).toContain('Animations inside windows');
  expect(s.count('applyProfile')).toBe(0);
});

test('choosing a profile starts the countdown and is active only after Keep', async () => {
  const s = setup();
  const user = await open(s.engine, 'Games and work');
  await user.click(await screen.findByRole('button', { name: 'Switch to Games' }));
  expect(s.sent.find((m) => m.cmd === 'applyProfile')!.payload).toEqual({ profile: 'games' });
  await user.click(await screen.findByRole('button', { name: 'Keep' }));
  await waitFor(() => expect(screen.getByTestId('profile-games').dataset.active).toBe('true'));
});

test('undo leaves the old profile active', async () => {
  const s = setup();
  const user = await open(s.engine, 'Games and work');
  await user.click(await screen.findByRole('button', { name: 'Switch to Games' }));
  await user.click(await screen.findByRole('button', { name: 'Undo' }));
  await waitFor(() => expect(screen.queryByRole('button', { name: 'Undo' })).toBeNull());
  expect(screen.getByTestId('profile-standard').dataset.active).toBe('true');
});
