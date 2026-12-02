import { useCallback, useEffect, useState } from 'react';
import type { Engine } from '../engine';
import type { Translate } from '../model';

interface WallpaperApp {
  id: string;
  name: string;
  installed: boolean;
  getLink: string;
}

interface Props {
  engine: Engine;
  onPicked: () => Promise<void>;
  t: Translate;
}

// WinCust finds and opens wallpaper apps; the wallpapers themselves are theirs.
export function Wallpapers({ engine, onPicked, t }: Props) {
  const [apps, setApps] = useState<WallpaperApp[] | null>(null);
  const [message, setMessage] = useState('');

  const check = useCallback(async () => {
    const reply = await engine.send('wallpaperApps').catch(() => null);
    if (reply?.ok) setApps(reply.apps as WallpaperApp[]);
    else setMessage(t('engineError'));
  }, [engine, t]);

  useEffect(() => {
    void check();
    // Only once when the tab opens; the button checks again.
  }, [engine]);

  const send = async (cmd: string, payload: Record<string, unknown>) => {
    const reply = await engine.send(cmd, payload).catch(() => null);
    setMessage(reply?.ok ? t('opening') : t('openFailed'));
  };

  return (
    <section>
      <h2>{t('wallpaperTitle')}</h2>
      <p>{t('wallpaperText')}</p>
      {apps?.map((app) => (
        <div key={app.id} className="wallpaper-app" data-testid={`wallpaper-${app.id}`}>
          <div>
            <strong>{app.name}</strong>
            <span className={app.installed ? 'found' : 'missing'}>{app.installed ? t('installed') : t('notFound')}</span>
            <p className="hint">{app.id === 'lively' ? t('livelyAbout') : t('wallpaperEngineAbout')}</p>
          </div>
          {app.installed ? (
            <button type="button" aria-label={t('openApp', { name: app.name })} onClick={() => void send('openWallpaperApp', { app: app.id })}>
              {t('open')}
            </button>
          ) : (
            <button type="button" aria-label={t('getApp', { name: app.name })} onClick={() => void send('openLink', { link: app.getLink })}>
              {t('get')}
            </button>
          )}
        </div>
      ))}
      <h3>{t('ownPicture')}</h3>
      <p className="hint">{t('ownPictureText')}</p>
      <div className="row-buttons">
        <button
          type="button"
          className="primary"
          onClick={() =>
            void engine
              .send('pickWallpaper')
              .then(async (reply) => {
                if (!reply.ok && reply.error !== 'cancelled') setMessage(t('badPicture'));
                await onPicked();
              })
              .catch(() => setMessage(t('engineError')))
          }
        >
          {t('choosePicture')}
        </button>
      </div>
      <div className="row-buttons">
        <button type="button" onClick={() => void check()}>
          {t('checkAgain')}
        </button>
        <button type="button" onClick={() => void send('openLink', { link: 'windows-wallpaper' })}>
          {t('windowsWallpaper')}
        </button>
      </div>
      {message && <p role="status">{message}</p>}
    </section>
  );
}
