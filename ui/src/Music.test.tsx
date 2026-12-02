import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(musicOnline = false) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 0, y: 0 },
    ...OTHER_WIDGETS,
    musicOnline,
    musicCountry: 'ua',
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      switch (cmd) {
        case 'getState':
          return { ok: true, settings: {}, pending: false, secondsLeft: 0, rollbackProblem: false };
        case 'getConfig':
          return { ok: true, config, autostart: false };
        case 'setConfig':
          config = payload.config as Config;
          return { ok: true };
        case 'music':
          if (!config.musicOnline) return { ok: false, error: 'notAllowed' };
          return {
            ok: true,
            country: payload.country,
            songs: Array.from({ length: 10 }, (_, i) => ({ artist: `Artist ${i + 1}`, title: `Song ${i + 1}` })),
            stations: [{ name: 'Kiss FM' }, { name: 'Lux FM' }],
            spotify: payload.country === 'pl',
            chartMissing: false,
          };
        default:
          return { ok: true };
      }
    },
  };
  return { engine, sent, config: () => config, count: (cmd: string) => sent.filter((m) => m.cmd === cmd).length };
}

const open = async (engine: Engine) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Music' }));
  return user;
};

test('nothing goes online until the user allows it', async () => {
  const s = setup(false);
  const user = await open(s.engine);
  expect(screen.getByText(/radio-browser.info/)).toBeTruthy();
  expect(s.count('music')).toBe(0);
  await user.click(screen.getByRole('button', { name: 'Allow and load' }));
  await waitFor(() => expect(s.config().musicOnline).toBe(true));
  await screen.findByRole('button', { name: 'Play Song 1 by Artist 1' });
  expect(s.sent.find((m) => m.cmd === 'music')!.payload).toEqual({ country: 'ua' });
});

test('top 10 and two stations; a song and a station open by their number', async () => {
  const s = setup(true);
  const user = await open(s.engine);
  const songs = await screen.findAllByRole('button', { name: /^Play / });
  expect(songs).toHaveLength(10);
  expect(screen.getByText(/on YouTube/)).toBeTruthy();
  await user.click(songs[2]!);
  expect(s.sent.find((m) => m.cmd === 'openSong')!.payload).toEqual({ index: 2 });
  await user.click(screen.getByRole('button', { name: 'Listen to Lux FM' }));
  expect(s.sent.find((m) => m.cmd === 'openStation')!.payload).toEqual({ index: 1 });
});

test('choosing a country loads it, remembers it and says when Spotify is used', async () => {
  const s = setup(true);
  const user = await open(s.engine);
  await screen.findAllByRole('button', { name: /^Play / });
  await user.selectOptions(screen.getByRole('combobox', { name: 'Country' }), 'pl');
  await waitFor(() => expect(s.sent.filter((m) => m.cmd === 'music').at(-1)!.payload).toEqual({ country: 'pl' }));
  await screen.findByText(/in Spotify/);
  await waitFor(() => expect(s.config().musicCountry).toBe('pl'));
});

test('online music can be turned off again', async () => {
  const s = setup(true);
  const user = await open(s.engine);
  await screen.findAllByRole('button', { name: /^Play / });
  await user.click(screen.getByRole('button', { name: 'Stop going online' }));
  await waitFor(() => expect(s.config().musicOnline).toBe(false));
  expect(screen.queryAllByRole('button', { name: /^Play / })).toHaveLength(0);
});
