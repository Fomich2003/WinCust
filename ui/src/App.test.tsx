import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

// An in-memory engine that behaves like the real one for these messages.
class FakeEngine implements Engine {
  sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  values: Record<string, number | null> = { 'theme.apps': 1, 'taskbar.alignment': null, 'taskbar.seconds': 0 };
  before: Record<string, number | null> | null = null;
  wizardDone: boolean;

  constructor(wizardDone = true) {
    this.wizardDone = wizardDone;
  }

  async send(cmd: string, payload: Record<string, unknown> = {}): Promise<Reply> {
    this.sent.push({ cmd, payload });
    switch (cmd) {
      case 'getState':
        return {
          ok: true,
          settings: Object.fromEntries(
            Object.entries(this.values).map(([id, value]) => [id, { value, min: 0, max: 1 }]),
          ),
          pending: this.before !== null,
          secondsLeft: this.before ? 15 : 0,
          rollbackProblem: false,
        };
      case 'getConfig':
        return {
          ok: true,
          autostart: false,
          config: {
            language: 'en',
            wizardDone: this.wizardDone,
            clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
            system: { enabled: false, x: 0, y: 0 },
            ...OTHER_WIDGETS,
          },
        };
      case 'apply':
        this.before = { ...this.values };
        Object.assign(this.values, payload.values);
        return { ok: true, secondsLeft: 15 };
      case 'keep':
        this.before = null;
        return { ok: true };
      case 'undo':
        this.values = this.before ?? this.values;
        this.before = null;
        return { ok: true };
      case 'installedApps':
        return {
          ok: true,
          apps: [
            { id: 'windhawk', name: 'Windhawk', version: '1.7.3', replaced: false },
            { id: 'rainmeter', name: 'Rainmeter', version: '4.5.28', replaced: true },
          ],
        };
      case 'accounts':
        return { ok: true, accounts: [{ name: 'first', current: true }, { name: 'second', current: false }] };
      default:
        return { ok: true };
    }
  }
  commands(cmd: string) {
    return this.sent.filter((m) => m.cmd === cmd);
  }
}

const open = async (engine: FakeEngine) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  return userEvent.setup();
};

test('changing a control updates the preview and sends nothing to Windows', async () => {
  const engine = new FakeEngine();
  const user = await open(engine);
  expect(screen.getByTestId('preview').dataset.alignment).toBe('1');
  await user.click(screen.getByRole('radio', { name: 'Left' }));
  expect(screen.getByTestId('preview').dataset.alignment).toBe('0');
  expect(engine.commands('apply')).toHaveLength(0);
});

test('Apply is disabled until something differs, then sends only what changed', async () => {
  const engine = new FakeEngine();
  const user = await open(engine);
  const apply = screen.getByRole('button', { name: 'Apply to Windows' });
  expect((apply as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole('radio', { name: 'Left' }));
  await user.click(apply);
  expect(engine.commands('apply').map((m) => m.payload)).toEqual([{ values: { 'taskbar.alignment': 0 } }]);
});

test('after Apply the countdown offers Keep, which confirms', async () => {
  const engine = new FakeEngine();
  const user = await open(engine);
  await user.click(screen.getByRole('radio', { name: 'Left' }));
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await screen.findByText(/15/);
  await user.click(screen.getByRole('button', { name: 'Keep' }));
  await waitFor(() => expect(screen.queryByRole('button', { name: 'Keep' })).toBeNull());
  expect(engine.commands('keep')).toHaveLength(1);
});

test('Undo returns the preview to what Windows has', async () => {
  const engine = new FakeEngine();
  const user = await open(engine);
  await user.click(screen.getByRole('radio', { name: 'Left' }));
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await user.click(await screen.findByRole('button', { name: 'Undo' }));
  await waitFor(() => expect(screen.getByTestId('preview').dataset.alignment).toBe('1'));
});

test('a rollback by the engine shows up in the window', async () => {
  const engine = new FakeEngine();
  const user = await open(engine);
  await user.click(screen.getByRole('radio', { name: 'Left' }));
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await screen.findByRole('button', { name: 'Keep' });
  engine.values = engine.before!;
  engine.before = null;
  await waitFor(() => expect(screen.queryByRole('button', { name: 'Keep' })).toBeNull());
  expect(screen.getByTestId('preview').dataset.alignment).toBe('1');
});

test('an unreachable engine shows an error instead of an empty window', async () => {
  const engine: Engine = { send: () => Promise.reject(new Error('no pipe')) };
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  expect(await screen.findByRole('alert')).toBeTruthy();
});

test('first launch: apps, language, user, then the main window', async () => {
  const engine = new FakeEngine(false);
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  const user = userEvent.setup();
  await screen.findByRole('heading', { name: 'Other customization apps' });
  await user.click(screen.getByRole('button', { name: 'Next' }));
  await screen.findByRole('heading', { name: 'Language' });
  await user.click(screen.getByRole('button', { name: 'Next' }));
  await screen.findByRole('heading', { name: 'Windows user' });
  await user.click(screen.getByRole('button', { name: 'Open WinCust' }));
  await screen.findByRole('main');
  const saved = engine.commands('setConfig').at(-1)!.payload.config as { wizardDone: boolean };
  expect(saved.wizardDone).toBe(true);
  expect(engine.commands('apply')).toHaveLength(0);
});

test('every found app is kept unless the user asks, and removal needs a confirmation', async () => {
  const engine = new FakeEngine(false);
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  const user = userEvent.setup();
  const keeps = await screen.findAllByRole('radio', { name: 'Keep' });
  expect(keeps).toHaveLength(2);
  for (const keep of keeps) expect((keep as HTMLInputElement).checked).toBe(true);

  await user.click(screen.getAllByRole('radio', { name: 'Remove' })[1]!);
  expect(engine.commands('uninstallApp')).toHaveLength(0);
  await user.click(screen.getByRole('button', { name: 'Start the uninstaller' }));
  expect(engine.commands('uninstallApp').map((m) => m.payload)).toEqual([{ app: 'rainmeter', confirm: true }]);
});

test('choosing another account explains to sign in there and cannot continue', async () => {
  const engine = new FakeEngine(false);
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  const user = userEvent.setup();
  await user.click(await screen.findByRole('button', { name: 'Next' }));
  await user.click(await screen.findByRole('button', { name: 'Next' }));
  await user.click(await screen.findByRole('radio', { name: /second/ }));
  expect(screen.getByText(/Sign in to that account/)).toBeTruthy();
  expect((screen.getByRole('button', { name: 'Open WinCust' }) as HTMLButtonElement).disabled).toBe(true);
});
