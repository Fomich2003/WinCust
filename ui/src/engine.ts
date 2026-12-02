// Talks to WinCustEngine. The message format is described in shared/protocol.md.

export interface SettingState {
  value: number | null; // null: not set in the registry, Windows uses its default
  min: number;
  max: number;
  available?: boolean; // false: this PC does not offer it
}

export interface EngineState {
  settings: Record<string, SettingState>;
  pending: boolean;
  secondsLeft: number;
  rollbackProblem: boolean;
  restorePoint?: string; // idle, waiting, done, off, failed, cancelled
}

export interface InstalledApp {
  id: string;
  name: string;
  version: string;
  replaced: boolean; // WinCust already does what this app does
}

export interface Account {
  name: string;
  current: boolean;
}

export interface PcInfo {
  manufacturer: string | null;
  model: string | null;
  board: string | null;
  biosVersion: string | null;
  biosDate: string | null;
  cpu: string | null;
  uefi: boolean | null;
  secureBoot: boolean | null;
  refreshRate: number | null;
  memory: { megabytes: number; ratedMts: number | null; configuredMts: number | null }[] | null;
  gpus: string[];
}

export interface Advice {
  id: string;
  status: 'good' | 'improve' | 'unknown';
  source: string;
}

export interface WidgetPlace {
  enabled: boolean;
  x: number;
  y: number;
}

export interface Config {
  language: string;
  wizardDone: boolean;
  clock: { enabled: boolean; x: number; y: number; size: number; showDate: boolean; showSeconds: boolean };
  system: WidgetPlace;
  network: WidgetPlace;
  disk: WidgetPlace;
  battery: WidgetPlace;
  music: WidgetPlace;
  notes: WidgetPlace;
  countdown: WidgetPlace;
  calendar: WidgetPlace;
  style: { color: string; background: number; opacity: number; font: number; scale: number };
  notesText: string;
  countdownTitle: string;
  countdownDate: string;
  myLooks: SavedLook[];
  musicOnline: boolean;
  musicCountry: string;
  restoreOffered: boolean; // the restore point was offered before the first change
  skins: Record<'clock' | 'system' | 'network' | 'disk' | 'battery' | 'music' | 'countdown' | 'calendar', number>;
}

export interface SavedLook {
  name: string;
  settings: Record<string, number>;
  widgets: Record<string, unknown>;
}

export type Reply = { ok: boolean; error?: string } & Record<string, unknown>;

export interface Engine {
  send(cmd: string, payload?: Record<string, unknown>): Promise<Reply>;
}
