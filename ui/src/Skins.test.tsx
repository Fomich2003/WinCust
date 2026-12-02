import { cleanup, render, screen, waitFor, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { SKINS } from './skins';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

// Must match SkinCount in engine/core/widget_content.h.
const ENGINE_COUNTS = { clock: 5, system: 3, network: 2, disk: 2, battery: 2, music: 2, countdown: 2, calendar: 2 };

test('the window offers exactly the looks the engine can draw', () => {
  for (const [widget, count] of Object.entries(ENGINE_COUNTS)) {
    expect(SKINS[widget as keyof typeof SKINS]).toHaveLength(count);
  }
});

function setup() {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: true, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
    system: { enabled: true, x: 0, y: 0 },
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
  return { engine, sent, current: () => config };
}

test('a clock look is picked from a gallery, shown at once and saved on Apply', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Widgets' }));

  const gallery = screen.getByRole('group', { name: 'Clock look' });
  expect(within(gallery).getAllByRole('button')).toHaveLength(5);
  await user.click(within(gallery).getByRole('button', { name: 'Analog' }));
  expect(within(gallery).getByRole('button', { name: 'Analog' }).getAttribute('aria-pressed')).toBe('true');
  expect(screen.getByTestId('preview-clock').dataset.skin).toBe('3');
  expect(s.sent.some((m) => m.cmd === 'setConfig')).toBe(false);

  await user.click(within(screen.getByRole('group', { name: 'CPU and memory look' })).getByRole('button', { name: 'Bars' }));
  expect(screen.getByTestId('preview-system').dataset.skin).toBe('1');

  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().skins).toMatchObject({ clock: 3, system: 1 }));
});

test('a widget that is off shows no gallery', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Widgets' }));
  expect(screen.queryByRole('group', { name: 'Calendar look' })).toBeNull();
  await user.click(screen.getByRole('checkbox', { name: 'Calendar' }));
  expect(screen.getByRole('group', { name: 'Calendar look' })).toBeTruthy();
});
