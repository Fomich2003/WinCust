import { useState } from 'react';
import type { Engine } from '../engine';
import type { Translate } from '../model';

interface Props {
  engine: Engine;
  t: Translate;
  onChanged: () => Promise<void>;
}

export function Safety({ engine, t, onChanged }: Props) {
  const [outside, setOutside] = useState<string[]>([]);
  const [message, setMessage] = useState('');

  const restore = async (overwriteOutside: boolean) => {
    const reply = await engine
      .send('restoreAll', { overwriteOutside })
      .catch(() => ({ ok: false, error: 'engine' }) as Awaited<ReturnType<Engine['send']>>);
    const changed = (reply.changedOutside as string[] | undefined) ?? [];
    const failed = (reply.failed as string[] | undefined) ?? [];
    setOutside(changed);
    if (reply.ok) setMessage(t('restoreDone'));
    else if (reply.error === 'engine') setMessage(t('engineError'));
    else setMessage(failed.length > 0 ? t('restoreFailed', { list: failed.join(', ') }) : '');
    await onChanged();
  };

  return (
    <section>
      <h2>{t('restoreTitle')}</h2>
      <p>{t('restoreText')}</p>
      <button type="button" onClick={() => void restore(false)}>
        {t('restore')}
      </button>
      {outside.length > 0 && (
        <div role="alert">
          <p>{t('restoreOutside', { list: outside.join(', ') })}</p>
          <button type="button" onClick={() => void restore(true)}>
            {t('restoreAnyway')}
          </button>
        </div>
      )}
      {message && <p role="status">{message}</p>}
    </section>
  );
}
