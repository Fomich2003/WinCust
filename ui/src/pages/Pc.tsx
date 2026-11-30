import { useEffect, useState } from 'react';
import type { Advice, Engine, PcInfo } from '../engine';
import type { TextKey, Translate } from '../model';

interface Props {
  engine: Engine;
  t: Translate;
}

const ADVICE_TEXT: Record<string, { title: TextKey; action: TextKey }> = {
  secureBoot: { title: 'adviceSecureBoot', action: 'adviceSecureBootDo' },
  memorySpeed: { title: 'adviceMemorySpeed', action: 'adviceMemorySpeedDo' },
  memoryModules: { title: 'adviceMemoryModules', action: 'adviceMemoryModulesDo' },
};

function memoryText(memory: PcInfo['memory']): string | null {
  if (!memory) return null;
  return memory
    .map((m) => {
      const size = m.megabytes > 0 ? `${m.megabytes / 1024} GB` : '?';
      return m.configuredMts ? `${size}, ${m.configuredMts} MT/s` : size;
    })
    .join(' + ');
}

export function Pc({ engine, t }: Props) {
  const [pc, setPc] = useState<PcInfo | null>(null);
  const [advice, setAdvice] = useState<Advice[]>([]);
  const [asking, setAsking] = useState(false);
  const [message, setMessage] = useState('');

  useEffect(() => {
    let live = true;
    void Promise.all([engine.send('pcInfo'), engine.send('advice')])
      .then(([info, list]) => {
        if (!live) return;
        if (info.ok) setPc(info.pc as PcInfo);
        if (list.ok) setAdvice(list.advice as Advice[]);
      })
      .catch(() => live && setMessage(t('engineError')));
    return () => {
      live = false;
    };
    // Texts may change with the language; the facts do not.
  }, [engine]);

  const restart = async () => {
    setAsking(false);
    const reply = await engine.send('restartToFirmware', { confirm: true }).catch(() => ({ ok: false }));
    setMessage(reply.ok ? '' : t('restartFailed'));
  };

  if (!pc) return message ? <p role="alert">{message}</p> : null;

  const rows: [TextKey, string | null][] = [
    ['pcBoard', pc.board],
    ['pcBios', [pc.biosVersion, pc.biosDate].filter(Boolean).join(', ') || null],
    ['pcCpu', pc.cpu],
    ['pcGpu', pc.gpus.join(', ') || null],
    ['pcMemory', memoryText(pc.memory)],
    ['pcRefresh', pc.refreshRate ? `${pc.refreshRate} Hz` : null],
    ['pcSecureBoot', pc.secureBoot === null ? null : t(pc.secureBoot ? 'on' : 'off')],
  ];

  return (
    <section>
      <h2>{t('pcTitle')}</h2>
      <p>{[pc.manufacturer, pc.model].filter(Boolean).join(' ') || t('unknown')}</p>
      <dl>
        {rows.map(([label, value]) => (
          <div key={label}>
            <dt>{t(label)}</dt>
            <dd>{value ?? t('unknown')}</dd>
          </div>
        ))}
      </dl>

      <h2>{t('adviceTitle')}</h2>
      <p>{t('adviceNote')}</p>
      {advice.map((item) => {
        const text = ADVICE_TEXT[item.id];
        if (!text) return null;
        return (
          <div key={item.id} className="advice" data-testid={`advice-${item.id}`} data-status={item.status}>
            <strong>{t(text.title)}</strong> <span>{t(item.status)}</span>
            {item.status === 'improve' && (
              <>
                <p>{t('whatToChange', { text: t(text.action) })}</p>
                <p className="source">{t('source', { url: item.source })}</p>
              </>
            )}
          </div>
        );
      })}

      {pc.uefi && !asking && (
        <button type="button" onClick={() => setAsking(true)}>
          {t('restartBios')}
        </button>
      )}
      {asking && (
        <div role="alert">
          <p>{t('restartWarn')}</p>
          <button type="button" onClick={() => setAsking(false)}>
            {t('back')}
          </button>{' '}
          <button type="button" className="primary" onClick={() => void restart()}>
            {t('restartNow')}
          </button>
        </div>
      )}
      {message && <p role="status">{message}</p>}
    </section>
  );
}
