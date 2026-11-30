import type { Engine, Reply } from './engine';

// Development only: an in-memory stand-in so the window can be opened in a browser. It changes nothing in Windows.
export function createDemoEngine(): Engine {
  const values: Record<string, number | null> = {
    'theme.apps': 0,
    'theme.system': 0,
    'theme.transparency': 1,
    'theme.accentOnTaskbar': 0,
    'taskbar.alignment': null,
    'taskbar.seconds': null,
    'taskbar.taskView': null,
    'taskbar.search': 2,
  };
  let before: Record<string, number | null> | null = null;
  let deadline = 0;
  let config: unknown = {
    language: '',
    wizardDone: false,
    clock: { enabled: false, x: 100, y: 100, size: 60, showDate: true, showSeconds: false },
    system: { enabled: false, x: 100, y: 260 },
    network: { enabled: false, x: 100, y: 340 },
    disk: { enabled: false, x: 100, y: 420 },
    battery: { enabled: false, x: 100, y: 500 },
    music: { enabled: false, x: 100, y: 560 },
  };
  const rollBack = () => {
    if (before) Object.assign(values, before);
    before = null;
  };

  return {
    async send(cmd, payload = {}): Promise<Reply> {
      if (before && Date.now() >= deadline) rollBack();
      switch (cmd) {
        case 'getState':
          return {
            ok: true,
            settings: Object.fromEntries(
              Object.entries(values).map(([id, value]) => [id, { value, min: 0, max: id === 'taskbar.search' ? 3 : 1 }]),
            ),
            pending: before !== null,
            secondsLeft: before ? Math.ceil((deadline - Date.now()) / 1000) : 0,
            rollbackProblem: false,
          };
        case 'getConfig':
          return { ok: true, config, autostart: false };
        case 'setConfig':
          config = payload.config;
          return { ok: true };
        case 'apply':
          before = { ...values };
          deadline = Date.now() + 15000;
          Object.assign(values, payload.values);
          return { ok: true, secondsLeft: 15 };
        case 'keep':
          before = null;
          return { ok: true };
        case 'undo':
          rollBack();
          return { ok: true };
        case 'installedApps':
          return {
            ok: true,
            apps: [
              { id: 'rainmeter', name: 'Rainmeter', version: '4.5', replaced: true },
              { id: 'windhawk', name: 'Windhawk', version: '1.7', replaced: false },
              { id: 'translucenttb', name: 'TranslucentTB', version: '2026.2', replaced: false },
            ],
          };
        case 'accounts':
          return { ok: true, accounts: [{ name: 'Demo', current: true }, { name: 'Guest', current: false }] };
        case 'pcInfo':
          return { ok: true, pc: { manufacturer: 'Demo', model: 'PC', board: null, biosVersion: '1.0', biosDate: null, cpu: 'Demo CPU', uefi: true, secureBoot: true, refreshRate: 60, memory: [{ megabytes: 8192, ratedMts: 3200, configuredMts: 2666 }], gpus: ['Demo GPU'] } };
        case 'advice':
          return { ok: true, advice: [{ id: 'secureBoot', status: 'good', source: 'https://example.com' }, { id: 'memorySpeed', status: 'improve', source: 'https://example.com' }] };
        case 'restoreAll':
          return { ok: true, changedOutside: [], failed: [] };
        default:
          return { ok: false, error: 'unknownCommand' };
      }
    },
  };
}
