import type { Translate } from './model';
import { SIMPLE_WIDGETS, type SimpleWidget, type WidgetSettings } from './pages/Widgets';

interface Props {
  get: (id: string) => number;
  widgets: WidgetSettings;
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
export function Preview({ get, widgets, t }: Props) {
  const search = get('taskbar.search');
  const { clock } = widgets;
  const side = SIMPLE_WIDGETS.filter((id) => widgets[id].enabled);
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
      <div className="sample-window" aria-hidden="true">
        <i />
      </div>
      {clock.enabled && (
        <div className="sample-widget clock" data-testid="preview-clock" aria-hidden="true">
          <b style={{ fontSize: clock.size * 0.7 }}>{clock.showSeconds ? '21:50:07' : '21:50'}</b>
          {clock.showDate && <span>{t('sampleDate')}</span>}
        </div>
      )}
      {side.length > 0 && (
        <div className="sample-widget side" aria-hidden="true">
          {side.map((id) => (
            <div key={id} data-testid={`preview-${id}`}>
              {SAMPLES[id]}
            </div>
          ))}
        </div>
      )}
      <div className="sample-taskbar" aria-hidden="true">
        <div className="sample-icons">
          <i className="start" />
          {search > 0 && <i className={search === 1 ? 'search' : 'search wide'} />}
          {get('taskbar.taskView') === 1 && <i className="task-view" />}
          <i />
          <i />
        </div>
        <span className="sample-clock">{get('taskbar.seconds') === 1 ? '21:50:07' : '21:50'}</span>
      </div>
      <p className="preview-note">{t('previewNote')}</p>
    </section>
  );
}
