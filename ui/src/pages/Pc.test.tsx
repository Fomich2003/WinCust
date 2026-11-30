import { cleanup, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, expect, test } from 'vitest';
import type { Engine, Reply } from '../engine';
import { translator } from '../model';
import { Pc } from './Pc';

afterEach(cleanup);

const pc = {
  manufacturer: 'Contoso',
  model: 'Model 7',
  board: null,
  biosVersion: 'V2',
  biosDate: null,
  cpu: 'CPU',
  uefi: true,
  secureBoot: false,
  refreshRate: 60,
  memory: [{ megabytes: 8192, ratedMts: 3200, configuredMts: 3200 }],
  gpus: ['GPU A'],
};
const advice = [
  { id: 'secureBoot', status: 'improve', source: 'https://example.com/a' },
  { id: 'memorySpeed', status: 'good', source: 'https://example.com/b' },
  { id: 'memoryModules', status: 'unknown', source: 'https://example.com/c' },
];

function engine(overrides: Partial<typeof pc> = {}) {
  const sent: { cmd: string; payload: unknown }[] = [];
  const fake: Engine = {
    async send(cmd, payload = {}): Promise<Reply> {
      sent.push({ cmd, payload });
      if (cmd === 'pcInfo') return { ok: true, pc: { ...pc, ...overrides } };
      if (cmd === 'advice') return { ok: true, advice };
      return { ok: true };
    },
  };
  return { fake, sent };
}

const open = (fake: Engine) => render(<Pc engine={fake} t={translator('en')} />);

test('shows the model and says which facts could not be read', async () => {
  open(engine().fake);
  expect(await screen.findByText('Contoso Model 7')).toBeTruthy();
  expect(screen.getAllByText('Could not read').length).toBeGreaterThan(0);
});

test('each advice shows its status', async () => {
  open(engine().fake);
  expect((await screen.findByTestId('advice-secureBoot')).textContent).toContain('Can be improved');
  expect(screen.getByTestId('advice-memorySpeed').textContent).toContain('Already good');
  expect(screen.getByTestId('advice-memoryModules').textContent).toContain('Could not read');
});

test('steps appear only for what can be improved', async () => {
  open(engine().fake);
  await screen.findByTestId('advice-secureBoot');
  expect(screen.getAllByText(/What to change/)).toHaveLength(1);
});

test('restart into BIOS needs a second click', async () => {
  const { fake, sent } = engine();
  open(fake);
  const user = userEvent.setup();
  await user.click(await screen.findByRole('button', { name: 'Restart into BIOS' }));
  expect(sent.some((m) => m.cmd === 'restartToFirmware')).toBe(false);
  await user.click(screen.getByRole('button', { name: 'Restart now' }));
  expect(sent.filter((m) => m.cmd === 'restartToFirmware').map((m) => m.payload)).toEqual([{ confirm: true }]);
});

test('no restart button without UEFI', async () => {
  open(engine({ uefi: false }).fake);
  await screen.findByText('Contoso Model 7');
  expect(screen.queryByRole('button', { name: 'Restart into BIOS' })).toBeNull();
});
