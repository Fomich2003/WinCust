import type { EngineState } from './engine';
import en from './i18n/en.json';
import uk from './i18n/uk.json';

// What Windows 11 uses when the value is not set in the registry.
const DEFAULTS: Record<string, number> = {
  'theme.apps': 1,
  'theme.system': 1,
  'theme.transparency': 1,
  'theme.accentOnTaskbar': 0,
  'taskbar.alignment': 1,
  'taskbar.seconds': 0,
  'taskbar.taskView': 1,
  'taskbar.search': 2,
};

export type Draft = Record<string, number>;

export function currentValue(state: EngineState, id: string): number {
  return state.settings[id]?.value ?? DEFAULTS[id] ?? 0;
}

export function changedValues(state: EngineState, draft: Draft): Draft {
  return Object.fromEntries(
    Object.entries(draft).filter(([id, value]) => id in state.settings && value !== currentValue(state, id)),
  );
}

export type Language = 'uk' | 'en';
export type TextKey = keyof typeof en;

export function pickLanguage(saved: '' | Language, system: string): Language {
  if (saved) return saved;
  return system.toLowerCase().startsWith('uk') ? 'uk' : 'en';
}

const TEXTS: Record<Language, Record<TextKey, string>> = { uk, en };

export function translator(language: Language) {
  return (key: TextKey, values: Record<string, string | number> = {}) =>
    Object.entries(values).reduce((text, [name, value]) => text.replace(`{${name}}`, String(value)), TEXTS[language][key]);
}

export type Translate = ReturnType<typeof translator>;
