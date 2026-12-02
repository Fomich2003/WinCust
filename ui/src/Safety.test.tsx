import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup({ restoreOffered = true, restorePoint = 'idle' } = {}) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let point = restorePoint;
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 0, y: 0 },
    ...OTHER_WIDGETS,
    restoreOffered,
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      switch (cmd) {
        case 'getState':
          return {
            ok: true,
            settings: { 'taskbar.alignment': { value: 1, min: 0, max: 1, available: true } },
            pending: false,
            secondsLeft: 0,
            rollbackProblem: false,
            restorePoint: point,
          };
        case 'getConfig':
          return { ok: true, config, autostart: false };
        case 'setConfig':
          config = payload.config as Config;
          return { ok: true };
        case 'restorePoint':
          point = 'waiting';
          return { ok: true };
        case 'profiles':
          return { ok: true, active: 'standard', profiles: [{ id: 'games', changes: {} }] };
        default:
          return { ok: true };
      }
    },
  };
  return {
    engine,
    sent,
    config: () => config,
    count: (cmd: string) => sent.filter((m) => m.cmd === cmd).length,
    finish: (state: string) => (point = state),
  };
}

const open = async (engine: Engine, tab?: string) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  if (tab) await user.click(screen.getByRole('tab', { name: tab }));
  return user;
};

const changeAlignment = async (user: ReturnType<typeof userEvent.setup>) => {
  await user.click(screen.getByRole('tab', { name: 'Taskbar' }));
  await user.click(screen.getByRole('radio', { name: 'Left' }));
};

test('the Rollback tab says what WinCust never touches', async () => {
  const s = setup();
  await open(s.engine, 'Rollback');
  expect(screen.getByRole('heading', { name: 'What WinCust never touches' })).toBeTruthy();
  for (const text of [/Your files/, /Drivers, services, Defender/, /Other user accounts/, /15-second rollback/]) {
    expect(screen.getByText(text)).toBeTruthy();
  }
});

test('a restore point is created on request and its result is shown', async () => {
  const s = setup();
  const user = await open(s.engine, 'Rollback');
  await user.click(screen.getByRole('button', { name: 'Create a restore point' }));
  expect(s.count('restorePoint')).toBe(1);
  await screen.findByText('Waiting for Windows…');
  s.finish('done');
  await screen.findByText('Restore point created.');
});

test.each([
  ['failed', 'Windows could not create a restore point.'],
  ['cancelled', 'Cancelled. Nothing was changed.'],
])('a restore point that ends as %s says so', async (state, text) => {
  const s = setup({ restorePoint: state });
  await open(s.engine, 'Rollback');
  await screen.findByText(text);
});

test('with System Protection off the user can open its settings', async () => {
  const s = setup({ restorePoint: 'off' });
  const user = await open(s.engine, 'Rollback');
  await screen.findByText('System Protection is off on this PC.');
  await user.click(screen.getByRole('button', { name: 'Open System Protection' }));
  expect(s.sent.find((m) => m.cmd === 'openLink')!.payload).toEqual({ id: 'system-protection' });
});

test('the first Apply offers a restore point; continuing applies and is remembered', async () => {
  const s = setup({ restoreOffered: false });
  const user = await open(s.engine);
  await changeAlignment(user);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  expect(screen.getByRole('dialog')).toBeTruthy();
  expect(s.count('apply')).toBe(0);
  await user.click(screen.getByRole('button', { name: 'Continue without it' }));
  await waitFor(() => expect(s.count('apply')).toBe(1));
  expect(s.config().restoreOffered).toBe(true);
  expect(screen.queryByRole('dialog')).toBeNull();
});

test('choosing a restore point first starts it and applies nothing', async () => {
  const s = setup({ restoreOffered: false });
  const user = await open(s.engine);
  await changeAlignment(user);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await user.click(screen.getByRole('button', { name: 'Create a restore point first' }));
  await waitFor(() => expect(s.count('restorePoint')).toBe(1));
  expect(s.count('apply')).toBe(0);
  expect(s.config().restoreOffered).toBe(true);
});

test('after the offer was answered, Apply goes straight to Windows', async () => {
  const s = setup({ restoreOffered: true });
  const user = await open(s.engine);
  await changeAlignment(user);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  expect(screen.queryByRole('dialog')).toBeNull();
  await waitFor(() => expect(s.count('apply')).toBe(1));
});

test('a profile as the first change gets the same offer', async () => {
  const s = setup({ restoreOffered: false });
  const user = await open(s.engine, 'Games and work');
  await user.click(await screen.findByRole('button', { name: 'Switch to Games' }));
  expect(screen.getByRole('dialog')).toBeTruthy();
  expect(s.count('applyProfile')).toBe(0);
  await user.click(screen.getByRole('button', { name: 'Continue without it' }));
  await waitFor(() => expect(s.sent.find((m) => m.cmd === 'applyProfile')!.payload).toEqual({ profile: 'games' }));
});

test('saving widgets alone changes nothing in Windows and offers nothing', async () => {
  const s = setup({ restoreOffered: false });
  const user = await open(s.engine, 'Widgets');
  await user.click(screen.getByRole('checkbox', { name: 'Clock' }));
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  expect(screen.queryByRole('dialog')).toBeNull();
  await waitFor(() => expect(s.count('setConfig')).toBe(1));
  expect(s.config().restoreOffered).toBe(false);
});

test('after choosing a restore point first, the Rollback tab shows its progress', async () => {
  const s = setup({ restoreOffered: false });
  const user = await open(s.engine);
  await changeAlignment(user);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await user.click(screen.getByRole('button', { name: 'Create a restore point first' }));
  await screen.findByText('Waiting for Windows…');
  expect(screen.getByRole('tab', { name: 'Rollback' }).getAttribute('aria-selected')).toBe('true');
});
