import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup() {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 10, y: 20, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 30, y: 40 },
    ...OTHER_WIDGETS,
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      if (cmd === 'getState') return { ok: true, settings: {}, pending: false, secondsLeft: 0, rollbackProblem: false };
      if (cmd === 'getConfig') return { ok: true, config, autostart: false };
      if (cmd === 'setConfig') config = payload.config as Config;
      return { ok: true };
    },
  };
  return {
    engine,
    count: (cmd: string) => sent.filter((m) => m.cmd === cmd).length,
    current: () => config,
    dragClock: (x: number, y: number) => {
      config = { ...config, clock: { ...config.clock, x, y } };
    },
    last: (cmd: string) => sent.filter((m) => m.cmd === cmd).at(-1)?.payload,
  };
}

const open = async (engine: Engine) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Widgets' }));
  return user;
};

test('a widget appears in the preview at once and on the desktop only after Apply', async () => {
  const s = setup();
  const user = await open(s.engine);
  expect(screen.queryByTestId('preview-clock')).toBeNull();
  await user.click(screen.getByRole('checkbox', { name: 'Clock' }));
  expect(screen.getByTestId('preview-clock')).toBeTruthy();
  expect(s.count('setConfig')).toBe(0);

  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().clock.enabled).toBe(true));
  expect(s.count('apply')).toBe(0);
});

test('applying keeps a place the user dragged the widget to meanwhile', async () => {
  const s = setup();
  const user = await open(s.engine);
  await user.click(screen.getByRole('checkbox', { name: 'Clock' }));
  s.dragClock(700, 300);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().clock.enabled).toBe(true));
  expect(s.current().clock).toMatchObject({ x: 700, y: 300 });
});

test('Apply is off again after the widgets are saved', async () => {
  const s = setup();
  const user = await open(s.engine);
  await user.click(screen.getByRole('checkbox', { name: 'CPU and memory' }));
  const apply = screen.getByRole('button', { name: 'Apply to Windows' }) as HTMLButtonElement;
  expect(apply.disabled).toBe(false);
  await user.click(apply);
  await waitFor(() => expect(apply.disabled).toBe(true));
  expect(s.current().system.enabled).toBe(true);
});

test('every widget has its switch, its preview and is saved on Apply', async () => {
  const s = setup();
  const user = await open(s.engine);
  const names = { network: 'Network speed', disk: 'Disk space', battery: 'Battery', music: 'Music' } as const;
  for (const [id, name] of Object.entries(names)) {
    await user.click(screen.getByRole('checkbox', { name }));
    expect(screen.getByTestId(`preview-${id}`)).toBeTruthy();
  }
  expect(s.count('setConfig')).toBe(0);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().music.enabled).toBe(true));
  expect(s.current().network).toEqual({ ...OTHER_WIDGETS.network, enabled: true });
  expect(s.current().disk.enabled).toBe(true);
  expect(s.current().battery.enabled).toBe(true);
  expect(s.current().system.enabled).toBe(false);
});

test('moving widgets is switched on and off, and off when the tab is left', async () => {
  const s = setup();
  const user = await open(s.engine);
  await user.click(screen.getByRole('button', { name: 'Move widgets' }));
  expect(s.last('editWidgets')).toEqual({ on: true });
  await user.click(screen.getByRole('button', { name: 'Done moving' }));
  expect(s.last('editWidgets')).toEqual({ on: false });

  await user.click(screen.getByRole('button', { name: 'Move widgets' }));
  await user.click(screen.getByRole('tab', { name: 'Theme' }));
  expect(s.last('editWidgets')).toEqual({ on: false });
});
