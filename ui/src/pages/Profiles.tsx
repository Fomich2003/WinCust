import { useEffect, useState } from 'react';
import type { Engine } from '../engine';
import type { TextKey, Translate } from '../model';
import { controlOf } from '../sections';

interface Change {
  from: number | null;
  to: number | null;
}
interface ProfileInfo {
  id: string;
  changes: Record<string, Change>;
}

interface Props {
  engine: Engine;
  pending: boolean;
  busy: boolean;
  onApply: (profile: string) => Promise<void>;
  t: Translate;
}

const NAMES: Record<string, { name: TextKey; text: TextKey }> = {
  standard: { name: 'profileStandard', text: 'profileStandardText' },
  games: { name: 'profileGames', text: 'profileGamesText' },
  work: { name: 'profileWork', text: 'profileWorkText' },
};

export function Profiles({ engine, pending, busy, onApply, t }: Props) {
  const [active, setActive] = useState('');
  const [profiles, setProfiles] = useState<ProfileInfo[]>([]);

  // Read again when a countdown starts or ends: the active profile and the changes may be different then.
  useEffect(() => {
    let live = true;
    engine
      .send('profiles')
      .then((reply) => {
        if (!live || !reply.ok) return;
        setActive(reply.active as string);
        setProfiles(reply.profiles as ProfileInfo[]);
      })
      .catch(() => undefined); // the main window reports an unreachable engine
    return () => {
      live = false;
    };
  }, [engine, pending, busy]);

  const valueText = (id: string, value: number | null): string => {
    const control = controlOf(id);
    if (value === null || !control) return t('asBefore');
    if (control.options) {
      const option = control.options.find((o) => o.value === value);
      return option ? t(option.label) : String(value);
    }
    return t(value === control.on ? 'on' : 'off');
  };

  return (
    <section>
      {profiles.map((profile) => {
        const text = NAMES[profile.id];
        if (!text) return null;
        const changes = Object.entries(profile.changes);
        const isActive = profile.id === active;
        return (
          <div key={profile.id} className="profile" data-testid={`profile-${profile.id}`} data-active={isActive}>
            <h2>
              {t(text.name)} {isActive && <small>{t('profileActive')}</small>}
            </h2>
            <p>{t(text.text)}</p>
            {changes.length > 0 && (
              <ul>
                {changes.map(([id, change]) => {
                  const control = controlOf(id);
                  return (
                    <li key={id}>
                      {control ? t(control.label) : id}: {valueText(id, change.from)} → {valueText(id, change.to)}
                    </li>
                  );
                })}
              </ul>
            )}
            {!isActive && (
              <button type="button" disabled={pending || busy} onClick={() => void onApply(profile.id)}>
                {t('profileSwitch', { name: t(text.name) })}
              </button>
            )}
          </div>
        );
      })}
      <p className="hint">{t('profilesNote')}</p>
    </section>
  );
}
