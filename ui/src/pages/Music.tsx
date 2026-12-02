import { useCallback, useEffect, useState } from 'react';
import type { Config, Engine } from '../engine';
import type { Translate } from '../model';

// Must match musicCountries() in engine/core/music.cpp.
export const MUSIC_COUNTRIES = [
  'ua', 'us', 'gb', 'pl', 'de', 'fr', 'es', 'it', 'ca', 'au', 'br', 'mx', 'jp', 'kr', 'in', 'tr', 'nl', 'se', 'cz', 'ro',
];

interface Loaded {
  songs: { artist: string; title: string }[];
  stations: { name: string }[];
  spotify: boolean;
  chartMissing: boolean;
}

interface Props {
  engine: Engine;
  config: Config;
  onConfig: (config: Config) => void;
  t: Translate;
}

// The only tab that goes online, and only after the user allowed it here.
export function Music({ engine, config, onConfig, t }: Props) {
  const [loaded, setLoaded] = useState<Loaded | null>(null);
  const [message, setMessage] = useState('');
  const [busy, setBusy] = useState(false);
  const names = new Intl.DisplayNames([t('locale')], { type: 'region' });

  const load = useCallback(
    async (country: string) => {
      setBusy(true);
      setMessage('');
      const reply = await engine.send('music', { country }).catch(() => null);
      setBusy(false);
      if (reply?.ok) {
        setLoaded(reply as unknown as Loaded);
      } else {
        setLoaded(null);
        setMessage(reply?.error === 'offline' ? t('musicOffline') : t('engineError'));
      }
    },
    [engine, t],
  );

  useEffect(() => {
    if (config.musicOnline) void load(config.musicCountry);
    // Load once when the tab opens; later loads come from the controls.
  }, []);

  const save = async (change: Partial<Config>) => {
    const latest = await engine.send('getConfig').catch(() => null);
    if (!latest?.ok) return false;
    const next = { ...(latest.config as Config), ...change };
    const saved = await engine.send('setConfig', { config: next }).catch(() => null);
    if (saved?.ok) onConfig(next);
    return Boolean(saved?.ok);
  };

  const open = (cmd: 'openSong' | 'openStation', index: number) =>
    void engine.send(cmd, { index }).then((r) => !r.ok && setMessage(t('openFailed')));

  if (!config.musicOnline) {
    return (
      <section>
        <h2>{t('musicTitle')}</h2>
        <p>{t('musicConsent')}</p>
        <button
          type="button"
          className="primary"
          onClick={() => void save({ musicOnline: true }).then((ok) => (ok ? load(config.musicCountry) : undefined))}
        >
          {t('musicAllow')}
        </button>
      </section>
    );
  }

  return (
    <section>
      <h2>{t('musicTitle')}</h2>
      <label className="field">
        <span>{t('country')}</span>
        <select
          aria-label={t('country')}
          value={config.musicCountry}
          onChange={(e) => {
            const country = e.target.value;
            void save({ musicCountry: country });
            void load(country);
          }}
        >
          {MUSIC_COUNTRIES.map((code) => (
            <option key={code} value={code}>
              {names.of(code.toUpperCase())}
            </option>
          ))}
        </select>
      </label>
      {busy && <p role="status">{t('loading')}</p>}
      {loaded && (
        <>
          <h3>{t('topSongs')}</h3>
          <p className="hint">{loaded.spotify ? t('opensSpotify') : t('opensYoutube')}</p>
          {loaded.chartMissing && <p className="hint">{t('chartMissing')}</p>}
          <ol className="songs">
            {loaded.songs.map((song, i) => (
              <li key={`${i}-${song.title}`}>
                <button type="button" aria-label={t('playSong', { title: song.title, artist: song.artist })} onClick={() => open('openSong', i)}>
                  <strong>{song.title}</strong>
                  <span>{song.artist}</span>
                </button>
              </li>
            ))}
          </ol>
          <h3>{t('radio')}</h3>
          <p className="hint">{t('radioNote')}</p>
          {loaded.stations.map((station, i) => (
            <div key={station.name} className="station">
              <span>{station.name}</span>
              <button type="button" aria-label={t('listenTo', { name: station.name })} onClick={() => open('openStation', i)}>
                {t('listen')}
              </button>
            </div>
          ))}
        </>
      )}
      <p className="hint">{t('musicSources')}</p>
      <button
        type="button"
        onClick={() =>
          void save({ musicOnline: false }).then(() => {
            setLoaded(null);
          })
        }
      >
        {t('musicStop')}
      </button>
      {message && <p role="status">{message}</p>}
    </section>
  );
}
