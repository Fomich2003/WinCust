import { cleanup, render, screen, waitFor } from '@testing-library/react';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(pending: boolean) {
  const link = { up: true };
  const engine: Engine = {
    async send(cmd): Promise<Reply> {
      if (!link.up) throw new Error('no pipe');
      if (cmd === 'getState') return { ok: true, settings: {}, pending, secondsLeft: 9, rollbackProblem: false };
      if (cmd === 'getConfig') {
        return {
          ok: true,
          autostart: false,
          config: {
            language: 'en',
            wizardDone: true,
            clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
            system: { enabled: false, x: 0, y: 0 },
            ...OTHER_WIDGETS,
          },
        };
      }
      return { ok: true };
    },
  };
  return { engine, link };
}

test('a lost connection during the countdown comes back with Keep', async () => {
  const s = setup(true);
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('button', { name: 'Keep' });
  s.link.up = false;
  await screen.findByRole('alert');
  s.link.up = true;
  await screen.findByRole('button', { name: 'Keep' });
  await waitFor(() => expect(screen.queryByRole('alert')).toBeNull());
});

test('an engine that answers only later still opens the window', async () => {
  const s = setup(false);
  s.link.up = false;
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('alert');
  s.link.up = true;
  await screen.findByRole('main');
});

test('the window says it is starting while the engine has not answered yet', async () => {
  const engine: Engine = { send: () => new Promise<Reply>(() => {}) };
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  expect(screen.getByRole('status').textContent).toBe('Starting WinCust…');
});

test('another running copy of WinCust is named with its folder and how to close it', async () => {
  const engine: Engine = {
    send: async () => ({ ok: false, error: 'otherCopy', path: 'C:\Old\WinCust\WinCustEngine.exe' }),
  };
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  const alert = await screen.findByRole('alert');
  expect(alert.textContent).toContain('C:\Old\WinCust');
  expect(alert.textContent).toContain('Exit');
});
