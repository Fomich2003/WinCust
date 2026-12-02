import type { Translate } from './model';
import { FONTS, SIMPLE_WIDGETS, type SimpleWidget, type WidgetSettings } from './pages/Widgets';

interface Props {
  get: (id: string) => number;
  widgets: WidgetSettings;
  tab: string;
  t: Translate;
}

const SAMPLES: Record<SimpleWidget, string> = {
  system: 'CPU 4%\nRAM 41%',
  network: '↓ 1.2 MB/s\n↑ 80 KB/s',
  disk: 'C: 120 / 476 GB',
  battery: 'BAT 85%',
  music: '♪ Track\nArtist',
};

// An approximate picture of the desktop. It shows the draft, never the real Windows.
export function Preview({ get, widgets, tab, t }: Props) {
  const search = get('taskbar.search');
  const { clock, style } = widgets;
  const side = SIMPLE_WIDGETS.filter((id) => widgets[id].enabled);
  const alpha = Math.round((style.opacity / 100) * 255).toString(16).padStart(2, '0');
  const look = {
    color: style.color,
    fontFamily: FONTS[style.font] ?? FONTS[0],
    background: style.background === 0 ? undefined : (style.background === 2 ? '#FFFFFF' : '#000000') + alpha,
  };
  const small = { ...look, fontSize: `${(15 * style.scale) / 100}px` };
  const days = (() => {
    const target = Date.parse(`${widgets.countdownDate}T00:00:00`);
    if (Number.isNaN(target)) return null;
    const today = new Date();
    return Math.round((target - new Date(today.getFullYear(), today.getMonth(), today.getDate()).getTime()) / 86400000);
  })();
  return (
    <section
      className="preview"
      aria-label={t('preview')}
      data-testid="preview"
      data-alignment={get('taskbar.alignment')}
      data-system={get('theme.system')}
      data-apps={get('theme.apps')}
      data-transparency={get('theme.transparency')}
      data-accent={get('theme.accentOnTaskbar')}
    >
      <div
        className="sample-window"
        data-shadow={get('visual.shadow')}
        data-titles={get('theme.accentOnTitles')}
        data-animate={tab === 'animations' ? get('anim.minimize') : 0}
      >
        <i />
        {tab === 'explorer' && (
          <ul
            className="sample-files"
            data-compact={get('explorer.compact')}
            data-boxes={get('explorer.checkBoxes')}
          >
            <li>{get('explorer.hideExtensions') === 1 ? 'photo' : 'photo.png'}</li>
            <li>{get('explorer.hideExtensions') === 1 ? 'notes' : 'notes.txt'}</li>
            {get('explorer.hidden') === 1 && <li className="hidden-file">{get('explorer.hideExtensions') === 1 ? 'secret' : 'secret.cfg'}</li>}
          </ul>
        )}
      </div>
      {tab === 'start' && (
        <div className="sample-start" aria-hidden="true">
          <div className="pins">
            {Array.from({ length: [12, 18, 6][get('start.layout')] ?? 12 }, (_, i) => (
              <i key={i} />
            ))}
          </div>
          <div className="recent">
            {Array.from(
              {
                length:
                  get('start.recentItems') + get('start.recentApps') + get('start.recommendations') === 0
                    ? 0
                    : ([4, 2, 8][get('start.layout')] ?? 4),
              },
              (_, i) => (
                <i key={i} />
              ),
            )}
          </div>
        </div>
      )}
      {clock.enabled && (
        <div className="sample-widget clock" data-testid="preview-clock" data-background={style.background} style={look} aria-hidden="true">
          <b style={{ fontSize: clock.size * 0.7 }}>{clock.showSeconds ? '21:50:07' : '21:50'}</b>
          {clock.showDate && <span>{t('sampleDate')}</span>}
        </div>
      )}
      {(side.length > 0 || widgets.notes.enabled || widgets.countdown.enabled || widgets.calendar.enabled) && (
        <div className="sample-widget side" aria-hidden="true">
          {side.map((id) => (
            <div key={id} data-testid={`preview-${id}`} data-background={style.background} style={small}>
              {SAMPLES[id]}
            </div>
          ))}
          {widgets.notes.enabled && (
            <div data-testid="preview-notes" style={small}>
              {widgets.notesText || t('notes')}
            </div>
          )}
          {widgets.countdown.enabled && (
            <div data-testid="preview-countdown" style={small}>
              {[widgets.countdownTitle, days === null ? t('setDate') : t('daysLeft', { days })].filter(Boolean).join(': ')}
            </div>
          )}
          {widgets.calendar.enabled && (
            <div data-testid="preview-calendar" style={small}>
              {new Date().toLocaleDateString(t('locale'), { month: 'long', year: 'numeric' })}
            </div>
          )}
        </div>
      )}
      <div className="sample-taskbar" aria-hidden="true">
        <div className="sample-icons">
          <i className="start" />
          {search > 0 && <i className={search === 1 ? 'search' : 'search wide'} />}
          {get('taskbar.taskView') === 1 && <i className="task-view" />}
          <i />
          <i />
          {get('taskbar.combine') === 2 && <i className="wide-app" />}
        </div>
        <span className="sample-clock">{get('taskbar.seconds') === 1 ? '21:50:07' : '21:50'}</span>
      </div>
      <p className="preview-note">{t('previewNote')}</p>
    </section>
  );
}
