import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(autostartWorks = true) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let autostart = false;
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: true, x: 5, y: 6, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 7, y: 8 },
    ...OTHER_WIDGETS,
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      if (cmd === 'getState') return { ok: true, settings: {}, pending: false, secondsLeft: 0, rollbackProblem: false };
      if (cmd === 'getConfig') return { ok: true, config, autostart };
      if (cmd === 'setConfig') {
        config = payload.config as Config;
        if ('autostart' in payload) {
          if (!autostartWorks) return { ok: false, error: 'autostartFailed' };
          autostart = payload.autostart as boolean;
        }
      }
      return { ok: true };
    },
  };
  return { engine, sent, config: () => config, autostart: () => autostart };
}

const open = async (engine: Engine) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Preferences' }));
  return user;
};

test('autostart is off until the user turns it on, and nothing else is changed', async () => {
  const s = setup();
  const user = await open(s.engine);
  const box = (await screen.findByRole('checkbox', { name: 'Start with Windows' })) as HTMLInputElement;
  expect(box.checked).toBe(false);
  const before = s.config();
  await user.click(box);
  await waitFor(() => expect(s.autostart()).toBe(true));
  expect(s.config()).toEqual(before);
  await waitFor(() => expect(box.checked).toBe(true));
});

test('when Windows refuses autostart the switch shows the truth', async () => {
  const s = setup(false);
  const user = await open(s.engine);
  const box = (await screen.findByRole('checkbox', { name: 'Start with Windows' })) as HTMLInputElement;
  await user.click(box);
  await screen.findByRole('alert');
  expect(box.checked).toBe(false);
});

test('changing the language changes the window and is saved', async () => {
  const s = setup();
  const user = await open(s.engine);
  await user.selectOptions(await screen.findByRole('combobox', { name: 'Language' }), 'uk');
  await screen.findByRole('tab', { name: 'Налаштування' });
  expect(s.config().language).toBe('uk');
  expect(s.config().clock).toMatchObject({ enabled: true, x: 5, y: 6 });
});
