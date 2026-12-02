import type { EngineState } from './engine';
import de from './i18n/de.json';
import en from './i18n/en.json';
import es from './i18n/es.json';
import fr from './i18n/fr.json';
import pl from './i18n/pl.json';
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
  'taskbar.combine': 0,
  'taskbar.badges': 1,
  'taskbar.flashing': 1,
  'taskbar.desktopCorner': 1,
  'start.layout': 0,
  'start.recommendations': 1,
  'start.recentItems': 1,
  'start.recentApps': 1,
  'start.allPins': 0,
  'explorer.hideExtensions': 1,
  'explorer.hidden': 2,
  'explorer.openTo': 2,
  'explorer.compact': 0,
  'explorer.checkBoxes': 0,
  'theme.accentOnTitles': 0,
  'game.mode': 1,
  'power.acMode': 0,
  'anim.client': 1,
  'anim.minimize': 1,
  'anim.menu': 1,
  'visual.shadow': 1,
  'visual.dragFull': 1,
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

// Every language of the window, written in itself. Must match kLanguages in engine/core/config.h.
export const LANGUAGES = [
  { code: 'uk', name: 'Українська' },
  { code: 'en', name: 'English' },
  { code: 'pl', name: 'Polski' },
  { code: 'de', name: 'Deutsch' },
  { code: 'es', name: 'Español' },
  { code: 'fr', name: 'Français' },
] as const;

export type Language = (typeof LANGUAGES)[number]['code'];
export type TextKey = keyof typeof en;

export function pickLanguage(saved: string, system: string): Language {
  const known = (code: string) => LANGUAGES.some((l) => l.code === code);
  if (known(saved)) return saved as Language;
  const prefix = system.toLowerCase().slice(0, 2);
  return known(prefix) ? (prefix as Language) : 'en';
}

const TEXTS: Record<Language, Record<TextKey, string>> = { uk, en, pl, de, es, fr };

export function translator(language: Language) {
  return (key: TextKey, values: Record<string, string | number> = {}) =>
    Object.entries(values).reduce((text, [name, value]) => text.replace(`{${name}}`, String(value)), TEXTS[language][key]);
}

export type Translate = ReturnType<typeof translator>;
