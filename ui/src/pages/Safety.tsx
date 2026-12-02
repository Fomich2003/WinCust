import { useCallback, useEffect, useState } from 'react';
import type { Engine } from '../engine';
import type { TextKey, Translate } from '../model';

interface Props {
  engine: Engine;
  pollMs: number;
  t: Translate;
  onChanged: () => Promise<void>;
}

const POINT_TEXT: Record<string, TextKey> = {
  waiting: 'restorePointWaiting',
  done: 'restorePointDone',
  off: 'restorePointOff',
  failed: 'restorePointFailed',
  cancelled: 'restorePointCancelled',
};

export function Safety({ engine, pollMs, t, onChanged }: Props) {
  const [outside, setOutside] = useState<string[]>([]);
  const [message, setMessage] = useState('');
  const [point, setPoint] = useState('idle');

  const readPoint = useCallback(async () => {
    const reply = await engine.send('getState').catch(() => null);
    if (reply?.ok) setPoint((reply.restorePoint as string | undefined) ?? 'idle');
  }, [engine]);

  useEffect(() => void readPoint(), [readPoint]);

  // The engine knows when Windows is done; ask only while it is working.
  useEffect(() => {
    if (point !== 'waiting') return;
    const timer = setInterval(() => void readPoint(), Math.max(pollMs, 20));
    return () => clearInterval(timer);
  }, [point, pollMs, readPoint]);

  const createPoint = async () => {
    const reply = await engine.send('restorePoint').catch(() => null);
    if (reply?.ok) setPoint('waiting');
    else setPoint(reply?.error === 'busy' ? 'waiting' : 'failed');
  };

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
    <section className="safety">
      <h2>{t('guaranteesTitle')}</h2>
      <ul className="guarantees">
        <li>{t('guaranteeFiles')}</li>
        <li>{t('guaranteeSystem')}</li>
        <li>{t('guaranteeAccounts')}</li>
        <li>{t('guaranteeRollback')}</li>
      </ul>
      <h2>{t('restorePointTitle')}</h2>
      <p>{t('restorePointText')}</p>
      <div className="row-buttons">
        <button type="button" disabled={point === 'waiting'} onClick={() => void createPoint()}>
          {t('restorePointCreate')}
        </button>
        {point === 'off' && (
          <button type="button" onClick={() => void engine.send('openLink', { id: 'system-protection' })}>
            {t('openProtection')}
          </button>
        )}
      </div>
      {POINT_TEXT[point] && <p role="status">{t(POINT_TEXT[point])}</p>}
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
