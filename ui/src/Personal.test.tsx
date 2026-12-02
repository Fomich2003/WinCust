import { cleanup, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import { App } from './App';
import type { Config, Engine, Reply } from './engine';
import { DEFAULT_STYLE, OTHER_WIDGETS } from './testing';

afterEach(cleanup);

function setup(extra: Partial<Config> = {}) {
  const sent: { cmd: string; payload: Record<string, unknown> }[] = [];
  const values: Record<string, number | null> = { 'theme.apps': 1, 'taskbar.alignment': null };
  let config: Config = {
    language: 'en',
    wizardDone: true,
    clock: { enabled: false, x: 0, y: 0, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 0, y: 0 },
    ...OTHER_WIDGETS,
    style: DEFAULT_STYLE,
    notesText: '',
    countdownTitle: '',
    countdownDate: '',
    myLooks: [],
    ...extra,
  };
  const engine: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      if (cmd === 'getState') {
        return {
          ok: true,
          settings: Object.fromEntries(Object.entries(values).map(([id, value]) => [id, { value, min: 0, max: 1, available: true }])),
          pending: false,
          secondsLeft: 0,
          rollbackProblem: false,
        };
      }
      if (cmd === 'getConfig') return { ok: true, config, autostart: false };
      if (cmd === 'setConfig') config = payload.config as Config;
      return { ok: true };
    },
  };
  return { engine, sent, current: () => config, last: (cmd: string) => sent.filter((m) => m.cmd === cmd).at(-1)?.payload };
}

const open = async (engine: Engine, tab: string) => {
  render(<App engine={engine} systemLanguage="en-US" pollMs={20} />);
  await screen.findByRole('main');
  const user = userEvent.setup();
  await user.click(screen.getByRole('tab', { name: tab }));
  return user;
};

test('widget style shows in the preview at once and is saved on Apply', async () => {
  const s = setup({ clock: { enabled: true, x: 0, y: 0, size: 60, showDate: true, showSeconds: false } });
  const user = await open(s.engine, 'Widgets');
  await user.click(screen.getByRole('radio', { name: 'Light panel' }));
  await user.click(screen.getByRole('button', { name: 'Color Mint' }));
  const clock = screen.getByTestId('preview-clock');
  expect(clock.dataset.background).toBe('2');
  expect(clock.style.color).toBe('rgb(127, 214, 189)');
  expect(s.sent.some((m) => m.cmd === 'setConfig')).toBe(false);
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().style).toMatchObject({ background: 2, color: '#7FD6BD' }));
});

test('note, countdown and calendar have their settings and previews', async () => {
  const s = setup();
  const user = await open(s.engine, 'Widgets');
  await user.click(screen.getByRole('checkbox', { name: 'Note' }));
  await user.type(screen.getByRole('textbox', { name: 'Note text' }), 'Buy bread');
  await user.click(screen.getByRole('checkbox', { name: 'Countdown' }));
  await user.type(screen.getByRole('textbox', { name: 'Countdown title' }), 'Holidays');
  await user.type(screen.getByLabelText('Countdown date'), '2030-01-01');
  await user.click(screen.getByRole('checkbox', { name: 'Calendar' }));
  expect(screen.getByTestId('preview-notes').textContent).toContain('Buy bread');
  expect(screen.getByTestId('preview-countdown').textContent).toContain('Holidays');
  expect(screen.getByTestId('preview-calendar')).toBeTruthy();
  await user.click(screen.getByRole('button', { name: 'Apply to Windows' }));
  await waitFor(() => expect(s.current().notes.enabled).toBe(true));
  expect(s.current()).toMatchObject({ notesText: 'Buy bread', countdownTitle: 'Holidays', countdownDate: '2030-01-01' });
  expect(s.current().calendar.enabled).toBe(true);
});

test('the current look can be saved under a name and applied later', async () => {
  const s = setup();
  const user = await open(s.engine, 'Theme');
  await user.click(screen.getAllByRole('radio', { name: 'Dark' })[0]!);
  await user.click(screen.getByRole('tab', { name: 'Ready-made looks' }));
  await user.type(screen.getByRole('textbox', { name: 'Name of the look' }), 'My dark');
  await user.click(screen.getByRole('button', { name: 'Save current look' }));
  await waitFor(() => expect(s.current().myLooks).toHaveLength(1));
  expect(s.current().myLooks[0]).toMatchObject({ name: 'My dark', settings: { 'theme.apps': 0 } });
  expect(s.sent.some((m) => m.cmd === 'apply')).toBe(false);

  await user.click(screen.getByRole('button', { name: 'Use My dark' }));
  expect(screen.getByTestId('preview').dataset.apps).toBe('0');
});

test('a look can be deleted', async () => {
  const look = { name: 'Old', settings: { 'theme.apps': 0 }, widgets: {} };
  const s = setup({ myLooks: [look] });
  const user = await open(s.engine, 'Ready-made looks');
  await user.click(screen.getByRole('button', { name: 'Delete Old' }));
  await waitFor(() => expect(s.current().myLooks).toHaveLength(0));
});

test('looks can be shared as text and added back', async () => {
  const look = { name: 'Shared', settings: { 'theme.apps': 0 }, widgets: {} };
  const s = setup({ myLooks: [look] });
  const user = await open(s.engine, 'Ready-made looks');
  const shared = (screen.getByRole('textbox', { name: 'Your looks as text' }) as HTMLTextAreaElement).value;
  expect(JSON.parse(shared)).toEqual([look]);

  const box = screen.getByRole('textbox', { name: 'Paste looks here' });
  await user.click(box);
  await user.paste(JSON.stringify([{ name: 'From a friend', settings: { 'theme.system': 0 }, widgets: {} }]));
  await user.click(screen.getByRole('button', { name: 'Add looks' }));
  await waitFor(() => expect(s.current().myLooks.map((l) => l.name)).toEqual(['Shared', 'From a friend']));
});

test('text that is not a list of looks is refused without saving', async () => {
  const s = setup();
  const user = await open(s.engine, 'Ready-made looks');
  await user.click(screen.getByRole('textbox', { name: 'Paste looks here' }));
  await user.paste('not json');
  await user.click(screen.getByRole('button', { name: 'Add looks' }));
  expect(await screen.findByText('This text is not a list of looks.')).toBeTruthy();
  expect(s.sent.some((m) => m.cmd === 'setConfig')).toBe(false);
});
