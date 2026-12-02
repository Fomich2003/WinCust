// Widgets that a test does not care about.
export const OTHER_WIDGETS = {
  network: { enabled: false, x: 1, y: 2 },
  disk: { enabled: false, x: 3, y: 4 },
  battery: { enabled: false, x: 5, y: 6 },
  music: { enabled: false, x: 7, y: 8 },
  notes: { enabled: false, x: 9, y: 10 },
  countdown: { enabled: false, x: 11, y: 12 },
  calendar: { enabled: false, x: 13, y: 14 },
  style: { color: '#FFFFFF', background: 0, opacity: 60, font: 0, scale: 100 },
  notesText: '',
  countdownTitle: '',
  countdownDate: '',
  myLooks: [],
  musicOnline: false,
  musicCountry: 'ua',
  restoreOffered: true,
  skins: { clock: 0, system: 0, network: 0, disk: 0, battery: 0, music: 0, countdown: 0, calendar: 0 },
};

export const DEFAULT_STYLE = OTHER_WIDGETS.style;
