import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { LOOKS } from './looks';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

// The ids and ranges the engine allows.
const RANGES: Record<string, number> = {
  'theme.apps': 1,
  'theme.system': 1,
  'theme.transparency': 1,
  'theme.accentOnTaskbar': 1,
  'taskbar.alignment': 1,
  'taskbar.seconds': 1,
  'taskbar.taskView': 1,
  'taskbar.search': 3,
};

test('there are at least three looks and each uses only allowed values', () => {
  expect(LOOKS.length).toBeGreaterThanOrEqual(3);
  expect(new Set(LOOKS.map((l) => l.id)).size).toBe(LOOKS.length);
  for (const look of LOOKS) {
    for (const [id, value] of Object.entries(look.settings)) {
      expect(Object.keys(RANGES)).toContain(id);
      expect(Number.isInteger(value) && value >= 0 && value <= RANGES[id]!).toBe(true);
    }
    expect(look.clock.size).toBeGreaterThanOrEqual(28);
    expect(look.clock.size).toBeLessThanOrEqual(96);
  }
});

function setup() {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  const values: Record<string, number | null> = { 'theme.apps': 1, 'theme.system': 1, 'taskbar.alignment': 1 };
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 5, y: 6, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 7, y: 8 },
    ...OTHER_WIDGETS,
  };
  let pending = false;
  let before = config;
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      if (cmd === 'getState') {
        const settings = Object.fromEntries(Object.entries(values).map(([id, value]) => [id, { value, min: 0, max: 1 }]));
        return { ok: true, settings, pending, secondsLeft: pending ? 15 : 0, rollbackProblem: false };
      }
      if (cmd === 'getConfig') return { ok: true, config, autostart: false };
      if (cmd === 'setConfig') config = payload.config as Config;
      if (cmd === 'apply') {
        Object.assign(values, payload.values);
        pending = true;
        before = config;
        config = (payload.config as Config | undefined) ?? config;
      }
      if (cmd === 'undo') {
        pending = false;
        config = before;
      }
      return { ok: true };
    },
  };
  return { engine, sent, current: () => config };
}

test('choosing a look changes the preview only, Apply sends it', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Ready-made looks' }));
  await user.click(screen.getByRole('button', { name: 'Night minimal' }));

  expect(screen.getByTestId('preview').dataset.system).toBe('0');
  expect(screen.getByTestId('preview-clock')).toBeTruthy();
  expect(s.sent.some((m) => m.cmd === 'apply' || m.cmd === 'setConfig')).toBe(false);

  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.sent.some((m) => m.cmd === 'apply')).toBe(true));
  expect(s.current().clock).toMatchObject({ enabled: true, x: 5, y: 6 });
});

test('undo after a look also brings the widgets back', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Ready-made looks' }));
  await user.click(screen.getByRole('button', { name: 'Night minimal' }));
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await user.click(await screen.findByRole('button', { name: 'Undo' }));
  await waitFor(() => expect(screen.queryByRole('button', { name: 'Undo' })).toBeNull());
  await waitFor(() => expect(screen.queryByTestId('preview-clock')).toBeNull());
  expect(s.current().clock.enabled).toBe(false);
});
