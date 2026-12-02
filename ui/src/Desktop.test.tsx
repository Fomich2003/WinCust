import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Engine, Reply } from './engine';
import en from './i18n/en.json';
import { LANGUAGES } from './model';
import { OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(picture = true) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  let pending = false;
  let language = 'en';
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      switch (cmd) {
        case 'getState':
          return { ok: true, settings: {}, pending, secondsLeft: pending ? 15 : 0, rollbackProblem: false };
        case 'getConfig':
          return {
            ok: true,
            autostart: false,
            config: {
              language,
              wizardDone: true,
              clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
              system: { enabled: false, x: 0, y: 0 },
              ...OTHER_WIDGETS,
            },
          };
        case 'setConfig':
          language = (payload.config as { language: string }).language;
          return { ok: true };
        case 'desktopPreview':
          return picture ? { ok: true, version: sent.length, aspect: 16 / 9 } : { ok: false, error: 'noPicture' };
        case 'pickWallpaper':
          pending = true;
          return { ok: true, secondsLeft: 15 };
        case 'wallpaperApps':
          return { ok: true, apps: [] };
        default:
          return { ok: true };
      }
    },
  };
  return { engine, sent };
}

test('the preview shows the real wallpaper of this PC', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  await waitFor(() =>
    expect(screen.getByTestId('preview').style.backgroundImage).toContain('https://desktop.wincust.example/desktop.jpg?v='),
  );
});

test('without a picture the preview keeps its painted background', async () => {
  const s = setup(false);
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  await waitFor(() => expect(s.sent.some((m) => m.cmd === 'desktopPreview')).toBe(true));
  expect(screen.getByTestId('preview').style.backgroundImage).toBe('');
});

test('choosing a picture starts the usual countdown', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Wallpapers' }));
  await user.click(screen.getByRole('button', { name: 'Choose a picture' }));
  expect(s.sent.some((m) => m.cmd === 'pickWallpaper')).toBe(true);
  await screen.findByRole('button', { name: 'Keep' });
  expect(screen.getByText(/slideshow or Spotlight/)).toBeTruthy();
});

test('every language has every text', async () => {
  const keys = Object.keys(en).sort();
  for (const { code } of LANGUAGES) {
    const texts = (await import(`./i18n/${code}.json`)).default as Record<string, string>;
    expect(Object.keys(texts).sort(), code).toEqual(keys);
    for (const [key, value] of Object.entries(texts)) {
      expect(value.trim(), `${code}.${key}`).not.toBe('');
      const wanted = (en as Record<string, string>)[key]!.match(/\{\w+\}/g) ?? [];
      for (const placeholder of wanted) expect(value, `${code}.${key}`).toContain(placeholder);
    }
  }
});

test('the language can be switched to any of them', async () => {
  const s = setup();
  render(<App engine={s.engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: 'Preferences' }));
  const select = screen.getByRole('combobox', { name: 'Language' });
  expect((select as HTMLSelectElement).options).toHaveLength(LANGUAGES.length);
  await user.selectOptions(select, 'pl');
  await screen.findByRole('tab', { name: 'Ustawienia' });
});
