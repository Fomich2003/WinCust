import { expect, test } from 'vitest';
import type { EngineState } from './engine';
import { changedValues, currentValue, pickLanguage } from './model';
import en from './i18n/en.json';
import uk from './i18n/uk.json';

const state: EngineState = {
  settings: {
    'taskbar.alignment': { value: null, min: 0, max: 1 },
    'theme.apps': { value: 0, min: 0, max: 1 },
  },
  pending: false,
  secondsLeft: 0,
  rollbackProblem: false,
};

test('an unset value shows the Windows default', () => {
  expect(currentValue(state, 'taskbar.alignment')).toBe(1);
  expect(currentValue(state, 'theme.apps')).toBe(0);
});

test('only values that differ from Windows are sent', () => {
  expect(changedValues(state, { 'theme.apps': 0, 'taskbar.alignment': 0 })).toEqual({ 'taskbar.alignment': 0 });
});

test('choosing the default of an unset value is not a change', () => {
  expect(changedValues(state, { 'taskbar.alignment': 1 })).toEqual({});
});

test('a setting the engine does not know is never sent', () => {
  expect(changedValues(state, { 'made.up': 1 })).toEqual({});
});

test('language: saved choice, then Windows, then English', () => {
  expect(pickLanguage('uk', 'en-US')).toBe('uk');
  expect(pickLanguage('', 'uk-UA')).toBe('uk');
  expect(pickLanguage('', 'pl-PL')).toBe('pl');
  expect(pickLanguage('', 'ja-JP')).toBe('en');
  expect(pickLanguage('xx', 'de-DE')).toBe('de');
});

test('both languages have the same texts and none is empty', () => {
  expect(Object.keys(uk).sort()).toEqual(Object.keys(en).sort());
  for (const text of [...Object.values(uk), ...Object.values(en)]) expect(text.trim()).not.toBe('');
});
