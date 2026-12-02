import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(livelyInstalled = false) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let checks = 0;
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      switch (cmd) {
        case 'getState':
          return { ok: true, settings: {}, pending: false, secondsLeft: 0, rollbackProblem: false };
        case 'getConfig':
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
        case 'wallpaperApps':
          checks++;
          return {
            ok: true,
            apps: [
              { id: 'wallpaperengine', name: 'Wallpaper Engine', installed: true, getLink: 'wallpaper-engine-get' },
              { id: 'lively', name: 'Lively Wallpaper', installed: livelyInstalled || checks > 1, getLink: 'lively-get' },
            ],
          };
        default:
          return { ok: true };
      }
    },
  };
  return { engine, sent };
}

const open = async (engine: Engine) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Wallpapers' }));
  return user;
};

test('installed apps can be opened, missing ones show where to get them', async () => {
  const s = setup();
  const user = await open(s.engine);
  const engineRow = await screen.findByTestId('wallpaper-wallpaperengine');
  expect(engineRow.textContent).toContain('Installed');
  const livelyRow = screen.getByTestId('wallpaper-lively');
  expect(livelyRow.textContent).toContain('Not found');

  await user.click(screen.getByRole('button', { name: 'Open Wallpaper Engine' }));
  expect(s.sent.find((m) => m.cmd === 'openWallpaperApp')!.payload).toEqual({ app: 'wallpaperengine' });
  await user.click(screen.getByRole('button', { name: 'Get Lively Wallpaper' }));
  expect(s.sent.find((m) => m.cmd === 'openLink')!.payload).toEqual({ link: 'lively-get' });
  expect(screen.queryByRole('button', { name: 'Open Lively Wallpaper' })).toBeNull();
});

test('checking again finds an app installed meanwhile', async () => {
  const s = setup();
  const user = await open(s.engine);
  await screen.findByTestId('wallpaper-lively');
  await user.click(screen.getByRole('button', { name: 'Check again' }));
  await waitFor(() => expect(screen.getByRole('button', { name: 'Open Lively Wallpaper' })).toBeTruthy());
});

test('Windows wallpaper settings can be opened', async () => {
  const s = setup(true);
  const user = await open(s.engine);
  await user.click(await screen.findByRole('button', { name: 'Windows wallpaper settings' }));
  expect(s.sent.find((m) => m.cmd === 'openLink')!.payload).toEqual({ link: 'windows-wallpaper' });
});
