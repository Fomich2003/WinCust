import type { Translate } from './model';
import type { WidgetSettings } from './pages/Widgets';

interface Props {
  get: (id: string) => number;
  widgets: WidgetSettings;
  t: Translate;
}

// An approximate picture of the desktop. It shows the draft, never the real Windows.
export function Preview({ get, widgets: { clock, system }, t }: Props) {
  const search = get('taskbar.search');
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
      {system.enabled && (
        <div className="sample-widget system" data-testid="preview-system" aria-hidden="true">
          CPU 4%
          <br />
          RAM 41%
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
